#include <embac/services/kv.h>
#include <string.h>

#define KV_BANK_MAGIC 0x454B5642u /* 'EKVB' */
#define KV_REC_MAGIC 0x454B5631u  /* 'EKV1' */
#define KV_FLAG_DELETED 0x0001u

typedef struct {
	uint32_t magic;
	uint32_t seq;
} kv_bank_header_t;

typedef struct {
	uint32_t magic;
	uint16_t key;
	uint16_t length;
	uint16_t flags;
	uint16_t reserved;
	uint32_t crc32;
} kv_rec_header_t;

static bool valid(const embac_kv_t* kv) {
	return kv && kv->_self == kv && kv->_flash && kv->_bank_size >= 64u;
}

static size_t align4(size_t n) { return (n + 3u) & ~(size_t)3u; }

static uint32_t crc32_calc(const void* data, size_t length) {
	const uint8_t* p = data;
	uint32_t crc = 0xffffffffu;
	for (size_t i = 0; i < length; ++i) {
		crc ^= p[i];
		for (unsigned b = 0; b < 8u; ++b)
			crc = (crc >> 1u) ^ (0xedb88320u & (0u - (crc & 1u)));
	}
	return ~crc;
}

static size_t bank_offset(const embac_kv_t* kv, uint8_t bank) {
	return kv->_base + (size_t)bank * kv->_bank_size;
}

static size_t scan_bank_cursor(const embac_kv_t* kv, uint8_t bank) {
	size_t base = bank_offset(kv, bank);
	size_t pos = sizeof(kv_bank_header_t);
	while (pos + sizeof(kv_rec_header_t) <= kv->_bank_size) {
		kv_rec_header_t hdr;
		if (embac_flash_read(kv->_flash, base + pos, &hdr, sizeof(hdr)) !=
		    EMBAC_OK)
			break;
		if (hdr.magic != KV_REC_MAGIC || hdr.length > EMBAC_KV_MAX_VALUE)
			break;
		size_t step = sizeof(kv_rec_header_t) + align4(hdr.length);
		if (pos + step > kv->_bank_size)
			break;
		pos += step;
	}
	return pos;
}

static embac_status_t format_bank(embac_kv_t* kv, uint8_t bank, uint32_t seq) {
	size_t base = bank_offset(kv, bank);
	embac_status_t status =
	    embac_flash_erase(kv->_flash, base, kv->_bank_size);
	if (status != EMBAC_OK)
		return status;
	kv_bank_header_t bh = {.magic = KV_BANK_MAGIC, .seq = seq};
	return embac_flash_write(kv->_flash, base, &bh, sizeof(bh));
}

embac_status_t embac_kv_init(embac_kv_t* kv, embac_flash_t* flash,
                             size_t offset, size_t size) {
	if (!kv || !flash)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_flash_info_t info;
	embac_status_t status = embac_flash_info(flash, &info);
	if (status != EMBAC_OK)
		return status;
	if (info.erase_block_size == 0u || (offset % info.erase_block_size) != 0u ||
	    size < 2u * info.erase_block_size ||
	    (size % (2u * info.erase_block_size)) != 0u ||
	    offset + size > info.size)
		return EMBAC_ERROR_INVALID_CONFIGURATION;

	*kv = (embac_kv_t){
	    ._self = kv, ._flash = flash, ._base = offset, ._bank_size = size / 2u};

	kv_bank_header_t b0 = {0}, b1 = {0};
	(void)embac_flash_read(flash, bank_offset(kv, 0u), &b0, sizeof(b0));
	(void)embac_flash_read(flash, bank_offset(kv, 1u), &b1, sizeof(b1));
	bool ok0 = b0.magic == KV_BANK_MAGIC;
	bool ok1 = b1.magic == KV_BANK_MAGIC;

	if (!ok0 && !ok1) {
		status = format_bank(kv, 0u, 1u);
		if (status != EMBAC_OK) {
			kv->_self = NULL;
			return status;
		}
		kv->_active_bank = 0u;
		kv->_write_cursor = sizeof(kv_bank_header_t);
		return EMBAC_OK;
	}
	if (ok0 && (!ok1 || b0.seq >= b1.seq))
		kv->_active_bank = 0u;
	else
		kv->_active_bank = 1u;
	kv->_write_cursor = scan_bank_cursor(kv, kv->_active_bank);
	return EMBAC_OK;
}

static embac_status_t find_latest(const embac_kv_t* kv, uint8_t bank,
                                  uint16_t key, kv_rec_header_t* out_hdr,
                                  size_t* out_payload_offset) {
	size_t base = bank_offset(kv, bank);
	size_t pos = sizeof(kv_bank_header_t);
	bool found = false;
	kv_rec_header_t best = {0};
	size_t best_off = 0u;

	while (pos + sizeof(kv_rec_header_t) <= kv->_bank_size) {
		kv_rec_header_t hdr;
		if (embac_flash_read(kv->_flash, base + pos, &hdr, sizeof(hdr)) !=
		    EMBAC_OK)
			break;
		if (hdr.magic != KV_REC_MAGIC || hdr.length > EMBAC_KV_MAX_VALUE)
			break;
		size_t step = sizeof(kv_rec_header_t) + align4(hdr.length);
		if (pos + step > kv->_bank_size)
			break;
		if (hdr.key == key) {
			uint8_t buf[EMBAC_KV_MAX_VALUE];
			if (hdr.length && embac_flash_read(kv->_flash,
			                                   base + pos + sizeof(hdr), buf,
			                                   hdr.length) != EMBAC_OK)
				break;
			uint32_t crc = crc32_calc(buf, hdr.length);
			if (crc == hdr.crc32) {
				found = true;
				best = hdr;
				best_off = base + pos + sizeof(hdr);
			}
		}
		pos += step;
	}
	if (!found || (best.flags & KV_FLAG_DELETED))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (out_hdr)
		*out_hdr = best;
	if (out_payload_offset)
		*out_payload_offset = best_off;
	return EMBAC_OK;
}

