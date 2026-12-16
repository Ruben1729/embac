#include <embac/services/shell.h>

static size_t str_len(const char* s) {
	size_t n = 0u;
	while (s[n])
		++n;
	return n;
}

static bool str_eq(const char* a, const char* b) {
	while (*a && *a == *b) {
		++a;
		++b;
	}
	return *a == *b;
}

static bool valid(const embac_shell_t* shell) {
	return shell && shell->_self == shell && shell->_line &&
	       shell->_line_capacity >= 2u;
}

embac_status_t embac_shell_init(embac_shell_t* shell,
                                const embac_shell_cmd_t* commands,
                                size_t command_count, char* line_buffer,
                                size_t line_capacity,
                                embac_shell_write_fn write, void* write_user) {
	if (!shell || !line_buffer || line_capacity < 2u ||
	    (command_count && !commands))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	*shell = (embac_shell_t){._self = shell,
	                         ._commands = commands,
	                         ._command_count = command_count,
	                         ._line = line_buffer,
	                         ._line_capacity = line_capacity,
	                         ._write = write,
	                         ._write_user = write_user};
	return EMBAC_OK;
}

void embac_shell_puts(embac_shell_t* shell, const char* text) {
	if (!valid(shell) || !shell->_write || !text)
		return;
	shell->_write(text, str_len(text), shell->_write_user);
}

static void execute_line(embac_shell_t* shell) {
	char* argv[8];
	int argc = 0;
	char* p = shell->_line;
	while (*p && argc < 8) {
		while (*p == ' ' || *p == '\t')
			++p;
		if (!*p)
			break;
		argv[argc++] = p;
		while (*p && *p != ' ' && *p != '\t')
			++p;
		if (*p)
			*p++ = '\0';
	}
	if (argc == 0)
		return;
	if (str_eq(argv[0], "help")) {
		for (size_t i = 0; i < shell->_command_count; ++i) {
			embac_shell_puts(shell, shell->_commands[i].name);
			if (shell->_commands[i].help) {
				embac_shell_puts(shell, " - ");
				embac_shell_puts(shell, shell->_commands[i].help);
			}
			embac_shell_puts(shell, "\r\n");
		}
		return;
	}
	for (size_t i = 0; i < shell->_command_count; ++i) {
		if (shell->_commands[i].name && str_eq(argv[0], shell->_commands[i].name) &&
		    shell->_commands[i].handler) {
			(void)shell->_commands[i].handler(shell, argc, argv,
			                                  shell->_commands[i].user);
			return;
		}
	}
	embac_shell_puts(shell, "unknown command: ");
	embac_shell_puts(shell, argv[0]);
	embac_shell_puts(shell, "\r\n");
}

embac_status_t embac_shell_feed(embac_shell_t* shell, char ch) {
	if (!valid(shell))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (ch == '\r' || ch == '\n') {
		shell->_line[shell->_line_length] = '\0';
		execute_line(shell);
		shell->_line_length = 0u;
		return EMBAC_OK;
	}
	if (ch == '\b' || ch == 0x7f) {
		if (shell->_line_length > 0u)
			--shell->_line_length;
		return EMBAC_OK;
	}
	if (shell->_line_length + 1u >= shell->_line_capacity)
		return EMBAC_ERROR_OVERFLOW;
	shell->_line[shell->_line_length++] = ch;
	return EMBAC_OK;
}

embac_status_t embac_shell_feed_bytes(embac_shell_t* shell, const char* data,
                                      size_t length) {
	if (!valid(shell))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (length && !data)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	for (size_t i = 0; i < length; ++i) {
		embac_status_t status = embac_shell_feed(shell, data[i]);
		if (status != EMBAC_OK)
			return status;
	}
	return EMBAC_OK;
}
