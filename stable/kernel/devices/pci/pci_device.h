#pragma once
#include "../../include/ctypes.h"
#include "../../klib/list.h"
#include "../../memory/virtual/memory_mapper.h"


typedef struct pci_device             pci_device_t;
typedef struct pci_configuration      pci_configuration_t;
typedef struct pci_header_0x00_values pci_header_0x00_values_t;
typedef struct pci_header_0x01_values pci_header_0x01_values_t;
typedef struct pci_header_0x02_values pci_header_0x02_values_t;
typedef struct pci_device_ops         pci_device_ops_t;


struct pci_header_0x00_values {
    // 0x10
    u32 bar0; // base address register
    // 0x14
    u32 bar1; // base address register
    // 0x18
    u32 bar2; // base address register
    // 0x1C
    u32 bar3; // base address register
    // 0x20
    u32 bar4; // base address register
    // 0x24
    u32 bar5; // base address register
    // 0x28
    u32 cardbus_cis_pointer;
    // 0x2C
    u16 subsystem_id;
    u16 subsystem_vendor_id;
    // 0x30
    u32 expansion_rom_base_address;
    // 0x34
    u32 reserved0 : 24;
    u32 capabilities_pointer : 8;
    // 0x38
    u32 reserved1;
    // 0x3C
    u8  max_latency;
    u8  min_grant;
    u8  interrupt_pin;
    u8  interrupt_line;
} __attribute__((packed));

struct pci_header_0x01_values {
    u32 bar0; // base address register
    u32 bar1; // base address register
    u8  secondary_latency_timer;
    u8  subordinate_bus_number;
    u8  secondary_bus_number;
    u8  primary_bus_number;
    u16 secondary_status;
    u8  io_limit;
    u8  io_base;
    u16 memory_limit;
    u16 memory_base;
    u16 prefetchable_memory_limit;
    u16 prefetchable_memory_base;
    u32 prefetchable_base_upper_32_bits;
    u32 prefetchable_limit_upper_32_bits;
    u16 io_limit_upper_16_bits;
    u16 io_base_upper_16_bits;
    u32 reseved0 : 24;
    u32 capabilities_pointer : 8;
    u32 expansion_rom_base_address;
    u16 bridge_control;
    u8  interrupt_pin;
    u8  interrupt_line;
} __attribute__((packed));

// note 0x02 header is 56 bytes long, not 48, as the others
struct pci_header_0x02_values {
    u32 cardbus_base_address;
    u16 secondary_status;
    u8  reserved0;
    u8  offset_of_capabilities_list;
    u8  cardbus_latency_timer;
    u8  subordinate_bus_number;
    u8  cardbus_bus_number;
    u8  pci_bus_number;
    u32 memory_base_address_0;
    u32 memory_limit_0;
    u32 memory_base_address_1;
    u32 memory_limit_1;
    u32 io_base_address_0;
    u32 io_limit_0;
    u32 io_base_address_1;
    u32 io_limit_1;
    u16 bridge_control;
    u8  interrupt_pin;
    u8  interrupt_line;
    u16 subsystem_vendor_id;
    u16 subsystem_device_id;
    u32 pc_card_16bit_legacy_mode_base_address;
} __attribute__((packed));


// information we collect when enumerating PCI devices
struct pci_configuration {
    u16 device_id;  // indicates device per vendor
    u16 vendor_id;  // vendors unique ids can be discovered online
    u16 status;     // status bits
    u16 command;    // command
    u8 revision_id; // revision id, provided by the vendor
    u8 prog_if;     // type of programming interface, if any
    u8 sub_class;   // RO, specific type within class type
    u8 class_type;  // RO, the device type, tables exist for this
    u8 cache_line_size; // cache size in 32bit units
    u8 latency_timer;  // the latency timer in units of pci bus cycles
    u8 header_type;
    u8 bist;
    union {
        pci_header_0x00_values_t h00;
        pci_header_0x01_values_t h01;
        pci_header_0x02_values_t h02;
    } headers; // union of different header headers (t0, t1, t2 and flat)
} __attribute__((packed));


struct pci_device {
    const char *id;
    const char *name;

    u8 bus_no;
    u8 device_no;
    u8 func_no;
    pci_configuration_t config;

    struct pci_device_ops *ops;

    list_node_t list_node;
};

struct pci_device_ops {
    const char *(*class_name)(pci_device_t *dev);
    const char *(*subclass_name)(pci_device_t *dev);
    
    u8 (*read_config_byte)(pci_device_t *dev, u8 offset);
    u16 (*read_config_word)(pci_device_t *dev, u8 offset);
    u32 (*read_config_dword)(pci_device_t *dev, u8 offset);

    void (*write_config_byte)(pci_device_t *dev, u8 offset, u8 value);
    void (*write_config_word)(pci_device_t *dev, u8 offset, u16 value);
    void (*write_config_dword)(pci_device_t *dev, u8 offset, u32 value);
};

pci_device_t *discover_pci_device(u8 bus, u8 device, u8 func);
void discover_all_pci_devices();
