#ifndef EMBAC_WB_TRANSPORT_H
#define EMBAC_WB_TRANSPORT_H
#include <embac/hal/clocks.h>
typedef struct {
	uint16_t size;
	uint8_t data[258];
} embac_wb_event_t;
typedef struct {
	uint32_t fus_version, wireless_version, wireless_info;
	uint32_t received, released, dropped;
	uint8_t ready; /* 0 pending, 1 wireless, 2 FUS */
	embac_status_t error;
} embac_wb_transport_info_t;
extern embac_wb_transport_info_t embac_wb_info;
embac_status_t embac_wb_transport_init(const embac_clocks_t* clocks);
void embac_wb_transport_poll(void);
bool embac_wb_transport_event(embac_wb_event_t* event);
embac_status_t embac_wb_system_command(uint16_t opcode,
                                         const void* parameters, uint8_t length,
                                         uint8_t* response, size_t capacity,
                                         size_t* received, uint32_t timeout_ms);
embac_status_t embac_wb_ble_command(uint16_t opcode, const void* parameters,
                                      uint8_t length, uint8_t* response,
                                      size_t capacity, size_t* received,
                                      uint32_t timeout_ms);
#endif
