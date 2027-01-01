#include "../../include/bits.h"
#include "../utils/panic.h"
#include "../logger/logger.h"
#include "../klib/string.h"
#include "../memory/kheap/kheap.h"
#include "../../devices/block/partition_block_device.h"
#include "../../devices/devices.h"
#include "legacy_partition.h"


MODULE("LGC_PART", LOG_LEVEL_WARN);

typedef struct {
    u8  boot_indicator;
    u8  system_id;
    u32 lba_start;
    u32 num_sectors;
    u8  start_head;
    u8  start_sector;
    u16 start_cylinder;
    u8  end_head;
    u8  end_sector;
    u16 end_cylinder;
} mbr_partition_entry_t;

static mbr_partition_entry_t read_mbr_partition_entry(const char *block_buffer, int index) {
    mbr_partition_entry_t entry;
    int offset = 0x1BE + index * 0x10;

    entry.boot_indicator = *(u8  *)(block_buffer + offset + 0x0);
    entry.start_head     = *(u8  *)(block_buffer + offset + 0x1);
    entry.start_sector   = *(u8  *)(block_buffer + offset + 0x2);
    entry.start_cylinder = *(u8  *)(block_buffer + offset + 0x3);
    entry.system_id      = *(u8  *)(block_buffer + offset + 0x4);
    entry.end_head       = *(u8  *)(block_buffer + offset + 0x5);
    entry.end_sector     = *(u8  *)(block_buffer + offset + 0x6);
    entry.end_cylinder   = *(u8  *)(block_buffer + offset + 0x7);
    entry.lba_start      = *(u32 *)(block_buffer + offset + 0x8);
    entry.num_sectors    = *(u32 *)(block_buffer + offset + 0xC);

    // CHS conversion (as seen in older_code__check_legacy_partition_table)
    entry.start_cylinder = ((entry.start_sector >> 6) << 8) | entry.start_cylinder;
    entry.start_sector = entry.start_sector & 0x3F;
    entry.end_cylinder = ((entry.end_sector >> 6) << 8) | entry.end_cylinder;
    entry.end_sector = entry.end_sector & 0x3F;

    return entry;
}

static error_t create_and_register_partition_dev(block_device_t *dev, int *part_count, u64 first_block, size_t num_blocks, bool primary) {
    char id[64];
    char name[128];
    sprintfn(id, sizeof(id), "%sp%d", dev->id, *part_count);
    sprintfn(name, sizeof(name), "%s %s partition #%d", dev->name, primary ? "primary" : "logical", *part_count);

    block_device_t *part_dev;
    error_t err = create_partition_block_device(id, name, dev, first_block, num_blocks, &part_dev);
    if (err) return err;

    register_block_device(part_dev);
    (*part_count)++;
    return OK;
}

static error_t discover_and_register_extended_partitions(
    block_device_t *dev,
    u32 current_ebr_lba,
    u32 extended_base_lba,
    int *part_count,
    char *block_buffer
) {
    error_t err = dev->ops->read_sectors(dev, current_ebr_lba, 1, block_buffer);
    if (err) return err;

    // Entry 0: logical partition
    mbr_partition_entry_t part = read_mbr_partition_entry(block_buffer, 0);
    if (part.system_id != 0x00) {
        u32 part_lba_start = current_ebr_lba + part.lba_start;
        err = create_and_register_partition_dev(dev, part_count, part_lba_start, part.num_sectors, false);
        if (err) return err;
    }

    // Entry 1: pointer to next EBR
    mbr_partition_entry_t next = read_mbr_partition_entry(block_buffer, 1);
    if (next.system_id == 0x05 || next.system_id == 0x0F) {
        u32 next_ebr_lba = extended_base_lba + next.lba_start;
        return discover_and_register_extended_partitions(dev, next_ebr_lba, extended_base_lba, part_count, block_buffer);
    }

    return OK;
}

error_t discover_and_register_partitions_with_buffer(block_device_t *dev, char *block_buffer) {
    int part_count = 0;

    // Read primary MBR
    error_t err = dev->ops->read_sectors(dev, 0, 1, block_buffer);
    if (err) return err;

    for (int i = 0; i < 4; i++) {
        mbr_partition_entry_t entry = read_mbr_partition_entry(block_buffer, i);
        if (entry.system_id == 0x00) continue;

        if (entry.system_id == 0x05 || entry.system_id == 0x0F) {
            u32 extended_base_lba = entry.lba_start;
            u32 first_ebr_lba = extended_base_lba;
            err = discover_and_register_extended_partitions(dev, first_ebr_lba, extended_base_lba, &part_count, block_buffer);
            if (err) return err;

        } else {
            err = create_and_register_partition_dev(dev, &part_count, entry.lba_start, entry.num_sectors, true);
            if (err) return err;
        }
    }

    return OK;
}

error_t discover_and_register_legacy_partition_block_devices(block_device_t *dev) {
    char *block_buffer = kmalloc(dev->block_size);

    error_t err = discover_and_register_partitions_with_buffer(dev, block_buffer);

    kfree(block_buffer);
    return err;
}
