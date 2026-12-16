/* embac: C11 non-volatile Flash / RRAM storage interface. */
#ifndef EMBAC_HAL_FLASH_H
#define EMBAC_HAL_FLASH_H

#include "types.h"

typedef struct {
	uintptr_t base;
	size_t size;
	size_t erase_block_size;
	size_t write_granularity;
} embac_flash_info_t;

typedef struct {
	embac_flash_instance_t instance;
} embac_flash_config_t;

typedef struct {
	const void* _self;
	embac_flash_instance_t _instance;
	embac_flash_info_t _info;
} embac_flash_t;

static inline embac_flash_config_t embac_flash_config(
    embac_flash_instance_t instance) {
	return (embac_flash_config_t){.instance = instance};
}

embac_status_t embac_flash_build(const embac_flash_config_t* config,
                                 embac_flash_t* driver);
embac_status_t embac_flash_deinit(embac_flash_t* driver);
embac_status_t embac_flash_info(const embac_flash_t* driver,
                                embac_flash_info_t* info);
embac_status_t embac_flash_read(const embac_flash_t* driver, size_t offset,
                                void* out, size_t length);
embac_status_t embac_flash_write(embac_flash_t* driver, size_t offset,
                                 const void* data, size_t length);
embac_status_t embac_flash_erase(embac_flash_t* driver, size_t offset,
                                 size_t length);

#endif
