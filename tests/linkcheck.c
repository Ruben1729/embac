/* Link-only ARM fixture, NOT a bootable image. Application firmware supplies
 * its own C runtime, startup/vector table, memory map, and time source. */
#include <stddef.h>
void* memset(void* destination, int value, size_t length) {
	volatile unsigned char* p = destination;
	for (size_t i = 0; i < length; ++i)
		p[i] = (unsigned char)value;
	return destination;
}
void* memcpy(void* destination, const void* source, size_t length) {
	unsigned char* out = destination;
	const unsigned char* in = source;
	for (size_t i = 0; i < length; ++i)
		out[i] = in[i];
	return destination;
}
void stmini_linkcheck_entry(void) {
	for (;;) {
	}
}
