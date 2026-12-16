#include <embac/runtime/log.h>

#include "critical.h"

static bool valid(const embac_log_t* log) {
	return log && log->_self == log && log->_buffer && log->_capacity >= 16u;
}

embac_status_t embac_log_init(embac_log_t* log, uint8_t* storage,
                              size_t capacity, embac_log_sink_fn sink,
                              void* sink_user) {
	if (!log || !storage || capacity < 16u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	*log = (embac_log_t){._self = log,
	                     ._buffer = storage,
	                     ._capacity = capacity,
	                     ._sink = sink,
	                     ._sink_user = sink_user,
	                     ._min_level = EMBAC_LOG_DEBUG};
	return EMBAC_OK;
}

void embac_log_set_level(embac_log_t* log, embac_log_level_t level) {
	if (valid(log) && (unsigned)level <= (unsigned)EMBAC_LOG_DEBUG) {
		uint32_t key = embac_rt_enter_critical();
		log->_min_level = level;
		embac_rt_exit_critical(key);
	}
}

uint32_t embac_log_hash_string(const char* text) {
	uint32_t hash = 2166136261u;
	if (!text)
		return hash;
	while (*text) {
		hash ^= (uint8_t)*text++;
		hash *= 16777619u;
	}
	return hash;
}

static size_t used_bytes(const embac_log_t* log) {
	return log->_tail - log->_head;
}

static void push_byte(embac_log_t* log, uint8_t b) {
	log->_buffer[log->_tail % log->_capacity] = b;
	++log->_tail;
}

static void push_le32(embac_log_t* log, uint32_t v) {
	push_byte(log, (uint8_t)(v & 0xffu));
	push_byte(log, (uint8_t)((v >> 8u) & 0xffu));
	push_byte(log, (uint8_t)((v >> 16u) & 0xffu));
	push_byte(log, (uint8_t)((v >> 24u) & 0xffu));
}

static void push_le64(embac_log_t* log, uint64_t v) {
	push_le32(log, (uint32_t)(v & 0xffffffffu));
	push_le32(log, (uint32_t)(v >> 32u));
}

embac_status_t embac_log_emit(embac_log_t* log, embac_log_level_t level,
                              uint32_t token, const embac_log_arg_t* args,
                              size_t arg_count) {
	if (!valid(log))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if ((unsigned)level > (unsigned)EMBAC_LOG_DEBUG || arg_count > 15u ||
	    (arg_count && !args))
		return EMBAC_ERROR_INVALID_CONFIGURATION;

	/* Frame: [SYNC:1][LVL:4|ARGC:4][TOKEN:4] + per-arg [TYPE:1][VAL:4 or 8] */
	size_t frame_size = 6u;
	for (size_t i = 0; i < arg_count; ++i) {
		frame_size +=
		    (args[i].type == EMBAC_LOG_ARG_U64 ||
		     args[i].type == EMBAC_LOG_ARG_PTR)
		        ? 9u
		        : 5u;
	}

	uint32_t key = embac_rt_enter_critical();
	if (level > log->_min_level) {
		embac_rt_exit_critical(key);
		return EMBAC_OK;
	}
	if (frame_size > log->_capacity - used_bytes(log)) {
		++log->_dropped;
		embac_rt_exit_critical(key);
		return EMBAC_ERROR_OVERFLOW;
	}

	push_byte(log, EMBAC_LOG_SYNC_BYTE);
	push_byte(log, (uint8_t)(((unsigned)level << 4u) | (arg_count & 0x0fu)));
	push_le32(log, token);
	for (size_t i = 0; i < arg_count; ++i) {
		push_byte(log, (uint8_t)args[i].type);
		if (args[i].type == EMBAC_LOG_ARG_U64 ||
		    args[i].type == EMBAC_LOG_ARG_PTR)
			push_le64(log, args[i].value);
		else
			push_le32(log, (uint32_t)args[i].value);
	}
	embac_rt_exit_critical(key);
	return EMBAC_OK;
}

size_t embac_log_read(embac_log_t* log, uint8_t* out, size_t capacity) {
	if (!valid(log) || !out || !capacity)
		return 0u;
	uint32_t key = embac_rt_enter_critical();
	size_t avail = used_bytes(log);
	size_t count = avail < capacity ? avail : capacity;
	for (size_t i = 0; i < count; ++i)
		out[i] = log->_buffer[(log->_head + i) % log->_capacity];
	log->_head += count;
	embac_rt_exit_critical(key);
	return count;
}

size_t embac_log_flush(embac_log_t* log) {
	if (!valid(log) || !log->_sink)
		return 0u;
	size_t total = 0u;
	uint8_t chunk[64];
	for (;;) {
		uint32_t key = embac_rt_enter_critical();
		size_t avail = used_bytes(log);
		size_t n = avail < sizeof(chunk) ? avail : sizeof(chunk);
		for (size_t i = 0; i < n; ++i)
			chunk[i] = log->_buffer[(log->_head + i) % log->_capacity];
		embac_rt_exit_critical(key);
		if (n == 0u)
			break;
		size_t written = log->_sink(chunk, n, log->_sink_user);
		if (written == 0u)
			break;
		if (written > n)
			written = n;
		key = embac_rt_enter_critical();
		log->_head += written;
		embac_rt_exit_critical(key);
		total += written;
	}
	return total;
}

uint32_t embac_log_dropped(const embac_log_t* log) {
	if (!valid(log))
		return 0u;
	uint32_t key = embac_rt_enter_critical();
	uint32_t dropped = log->_dropped;
	embac_rt_exit_critical(key);
	return dropped;
}
