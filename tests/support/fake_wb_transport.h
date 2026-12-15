#ifndef EMBAC_FAKE_WB_TRANSPORT_H
#define EMBAC_FAKE_WB_TRANSPORT_H
#include "wb_transport.h"
extern uint16_t embac_test_ble_opcode;
extern uint8_t embac_test_ble_parameters[255], embac_test_ble_length,
    embac_test_ble_status;
extern unsigned embac_test_ble_commands;
void embac_test_ble_event(uint8_t code, const uint8_t* payload,
                           uint8_t length);
#endif
