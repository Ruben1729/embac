#ifndef EMBAC_WB_PROTOCOL_H
#define EMBAC_WB_PROTOCOL_H
#include <embac/hal/types.h>
/* The caller passes the serial event, excluding any linked-list header.
 * System command-complete begins at the buffer itself; BLE events follow 8
 * list bytes on the MCU. Never infer the offset from a host pointer size. */
embac_status_t embac_wb_decode_response(const uint8_t* event, size_t length,
                                          uint16_t opcode, uint8_t* response,
                                          size_t capacity, size_t* received);
#endif
