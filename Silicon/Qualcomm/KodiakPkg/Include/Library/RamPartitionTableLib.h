/** @file
  Qualcomm SMEM usable-RAM-partition-table reader.

  The boot firmware (XBL) discovers the DDR layout at boot and publishes it in
  SMEM as the "usable RAM partition table". This library locates that table and
  returns the regions that are usable system RAM, so a platform can size DRAM
  dynamically instead of hardcoding it.

  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#ifndef RAM_PARTITION_TABLE_LIB_H_
#define RAM_PARTITION_TABLE_LIB_H_

#include <Uefi/UefiBaseType.h>

//
// A usable system-DRAM region discovered from the SMEM partition table.
//
typedef struct {
  UINT64    Base;   // physical base address
  UINT64    Size;   // size in bytes (the partition's available length)
} RAM_PARTITION_REGION;

/**
  Read the SMEM usable RAM partition table and return the usable system-DRAM
  regions (those with partition type SYS_MEMORY and category SDRAM).

  @param[in]      SmemBase     Physical base address of the SMEM region.
  @param[in,out]  RegionCount  On input, the capacity of Regions[]. On output,
                               the number of regions found.
  @param[out]     Regions      Caller-allocated array that receives the regions.

  @retval EFI_SUCCESS            One or more regions were returned.
  @retval EFI_NOT_FOUND          The partition table could not be located, or it
                                 contained no usable system-DRAM regions.
  @retval EFI_INVALID_PARAMETER  Regions or RegionCount is NULL.
  @retval EFI_BUFFER_TOO_SMALL   Regions[] was too small; RegionCount holds the
                                 number of regions required.
**/
EFI_STATUS
EFIAPI
RamPartitionGetUsableRegions (
  IN     UINT64                SmemBase,
  IN OUT UINTN                 *RegionCount,
  OUT    RAM_PARTITION_REGION  *Regions
  );

#endif // RAM_PARTITION_TABLE_LIB_H_
