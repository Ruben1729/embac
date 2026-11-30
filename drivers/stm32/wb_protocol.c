#include "wb_protocol.h"

#include <string.h>
static uint16_t le16(const uint8_t* data) {
	return (uint16_t)(data[0] | ((uint16_t)data[1] << 8u));
}
stmini_status_t stmini_wb_decode_response(const uint8_t* event, size_t length,
                                          uint16_t opcode, uint8_t* response,
                                          size_t capacity, size_t* received) {
	if (!event || !received || (capacity && !response))
		return STMINI_ERROR_INVALID_CONFIGURATION;
	*received = 0u;
	if (length < 3u || length != (size_t)event[2] + 3u ||
	    (event[0] != 4u && event[0] != 0x11u))
		return STMINI_ERROR_PROTOCOL;
	if (event[1] == 0x0eu) {
		if (event[2] < 3u || le16(event + 4u) != opcode)
			return STMINI_ERROR_PROTOCOL;
		size_t size = (size_t)event[2] - 3u;
		if (size > capacity)
			return STMINI_ERROR_OVERFLOW;
		if (size)
			memcpy(response, event + 6u, size);
		*received = size;
		return STMINI_OK;
	}
	if (event[1] == 0x0fu) {
		if (event[2] != 4u || le16(event + 5u) != opcode)
			return STMINI_ERROR_PROTOCOL;
		if (!capacity)
			return STMINI_ERROR_OVERFLOW;
		response[0] = event[3];
		*received = 1u;
		return STMINI_OK;
	}
	return STMINI_ERROR_PROTOCOL;
}
