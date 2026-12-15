#ifndef EMBAC_FAKE_NRF_BT_TRANSPORT_H
#define EMBAC_FAKE_NRF_BT_TRANSPORT_H
#include "nrf_bt_transport.h"

typedef struct {
	unsigned init_calls, adv_starts, adv_stops, disconnects, mtu_exchanges,
	    gatt_updates, gatt_notifies, write_responses;
	uint8_t last_att_error;
	embac_status_t next_notify_status;
	uint8_t next_ready;
} embac_fake_nrf_bt_state_t;

extern embac_fake_nrf_bt_state_t embac_fake_nrf_bt;

void embac_fake_nrf_bt_reset(void);
void embac_fake_nrf_bt_push_event(const embac_nrf_bt_event_t* event);
#endif
