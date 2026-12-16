#include <string.h>

#include "internal.h"

static bool valid(const embac_flash_t* driver) {
	return driver && driver->_self == driver && embac_nrf_flash_owner == driver;
}

static uint8_t* storage_ptr(const embac_flash_t* driver, size_t offset) {
#ifdef EMBAC_HOST_TEST
	(void)driver;
	return &embac_fake_nrf_rram_mem[offset];
#else
	return (uint8_t*)(driver->_info.base + offset);
#endif
}

embac_status_t embac_flash_build(const embac_flash_config_t* config,
                                 embac_flash_t* driver) {
	if (!config || !driver || config->instance != EMBAC_RRAM)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	uint32_t key = embac_nrf_lock();
	if (embac_nrf_flash_owner != NULL) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	*driver = (embac_flash_t){
	    ._self = driver,
	    ._instance = config->instance,
	    ._info = {.base = config->instance->base,
	              .size = config->instance->size,
	              .erase_block_size = config->instance->erase_block_size,
	              .write_granularity = config->instance->write_granularity}};
	embac_nrf_flash_owner = driver;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

embac_status_t embac_flash_deinit(embac_flash_t* driver) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_nrf_lock();
	embac_nrf_flash_owner = NULL;
	driver->_self = NULL;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

embac_status_t embac_flash_info(const embac_flash_t* driver,
                                embac_flash_info_t* info) {
	if (!info)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	*info = driver->_info;
	return EMBAC_OK;
}

embac_status_t embac_flash_read(const embac_flash_t* driver, size_t offset,
                                void* out, size_t length) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (offset > driver->_info.size || length > driver->_info.size - offset ||
	    (length && !out))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (length)
		memcpy(out, storage_ptr(driver, offset), length);
	return EMBAC_OK;
}

embac_status_t embac_flash_write(embac_flash_t* driver, size_t offset,
                                 const void* data, size_t length) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	size_t gran = driver->_info.write_granularity;
	if (offset > driver->_info.size || length > driver->_info.size - offset ||
	    (offset % gran) != 0u || (length % gran) != 0u || (length && !data))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!length)
		return EMBAC_OK;
	NRF_RRAMC_Type* regs = driver->_instance->regs;
	regs->CONFIG = NRF_RRAMC_CONFIG_WEN;
	memcpy(storage_ptr(driver, offset), data, length);
	regs->CONFIG = 0u;
	return EMBAC_OK;
}

embac_status_t embac_flash_erase(embac_flash_t* driver, size_t offset,
                                 size_t length) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	size_t blk = driver->_info.erase_block_size;
	if (offset > driver->_info.size || length > driver->_info.size - offset ||
	    (offset % blk) != 0u || (length % blk) != 0u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!length)
		return EMBAC_OK;
	NRF_RRAMC_Type* regs = driver->_instance->regs;
	regs->CONFIG = NRF_RRAMC_CONFIG_WEN;
	memset(storage_ptr(driver, offset), 0xff, length);
	regs->CONFIG = 0u;
	return EMBAC_OK;
}
