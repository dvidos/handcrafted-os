#pragma once
#include "../pci/pci_device.h"
#include "../../memory/virtual/memory_mapper.h"


// ideally we should depend on a tiny "devicess_identity_memory_mapper" interface
void discover_and_register_all_sata_block_devices(list_t *pci_devices_list, page_dir_t kernel_pd, page_allocator_t *pa, memory_mapper_t *mm);
