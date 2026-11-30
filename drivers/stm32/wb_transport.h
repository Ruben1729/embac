#ifndef STMINI_WB_TRANSPORT_H
#define STMINI_WB_TRANSPORT_H
#include <stmini/hal/clocks.h>
typedef struct {
	uint16_t size;
	uint8_t data[258];
} stmini_wb_event_t;
typedef struct {
	uint32_t fus_version, wireless_version, wireless_info;
	uint32_t received, released, dropped;
	uint8_t ready; /* 0 pending, 1 wireless, 2 FUS */
	stmini_status_t error;
} stmini_wb_transport_info_t;
extern stmini_wb_transport_info_t stmini_wb_info;
stmini_status_t stmini_wb_transport_init(const stmini_clocks_t* clocks);
void stmini_wb_transport_poll(void);
bool stmini_wb_transport_event(stmini_wb_event_t* event);
stmini_status_t stmini_wb_system_command(uint16_t opcode,
                                         const void* parameters, uint8_t length,
                                         uint8_t* response, size_t capacity,
                                         size_t* received, uint32_t timeout_ms);
stmini_status_t stmini_wb_ble_command(uint16_t opcode, const void* parameters,
                                      uint8_t length, uint8_t* response,
                                      size_t capacity, size_t* received,
                                      uint32_t timeout_ms);
#endif