static embac_status_t append_record(embac_kv_t* kv, uint8_t bank,
                                    size_t* cursor, uint16_t key,
                                    const void* data, size_t length,
                                    uint16_t flags) {
	size_t aligned = align4(length);
	size_t need = sizeof(kv_rec_header_t) + aligned;
	if (*cursor + need > kv->_bank_size)
		return EMBAC_ERROR_OVERFLOW;

	uint8_t padded[EMBAC_KV_MAX_VALUE + 4u];
	memset(padded, 0xff, aligned);
	if (length && data)
		memcpy(padded, data, length);

	kv_rec_header_t hdr = {.magic = KV_REC_MAGIC,
	                       .key = key,
	                       .length = (uint16_t)length,
	                       .flags = flags,
	                       .crc32 = crc32_calc(padded, length)};
	size_t base = bank_offset(kv, bank);
	embac_status_t status =
	    embac_flash_write(kv->_flash, base + *cursor, &hdr, sizeof(hdr));
	if (status != EMBAC_OK)
		return status;
	if (aligned) {
		status = embac_flash_write(kv->_flash, base + *cursor + sizeof(hdr),
		                           padded, aligned);
		if (status != EMBAC_OK)
			return status;
	}
	*cursor += need;
	return EMBAC_OK;
}

static embac_status_t compact(embac_kv_t* kv) {
	uint8_t old_bank = kv->_active_bank;
	uint8_t new_bank = (uint8_t)(old_bank ^ 1u);
	kv_bank_header_t old_hdr = {0};
	(void)embac_flash_read(kv->_flash, bank_offset(kv, old_bank), &old_hdr,
	                       sizeof(old_hdr));
	embac_status_t status = format_bank(kv, new_bank, old_hdr.seq + 1u);
	if (status != EMBAC_OK)
		return status;

	size_t new_cursor = sizeof(kv_bank_header_t);
	size_t old_base = bank_offset(kv, old_bank);
	size_t pos = sizeof(kv_bank_header_t);
	while (pos + sizeof(kv_rec_header_t) <= kv->_bank_size) {
		kv_rec_header_t hdr;
		if (embac_flash_read(kv->_flash, old_base + pos, &hdr, sizeof(hdr)) !=
		    EMBAC_OK)
			break;
		if (hdr.magic != KV_REC_MAGIC || hdr.length > EMBAC_KV_MAX_VALUE)
			break;
		size_t step = sizeof(kv_rec_header_t) + align4(hdr.length);
		if (pos + step > kv->_bank_size)
			break;
		/* Copy only if this exact record is the latest live version of key. */
		kv_rec_header_t latest;
		size_t latest_off = 0u;
		if (find_latest(kv, old_bank, hdr.key, &latest, &latest_off) ==
		        EMBAC_OK &&
		    latest_off == old_base + pos + sizeof(hdr)) {
			uint8_t buf[EMBAC_KV_MAX_VALUE];
			if (latest.length)
				(void)embac_flash_read(kv->_flash, latest_off, buf,
				                       latest.length);
			status = append_record(kv, new_bank, &new_cursor, latest.key, buf,
			                       latest.length, 0u);
			if (status != EMBAC_OK)
				return status;
		}
		pos += step;
	}
	kv->_active_bank = new_bank;
	kv->_write_cursor = new_cursor;
	return EMBAC_OK;
}

embac_status_t embac_kv_set(embac_kv_t* kv, uint16_t key, const void* data,
                            size_t length) {
	if (!valid(kv))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (length > EMBAC_KV_MAX_VALUE || (length && !data))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = append_record(
	    kv, kv->_active_bank, &kv->_write_cursor, key, data, length, 0u);
	if (status == EMBAC_ERROR_OVERFLOW) {
		status = compact(kv);
		if (status != EMBAC_OK)
			return status;
		status = append_record(kv, kv->_active_bank, &kv->_write_cursor, key,
		                       data, length, 0u);
	}
	return status;
}

embac_status_t embac_kv_delete(embac_kv_t* kv, uint16_t key) {
	if (!valid(kv))
		return EMBAC_ERROR_NOT_INITIALIZED;
	embac_status_t status = append_record(kv, kv->_active_bank,
	                                      &kv->_write_cursor, key, NULL, 0u,
	                                      KV_FLAG_DELETED);
	if (status == EMBAC_ERROR_OVERFLOW) {
		status = compact(kv);
		if (status != EMBAC_OK)
			return status;
		status = append_record(kv, kv->_active_bank, &kv->_write_cursor, key,
		                       NULL, 0u, KV_FLAG_DELETED);
	}
	return status;
}

embac_status_t embac_kv_get(const embac_kv_t* kv, uint16_t key, void* out,
                            size_t capacity, size_t* actual_length) {
	if (!valid(kv))
		return EMBAC_ERROR_NOT_INITIALIZED;
	kv_rec_header_t hdr;
	size_t payload_off = 0u;
	embac_status_t status =
	    find_latest(kv, kv->_active_bank, key, &hdr, &payload_off);
	if (status != EMBAC_OK)
		return status;
	if (actual_length)
		*actual_length = hdr.length;
	if (hdr.length > capacity)
		return EMBAC_ERROR_OVERFLOW;
	if (hdr.length && !out)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	return hdr.length ? embac_flash_read(kv->_flash, payload_off, out,
	                                     hdr.length)
	                  : EMBAC_OK;
}
