#include "fake_wb_transport.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <string.h>
stmini_wb_transport_info_t stmini_wb_info;
uint16_t stmini_test_ble_opcode;
uint8_t stmini_test_ble_parameters[255], stmini_test_ble_length,
    stmini_test_ble_status;
unsigned stmini_test_ble_commands;
static stmini_wb_event_t pending[8];
static unsigned count;
static uint16_t next_characteristic = 13u;
stmini_status_t stmini_wb_transport_init(const stmini_clocks_t* clocks) {
	(void)clocks;
	stmini_wb_info.ready = 1u;
	return STMINI_OK;
}
void stmini_wb_transport_poll(void) {}
bool stmini_wb_transport_event(stmini_wb_event_t* event) {
	if (!count)
		return false;
	*event = pending[0];
	--count;
	for (unsigned i = 0; i < count; ++i)
		pending[i] = pending[i + 1u];
	return true;
}
void stmini_test_ble_event(uint8_t code, const uint8_t* payload,
                           uint8_t length) {
	assert(count < 8u);
	stmini_wb_event_t* event = &pending[count++];
	event->data[0] = 4u;
	event->data[1] = code;
	event->data[2] = length;
	memcpy(event->data + 3u, payload, length);
	event->size = (uint16_t)(length + 3u);
}
stmini_status_t stmini_wb_system_command(uint16_t opcode,
                                         const void* parameters, uint8_t length,
                                         uint8_t* response, size_t capacity,
                                         size_t* received,
                                         uint32_t timeout_ms) {
	(void)parameters;
	(void)timeout_ms;
	assert(opcode == 0xfc66u && length == 46u && capacity >= 1u);
	response[0] = 0u;
	*received = 1u;
	return STMINI_OK;
}
stmini_status_t stmini_wb_ble_command(uint16_t opcode, const void* parameters,
                                      uint8_t length, uint8_t* response,
                                      size_t capacity, size_t* received,
                                      uint32_t timeout_ms) {
	(void)timeout_ms;
	stmini_test_ble_opcode = opcode;
	stmini_test_ble_length = length;
	++stmini_test_ble_commands;
	if (length)
		memcpy(stmini_test_ble_parameters, parameters, length);
	assert(capacity >= 1u);
	memset(response, 0, capacity);
	response[0] = stmini_test_ble_status;
	if (stmini_test_ble_status) {
		*received = 1u;
		return STMINI_OK;
	}
	*received = capacity;
	if (opcode == 0x2018u) {
		assert(capacity == 9u);
		for (unsigned i = 1; i < 9; ++i)
			response[i] = (uint8_t)(0x40u + i);
	} else if (opcode == 0xfc8au) {
		assert(capacity == 7u);
		response[1] = 5u;
		response[3] = 6u;
		response[5] = 8u;
	} else if (opcode == 0xfd02u) {
		assert(capacity == 3u);
		response[1] = 12u;
	} else if (opcode == 0xfd04u) {
		assert(capacity == 3u);
		response[1] = (uint8_t)next_characteristic;
		response[2] = (uint8_t)(next_characteristic >> 8u);
		next_characteristic += 2u;
	}
	return STMINI_OK;
}
