/** @file
  Reserve the Nord secure/firmware DRAM carveout so the OS loader (e.g. the
  EFI stub) does not place the kernel image on top of it.

  KodiakLib advertises all of DRAM as available system memory, but on Nord the
  region [0x80000000, 0xA0000000) holds firmware/secure reservations: BL31
  (0x85800000), OP-TEE/BL32 (0x85900000), the hypervisor carveout (0x82800000)
  and the TZ/SAIL regions. BL33 (this firmware) itself runs at 0xA0200000, in
  the non-secure DRAM above them. Without reserving the low region the EFI stub
  can allocate the OS image inside the secure carveouts; the secure XPU then
  blocks the non-secure writes (or the image overlaps resident OP-TEE) and the
  OS dies silently during early boot.

  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <PiDxe.h>
#include <Library/DebugLib.h>
#include <Library/UefiBootServicesTableLib.h>

#define IQ10_FW_DRAM_BASE  0x80000000ULL
#define IQ10_FW_DRAM_SIZE  0x20000000ULL   // 512 MiB, up to BL33 at 0xA0200000

EFI_STATUS
EFIAPI
Iq10ReservedMemoryEntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_PHYSICAL_ADDRESS  Base;
  EFI_STATUS            Status;

  Base   = IQ10_FW_DRAM_BASE;
  Status = gBS->AllocatePages (
                  AllocateAddress,
                  EfiReservedMemoryType,
                  EFI_SIZE_TO_PAGES (IQ10_FW_DRAM_SIZE),
                  &Base
                  );
  DEBUG ((
    DEBUG_INFO,
    "Iq10ReservedMemory: reserve secure/firmware DRAM [0x%lx, 0x%lx) = %r\n",
    IQ10_FW_DRAM_BASE,
    IQ10_FW_DRAM_BASE + IQ10_FW_DRAM_SIZE,
    Status
    ));

  return EFI_SUCCESS;
}
