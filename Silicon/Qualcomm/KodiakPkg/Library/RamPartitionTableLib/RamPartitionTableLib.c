/** @file
  Qualcomm SMEM usable-RAM-partition-table reader.

  XBL publishes a "usable RAM partition table" (SMEM item 402) describing the
  DDR layout discovered at boot. This library locates that table in SMEM and
  returns the entries that are usable system RAM, so a platform can size DRAM
  dynamically instead of hardcoding it.

  The table is found via the SMEM legacy allocation table (TOC); if that lookup
  does not validate, a bounded scan of the SMEM region for the table's magic
  values is used as a fallback. Either way the result is validated by magics,
  so a caller can safely treat a failure as "use the static size".

  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <Base.h>
#include <Library/BaseLib.h>
#include <Library/DebugLib.h>
#include <Library/RamPartitionTableLib.h>

//
// SMEM legacy heap layout. The per-item allocation table (TOC) follows the
// proc-comm region (4 * 16 bytes), the version array (32 * 4 bytes) and the
// heap-info header (16 bytes), so it begins 0xD0 bytes into the SMEM region.
// Each TOC entry is 16 bytes and is indexed by SMEM item ID.
//
#define SMEM_TOC_OFFSET                  0xD0
#define SMEM_ALLOC_ENTRY_ALLOCATED       1
#define SMEM_USABLE_RAM_PARTITION_TABLE  402
#define SMEM_REGION_SIZE                 0x200000   // 2 MB

//
// usable RAM partition table (SMEM item 402).
//
#define RAM_PART_MAGIC1            0x9DA5E0A8
#define RAM_PART_MAGIC2            0xAF9EC4E2
#define RAM_NUM_PART_ENTRIES       32
#define RAM_PART_NAME_LENGTH       16

//
// partition_type / partition_category values that mean usable system DRAM.
//
#define RAM_PARTITION_SYS_MEMORY   1
#define RAM_PARTITION_SDRAM        14

//
// Wire formats below use natural (LP64) alignment, matching the firmware that
// produces them: RAM_PARTITION_ENTRY is 72 bytes with AvailableLength at +64,
// and USABLE_RAM_PARTITION_TABLE is 2328 bytes with the entry array at +24.
//
typedef struct {
  CHAR8     Name[RAM_PART_NAME_LENGTH];
  UINT64    StartAddress;
  UINT64    Length;
  UINT32    PartitionAttribute;
  UINT32    PartitionCategory;
  UINT32    PartitionDomain;
  UINT32    PartitionType;
  UINT32    NumPartitions;
  UINT32    HwInfo;
  UINT8     HighestBankBit;
  UINT8     Reserve0;
  UINT8     Reserve1;
  UINT8     Reserve2;
  UINT32    MinPasrSize;
  UINT64    AvailableLength;
} RAM_PARTITION_ENTRY;

typedef struct {
  UINT32                 Magic1;
  UINT32                 Magic2;
  UINT32                 Version;
  UINT32                 Reserved1;
  UINT32                 NumPartitions;
  UINT32                 Reserved2;
  RAM_PARTITION_ENTRY    RamPartEntry[RAM_NUM_PART_ENTRIES];
} USABLE_RAM_PARTITION_TABLE;

typedef struct {
  UINT32    Allocated;
  UINT32    Offset;
  UINT32    Size;
  UINT32    BaseExt;
} SMEM_ALLOC_ENTRY;

/**
  Locate the usable RAM partition table within the SMEM region.

  Primary path: the legacy allocation-table entry for item 402. Fallback: a
  bounded scan of the SMEM region for the table magics (robust to TOC layout
  differences). The returned pointer, if any, has validated magic values.

  @param[in]  SmemBase  Physical base address of the SMEM region.

  @return  Pointer to the validated table, or NULL if it was not found.
**/
STATIC
USABLE_RAM_PARTITION_TABLE *
LocatePartitionTable (
  IN UINT64  SmemBase
  )
{
  SMEM_ALLOC_ENTRY            *Entry;
  USABLE_RAM_PARTITION_TABLE  *Table;
  UINT8                       *Scan;
  UINT8                       *ScanEnd;

  //
  // Primary: legacy allocation-table lookup of item 402.
  //
  Entry = (SMEM_ALLOC_ENTRY *)(UINTN)(SmemBase + SMEM_TOC_OFFSET +
            ((UINT64)SMEM_USABLE_RAM_PARTITION_TABLE * sizeof (SMEM_ALLOC_ENTRY)));
  if (Entry->Allocated == SMEM_ALLOC_ENTRY_ALLOCATED) {
    Table = (USABLE_RAM_PARTITION_TABLE *)(UINTN)(SmemBase + Entry->Offset);
    if (Table->Magic1 == RAM_PART_MAGIC1 && Table->Magic2 == RAM_PART_MAGIC2) {
      return Table;
    }
  }

  //
  // Fallback: scan the SMEM region for the table magics.
  //
  Scan    = (UINT8 *)(UINTN)SmemBase;
  ScanEnd = Scan + SMEM_REGION_SIZE - sizeof (USABLE_RAM_PARTITION_TABLE);
  for ( ; Scan <= ScanEnd; Scan += sizeof (UINT32)) {
    Table = (USABLE_RAM_PARTITION_TABLE *)Scan;
    if (Table->Magic1 == RAM_PART_MAGIC1 && Table->Magic2 == RAM_PART_MAGIC2) {
      return Table;
    }
  }

  return NULL;
}

EFI_STATUS
EFIAPI
RamPartitionGetUsableRegions (
  IN     UINT64                SmemBase,
  IN OUT UINTN                 *RegionCount,
  OUT    RAM_PARTITION_REGION  *Regions
  )
{
  USABLE_RAM_PARTITION_TABLE  *Table;
  RAM_PARTITION_ENTRY         *Part;
  UINTN                       Capacity;
  UINTN                       Found;
  UINT32                      Index;
  UINT32                      NumParts;
  UINT64                      Size;

  if (RegionCount == NULL || Regions == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  Capacity = *RegionCount;
  Found    = 0;

  Table = LocatePartitionTable (SmemBase);
  if (Table == NULL) {
    DEBUG ((
      DEBUG_WARN,
      "%a: RAM partition table not found in SMEM @ 0x%lx\n",
      __func__,
      SmemBase
      ));
    *RegionCount = 0;
    return EFI_NOT_FOUND;
  }

  NumParts = Table->NumPartitions;
  if (NumParts > RAM_NUM_PART_ENTRIES) {
    NumParts = RAM_NUM_PART_ENTRIES;
  }

  for (Index = 0; Index < NumParts; Index++) {
    Part = &Table->RamPartEntry[Index];

    if ((Part->PartitionType != RAM_PARTITION_SYS_MEMORY) ||
        (Part->PartitionCategory != RAM_PARTITION_SDRAM))
    {
      continue;
    }

    //
    // The firmware reports the OS-usable size in AvailableLength; fall back to
    // Length only if AvailableLength is not populated.
    //
    Size = (Part->AvailableLength != 0) ? Part->AvailableLength : Part->Length;
    if (Size == 0) {
      continue;
    }

    if (Found < Capacity) {
      Regions[Found].Base = Part->StartAddress;
      Regions[Found].Size = Size;
    }

    Found++;
  }

  if (Found > Capacity) {
    *RegionCount = Found;
    return EFI_BUFFER_TOO_SMALL;
  }

  *RegionCount = Found;
  return (Found > 0) ? EFI_SUCCESS : EFI_NOT_FOUND;
}
