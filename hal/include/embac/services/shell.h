/* Zero-heap byte-stream CLI shell with static command table.
 * Bind to any UART, RTT, or Bluetooth byte stream. */
#ifndef EMBAC_SERVICES_SHELL_H
#define EMBAC_SERVICES_SHELL_H

#include <embac/hal/types.h>

struct embac_shell;
typedef void (*embac_shell_write_fn)(const char* data, size_t length,
                                     void* user);
typedef int (*embac_shell_handler_fn)(struct embac_shell* shell, int argc,
                                      char** argv, void* user);

typedef struct {
	const char* name;
	const char* help;
	embac_shell_handler_fn handler;
	void* user;
} embac_shell_cmd_t;

typedef struct embac_shell {
	const void* _self;
	const embac_shell_cmd_t* _commands;
	size_t _command_count;
	char* _line;
	size_t _line_capacity, _line_length;
	embac_shell_write_fn _write;
	void* _write_user;
} embac_shell_t;

embac_status_t embac_shell_init(embac_shell_t* shell,
                                const embac_shell_cmd_t* commands,
                                size_t command_count, char* line_buffer,
                                size_t line_capacity,
                                embac_shell_write_fn write, void* write_user);
void embac_shell_puts(embac_shell_t* shell, const char* text);
embac_status_t embac_shell_feed(embac_shell_t* shell, char ch);
embac_status_t embac_shell_feed_bytes(embac_shell_t* shell, const char* data,
                                      size_t length);

#endif
