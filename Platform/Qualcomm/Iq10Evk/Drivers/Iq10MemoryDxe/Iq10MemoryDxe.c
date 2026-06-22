/** @file
  Surface the board's full DRAM to the OS.

  KodiakLib's ArmPlatformGetVirtualMemoryMap and ArmPlatformPkg's
  MemoryInitPeiLib only describe the fixed PcdSystemMemorySize region (the low
  DRAM bank). This driver reads the usable RAM partition table that XBL
  published in SMEM and, for every usable system-DRAM region that extends above
  the already-described range, adds it to the GCD and maps it write-back so the
  operating system sees the full physical memory.

  A failure to read the table is non-fatal: the platform simply continues with
  the statically described DRAM region.

  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <PiDxe.h>
#include <Library/BaseLib.h>
#include <Library/DebugLib.h>
#include <Library/DxeServicesTableLib.h>
#include <Library/PcdLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/RamPartitionTableLib.h>

#define IQ10_MAX_RAM_REGIONS  32

/**
  Add and map the DRAM that lies above the statically described region.

  @param[in]  ImageHandle  The image handle.
  @param[in]  SystemTable  The system table.

  @retval EFI_SUCCESS  Always; any partition-table failure is non-fatal.
**/
EFI_STATUS
EFIAPI
Iq10MemoryDxeEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  RAM_PARTITION_REGION  Regions[IQ10_MAX_RAM_REGIONS];
  UINTN                 RegionCount;
  UINTN                 Index;
  UINT64                SmemBase;
  UINT64                DescribedTop;
  EFI_STATUS            Status;

  SmemBase     = PcdGet64 (PcdSmemBaseAddress);
  DescribedTop = PcdGet64 (PcdSystemMemoryBase) + PcdGet64 (PcdSystemMemorySize);

  RegionCount = IQ10_MAX_RAM_REGIONS;
  Status      = RamPartitionGetUsableRegions (SmemBase, &RegionCount, Regions);
  if (EFI_ERROR (Status)) {
    DEBUG ((
      DEBUG_WARN,
      "%a: no SMEM RAM partition table at 0x%lx (%r); keeping the static DRAM size\n",
      __func__,
      SmemBase,
      Status
      ));
    return EFI_SUCCESS;
  }

  for (Index = 0; Index < RegionCount; Index++) {
    UINT64  Base;
    UINT64  Top;

    Base = Regions[Index].Base;
    Top  = Regions[Index].Base + Regions[Index].Size;

    //
    // Skip anything already covered by the statically described region; only
    // the portion above DescribedTop needs to be added.
    //
    if (Top <= DescribedTop) {
      continue;
    }

    if (Base < DescribedTop) {
      Base = DescribedTop;
    }

    DEBUG ((
      DEBUG_INFO,
      "%a: adding DRAM 0x%lx..0x%lx (%lu MB)\n",
      __func__,
      Base,
      Top,
      (Top - Base) / SIZE_1MB
      ));

    Status = gDS->AddMemorySpace (
                    EfiGcdMemoryTypeSystemMemory,
                    Base,
                    Top - Base,
                    EFI_MEMORY_WB | EFI_MEMORY_WC | EFI_MEMORY_WT | EFI_MEMORY_UC
                    );
    if (EFI_ERROR (Status)) {
      DEBUG ((
        DEBUG_ERROR,
        "%a: AddMemorySpace(0x%lx) failed: %r\n",
        __func__,
        Base,
        Status
        ));
      continue;
    }

    Status = gDS->SetMemorySpaceAttributes (Base, Top - Base, EFI_MEMORY_WB);
    if (EFI_ERROR (Status)) {
      DEBUG ((
        DEBUG_ERROR,
        "%a: SetMemorySpaceAttributes(0x%lx) failed: %r\n",
        __func__,
        Base,
        Status
        ));
    }
  }

  return EFI_SUCCESS;
}
