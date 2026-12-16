/* C11 wear-leveled key-value settings example over embac_flash_t. */
#include <embac/device.h>
#include <embac/services/kv.h>
#include <stddef.h>
#include <stdint.h>

embac_status_t example_kv_open(embac_kv_t* kv, embac_flash_t* flash,
                               size_t offset, size_t size) {
	return embac_kv_init(kv, flash, offset, size);
}

embac_status_t example_kv_save_u32(embac_kv_t* kv, uint16_t key,
                                   uint32_t value) {
	return embac_kv_set(kv, key, &value, sizeof(value));
}

embac_status_t example_kv_load_u32(const embac_kv_t* kv, uint16_t key,
                                   uint32_t* value) {
	if (!value)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	size_t actual = 0u;
	embac_status_t status =
	    embac_kv_get(kv, key, value, sizeof(*value), &actual);
	if (status != EMBAC_OK)
		return status;
	return actual == sizeof(*value) ? EMBAC_OK : EMBAC_ERROR_PROTOCOL;
}

#if !defined(EMBAC_EXAMPLES_LIBRARY) && defined(EMBAC_FLASH0)
int main(void) {
	static embac_flash_t flash;
	static embac_kv_t kv;

	embac_flash_config_t fcfg = embac_flash_config(EMBAC_FLASH0);
	if (embac_flash_build(&fcfg, &flash) != EMBAC_OK)
		return 1;
	if (example_kv_open(&kv, &flash, 0u, 8192u) != EMBAC_OK)
		return 1;

	uint32_t boot_count = 0u;
	(void)example_kv_load_u32(&kv, 1u, &boot_count);
	(void)example_kv_save_u32(&kv, 1u, boot_count + 1u);
	return 0;
}
#endif
