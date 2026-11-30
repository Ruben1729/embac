/* Freestanding declarations for ST's command serializers; no libc required. */
#ifndef STMINI_FREESTANDING_STRING_H
#define STMINI_FREESTANDING_STRING_H
#include <stddef.h>
void* memcpy(void* destination, const void* source, size_t length);
void* memset(void* destination, int value, size_t length);
int memcmp(const void* left, const void* right, size_t length);
size_t strlen(const char* string);
#endif
