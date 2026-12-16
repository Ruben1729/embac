/* Wear-leveled, CRC32-protected append-only Key-Value store over embac_flash_t.
 * Uses a two-bank layout with automatic compaction and zero heap allocation. */
#ifndef EMBAC_SERVICES_KV_H
#define EMBAC_SERVICES_KV_H

#include <embac/hal/flash.h>

#define EMBAC_KV_MAX_VALUE 128u

typedef struct {
	const void* _self;
	embac_flash_t* _flash;
	size_t _base, _bank_size;
	uint8_t _active_bank;
	size_t _write_cursor;
} embac_kv_t;

embac_status_t embac_kv_init(embac_kv_t* kv, embac_flash_t* flash,
                             size_t offset, size_t size);
embac_status_t embac_kv_set(embac_kv_t* kv, uint16_t key, const void* data,
                            size_t length);
embac_status_t embac_kv_get(const embac_kv_t* kv, uint16_t key, void* out,
                            size_t capacity, size_t* actual_length);
embac_status_t embac_kv_delete(embac_kv_t* kv, uint16_t key);

#endif
