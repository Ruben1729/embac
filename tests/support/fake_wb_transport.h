#ifndef STMINI_FAKE_WB_TRANSPORT_H
#define STMINI_FAKE_WB_TRANSPORT_H
#include "wb_transport.h"
extern uint16_t stmini_test_ble_opcode;
extern uint8_t stmini_test_ble_parameters[255], stmini_test_ble_length,
    stmini_test_ble_status;
extern unsigned stmini_test_ble_commands;
void stmini_test_ble_event(uint8_t code, const uint8_t* payload,
                           uint8_t length);
#endif
