#include "fake_nrf_bt_transport.h"

#include <string.h>

embac_nrf_bt_transport_info_t embac_nrf_bt_info;
embac_fake_nrf_bt_state_t embac_fake_nrf_bt;

static embac_nrf_bt_event_t queue[16];
static size_t head, tail;
static uint16_t next_handle;

void embac_fake_nrf_bt_reset(void) {
	memset(&embac_nrf_bt_info, 0, sizeof(embac_nrf_bt_info));
	memset(&embac_fake_nrf_bt, 0, sizeof(embac_fake_nrf_bt));
	embac_fake_nrf_bt.next_ready = 1u;
	head = tail = 0u;
	next_handle = 0x10u;
}

void embac_fake_nrf_bt_push_event(const embac_nrf_bt_event_t* event) {
	if (tail - head < 16u)
		queue[tail++ & 15u] = *event;
}

embac_status_t embac_nrf_bt_transport_init(const embac_clocks_t* clocks,
                                           const uint8_t identity[6],
                                           const char* name, uint16_t att_mtu) {
	(void)clocks;
	(void)identity;
	(void)name;
	(void)att_mtu;
	++embac_fake_nrf_bt.init_calls;
	embac_nrf_bt_info.ready = embac_fake_nrf_bt.next_ready;
	return EMBAC_OK;
}

embac_status_t embac_nrf_bt_transport_add_service(
    embac_bt_gatt_service_t* service) {
	service->_handle = next_handle;
	next_handle = (uint16_t)(next_handle + 1u);
	return EMBAC_OK;
}

embac_status_t embac_nrf_bt_transport_add_characteristic(
    embac_bt_gatt_service_t* service,
    embac_bt_gatt_characteristic_t* characteristic) {
	characteristic->_service_handle = service->_handle;
	characteristic->_declaration_handle = next_handle;
	next_handle = (uint16_t)(next_handle +
	                         ((characteristic->properties &
	                           EMBAC_BT_GATT_NOTIFY)
	                              ? 3u
	                              : 2u));
	return EMBAC_OK;
}

void embac_nrf_bt_transport_poll(void) {}

bool embac_nrf_bt_transport_event(embac_nrf_bt_event_t* event) {
	if (head == tail)
		return false;
	*event = queue[head++ & 15u];
	return true;
}

embac_status_t embac_nrf_bt_transport_write_response(uint16_t conn_handle,
                                                     uint16_t attr_handle,
                                                     uint8_t att_error) {
	(void)conn_handle;
	(void)attr_handle;
	++embac_fake_nrf_bt.write_responses;
	embac_fake_nrf_bt.last_att_error = att_error;
	return EMBAC_OK;
}

embac_status_t embac_nrf_bt_transport_random(void* output, size_t length) {
	uint8_t* out = output;
	for (size_t i = 0; i < length; ++i)
		out[i] = (uint8_t)(0xA0u + i);
	return EMBAC_OK;
}

embac_status_t embac_nrf_bt_transport_adv_start(uint16_t minimum,
                                                uint16_t maximum,
                                                const char* name) {
	(void)minimum;
	(void)maximum;
	(void)name;
	++embac_fake_nrf_bt.adv_starts;
	return EMBAC_OK;
}

embac_status_t embac_nrf_bt_transport_adv_stop(void) {
	++embac_fake_nrf_bt.adv_stops;
	return EMBAC_OK;
}

embac_status_t embac_nrf_bt_transport_disconnect(uint16_t conn_handle,
                                                 uint8_t reason) {
	(void)conn_handle;
	(void)reason;
	++embac_fake_nrf_bt.disconnects;
	return EMBAC_OK;
}

embac_status_t embac_nrf_bt_transport_exchange_mtu(uint16_t conn_handle) {
	(void)conn_handle;
	++embac_fake_nrf_bt.mtu_exchanges;
	return EMBAC_OK;
}

embac_status_t embac_nrf_bt_transport_gatt_update(
    embac_bt_gatt_characteristic_t* characteristic, const void* data,
    size_t length) {
	(void)characteristic;
	(void)data;
	(void)length;
	++embac_fake_nrf_bt.gatt_updates;
	return EMBAC_OK;
}

embac_status_t embac_nrf_bt_transport_gatt_notify(
    uint16_t conn_handle, embac_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length) {
	(void)conn_handle;
	(void)characteristic;
	(void)data;
	(void)length;
	++embac_fake_nrf_bt.gatt_notifies;
	if (embac_fake_nrf_bt.next_notify_status != EMBAC_OK) {
		embac_status_t status = embac_fake_nrf_bt.next_notify_status;
		embac_fake_nrf_bt.next_notify_status = EMBAC_OK;
		return status;
	}
	return EMBAC_OK;
}

uint32_t embac_nrf_bt_transport_tx_count(void) {
	return embac_fake_nrf_bt.adv_starts * 3u;
}
