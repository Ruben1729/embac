/* C11 non-volatile flash / RRAM storage example; compile against the selected
 * embac device. */
#include <embac/hal/flash.h>
#include <stddef.h>
#include <stdint.h>

embac_status_t example_flash_open(embac_flash_instance_t instance,
                                  embac_flash_t* flash,
                                  embac_flash_info_t* info) {
	embac_flash_config_t config = embac_flash_config(instance);
	embac_status_t status = embac_flash_build(&config, flash);
	if (status != EMBAC_OK)
		return status;
	return info ? embac_flash_info(flash, info) : EMBAC_OK;
}

embac_status_t example_flash_write_block(embac_flash_t* flash, size_t offset,
                                         size_t erase_size, const void* data,
                                         size_t length) {
	embac_status_t status = embac_flash_erase(flash, offset, erase_size);
	if (status != EMBAC_OK)
		return status;
	return embac_flash_write(flash, offset, data, length);
}
