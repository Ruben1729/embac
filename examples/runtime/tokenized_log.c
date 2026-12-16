/* C11 tokenized binary logger example; format strings stay in .embac_log
 * (zero bytes in MCU flash) and are decoded on the host from the .elf file. */
#include <embac/runtime/log.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
	embac_log_t log;
	uint8_t storage[256];
} example_log_t;

embac_status_t example_log_open(example_log_t* ctx, embac_log_sink_fn sink,
                                void* sink_user, embac_log_level_t min_level) {
	if (!ctx)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = embac_log_init(
	    &ctx->log, ctx->storage, sizeof(ctx->storage), sink, sink_user);
	if (status == EMBAC_OK)
		embac_log_set_level(&ctx->log, min_level);
	return status;
}

size_t example_log_report_sample(example_log_t* ctx, int temperature_c,
                                 unsigned millivolts) {
	if (!ctx)
		return 0u;
	EMBAC_LOG2(&ctx->log, EMBAC_LOG_INFO, "temp=%d C vbat=%u mV", temperature_c,
	           millivolts);
	return embac_log_flush(&ctx->log);
}

#ifndef EMBAC_EXAMPLES_LIBRARY
static size_t example_sink(const uint8_t* data, size_t length, void* user) {
	(void)data;
	(void)user;
	/* Forward binary bytes to RTT or embac_uart_write_blocking() here. */
	return length;
}

int main(void) {
	static example_log_t logger;
	if (example_log_open(&logger, example_sink, NULL, EMBAC_LOG_INFO) !=
	    EMBAC_OK)
		return 1;
	(void)example_log_report_sample(&logger, 24, 3300u);
	return 0;
}
#endif
