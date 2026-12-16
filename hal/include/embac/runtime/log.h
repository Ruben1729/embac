/* defmt-inspired tokenized binary logger for embac.
 * Format strings are hashed to 32-bit tokens (and placed in .embac_log on ELF
 * targets so zero strings live in MCU flash). Only the token + raw binary
 * arguments are written into the ring buffer / sink. */
#ifndef EMBAC_RUNTIME_LOG_H
#define EMBAC_RUNTIME_LOG_H

#include <embac/hal/types.h>

typedef enum {
	EMBAC_LOG_ERROR = 0,
	EMBAC_LOG_WARN = 1,
	EMBAC_LOG_INFO = 2,
	EMBAC_LOG_DEBUG = 3
} embac_log_level_t;

typedef enum {
	EMBAC_LOG_ARG_U32 = 1,
	EMBAC_LOG_ARG_I32 = 2,
	EMBAC_LOG_ARG_U64 = 3,
	EMBAC_LOG_ARG_PTR = 4
} embac_log_arg_type_t;

typedef struct {
	embac_log_arg_type_t type;
	uint64_t value;
} embac_log_arg_t;

typedef size_t (*embac_log_sink_fn)(const uint8_t* data, size_t length,
                                    void* user);

typedef struct {
	const void* _self;
	uint8_t* _buffer;
	size_t _capacity, _head, _tail;
	embac_log_sink_fn _sink;
	void* _sink_user;
	embac_log_level_t _min_level;
	uint32_t _dropped;
} embac_log_t;

#define EMBAC_LOG_SYNC_BYTE 0xA5u

embac_status_t embac_log_init(embac_log_t* log, uint8_t* storage,
                              size_t capacity, embac_log_sink_fn sink,
                              void* sink_user);
void embac_log_set_level(embac_log_t* log, embac_log_level_t level);
uint32_t embac_log_hash_string(const char* text);
embac_status_t embac_log_emit(embac_log_t* log, embac_log_level_t level,
                              uint32_t token, const embac_log_arg_t* args,
                              size_t arg_count);
/* Drains buffered binary frames to the configured sink (or reads them out). */
size_t embac_log_flush(embac_log_t* log);
size_t embac_log_read(embac_log_t* log, uint8_t* out, size_t capacity);
uint32_t embac_log_dropped(const embac_log_t* log);

/* C11 _Generic argument packer (no printf on MCU). */
#define EMBAC_LOG_ARG(x)                                                       \
	_Generic((x),                                                              \
	    int: (embac_log_arg_t){EMBAC_LOG_ARG_I32, (uint64_t)(int64_t)(x)},     \
	    long: (embac_log_arg_t){EMBAC_LOG_ARG_I32, (uint64_t)(int64_t)(x)},    \
	    unsigned int: (embac_log_arg_t){EMBAC_LOG_ARG_U32, (uint64_t)(x)},     \
	    unsigned long: (embac_log_arg_t){EMBAC_LOG_ARG_U32, (uint64_t)(x)},    \
	    unsigned long long: (embac_log_arg_t){EMBAC_LOG_ARG_U64,               \
	                                          (uint64_t)(x)},                  \
	    default: (embac_log_arg_t){EMBAC_LOG_ARG_PTR,                          \
	                               (uint64_t)(uintptr_t)(x)})

#if defined(__ELF__)
#define EMBAC_LOG_PLACE_STR(name, fmt)                                         \
	static const char name[]                                                   \
	    __attribute__((section(".embac_log"), used, aligned(1))) = fmt
#else
#define EMBAC_LOG_PLACE_STR(name, fmt) static const char name[] = fmt
#endif

#define EMBAC_LOG0(log_ptr, lvl, fmt)                                          \
	do {                                                                       \
		EMBAC_LOG_PLACE_STR(embac_log_str_, fmt);                              \
		(void)embac_log_emit((log_ptr), (lvl),                                 \
		                     embac_log_hash_string(embac_log_str_), NULL, 0u); \
	} while (0)

#define EMBAC_LOG1(log_ptr, lvl, fmt, a0)                                      \
	do {                                                                       \
		EMBAC_LOG_PLACE_STR(embac_log_str_, fmt);                              \
		embac_log_arg_t embac_args_[1] = {EMBAC_LOG_ARG(a0)};                  \
		(void)embac_log_emit((log_ptr), (lvl),                                 \
		                     embac_log_hash_string(embac_log_str_),            \
		                     embac_args_, 1u);                                 \
	} while (0)

#define EMBAC_LOG2(log_ptr, lvl, fmt, a0, a1)                                  \
	do {                                                                       \
		EMBAC_LOG_PLACE_STR(embac_log_str_, fmt);                              \
		embac_log_arg_t embac_args_[2] = {EMBAC_LOG_ARG(a0),                   \
		                                  EMBAC_LOG_ARG(a1)};                  \
		(void)embac_log_emit((log_ptr), (lvl),                                 \
		                     embac_log_hash_string(embac_log_str_),            \
		                     embac_args_, 2u);                                 \
	} while (0)

#endif
