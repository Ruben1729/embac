/* C11 byte-stream CLI shell example; bind to any UART, RTT, or BLE stream. */
#include <embac/services/shell.h>
#include <stddef.h>

typedef struct {
	embac_shell_t shell;
	char line_buffer[80];
	unsigned ping_count;
} example_shell_t;

static int cmd_ping(embac_shell_t* sh, int argc, char** argv, void* user) {
	(void)argc;
	(void)argv;
	example_shell_t* ctx = user;
	++ctx->ping_count;
	embac_shell_puts(sh, "pong\r\n");
	return 0;
}

embac_status_t example_shell_open(example_shell_t* ctx,
                                  embac_shell_write_fn write,
                                  void* write_user) {
	if (!ctx)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	static embac_shell_cmd_t commands[1];
	commands[0] = (embac_shell_cmd_t){.name = "ping",
	                                  .help = "respond with pong",
	                                  .handler = cmd_ping,
	                                  .user = ctx};
	ctx->ping_count = 0u;
	return embac_shell_init(&ctx->shell, commands, 1u, ctx->line_buffer,
	                        sizeof(ctx->line_buffer), write, write_user);
}

embac_status_t example_shell_rx(example_shell_t* ctx, const char* bytes,
                                size_t length) {
	if (!ctx)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	return embac_shell_feed_bytes(&ctx->shell, bytes, length);
}

#ifndef EMBAC_EXAMPLES_LIBRARY
static void example_write(const char* data, size_t length, void* user) {
	(void)data;
	(void)length;
	(void)user;
	/* Write output bytes to UART, RTT, or BLE notify here. */
}

int main(void) {
	static example_shell_t cli;
	if (example_shell_open(&cli, example_write, NULL) != EMBAC_OK)
		return 1;
	(void)example_shell_rx(&cli, "help\nping\n", 10u);
	return 0;
}
#endif
