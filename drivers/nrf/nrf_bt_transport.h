/* Lower-level nRF54L Bluetooth radio/controller transport contract.
 * Link an application/SDC+MPSL adapter on hardware, or fake_nrf_bt_transport
 * in host tests. */
#ifndef EMBAC_NRF_BT_TRANSPORT_H
#define EMBAC_NRF_BT_TRANSPORT_H
#include <embac/bluetooth.h>

typedef enum {
	EMBAC_NRF_BT_EVT_CONNECTED = 1,
	EMBAC_NRF_BT_EVT_DISCONNECTED = 2,
	EMBAC_NRF_BT_EVT_MTU_UPDATED = 3,
	EMBAC_NRF_BT_EVT_GATT_WRITE = 4,
	EMBAC_NRF_BT_EVT_GATT_SUBSCRIPTION = 5,
	EMBAC_NRF_BT_EVT_MALFORMED = 6
} embac_nrf_bt_event_type_t;

typedef struct {
	embac_nrf_bt_event_type_t type;
	embac_bt_conn_t connection;
	uint8_t reason;
	uint16_t mtu;
	uint16_t attr_handle;
	bool subscribed;
	uint8_t data[EMBAC_BT_MAX_VALUE];
	size_t length;
} embac_nrf_bt_event_t;

typedef struct {
	uint8_t ready; /* 0 pending, 1 ready, 2 needs controller/SDC */
	embac_status_t error;
} embac_nrf_bt_transport_info_t;

extern embac_nrf_bt_transport_info_t embac_nrf_bt_info;

embac_status_t embac_nrf_bt_transport_init(const embac_clocks_t* clocks,
                                           const uint8_t identity[6],
                                           const char* name, uint16_t att_mtu);
embac_status_t embac_nrf_bt_transport_add_service(
    embac_bt_gatt_service_t* service);
embac_status_t embac_nrf_bt_transport_add_characteristic(
    embac_bt_gatt_service_t* service,
    embac_bt_gatt_characteristic_t* characteristic);
void embac_nrf_bt_transport_poll(void);
bool embac_nrf_bt_transport_event(embac_nrf_bt_event_t* event);
embac_status_t embac_nrf_bt_transport_write_response(uint16_t conn_handle,
                                                     uint16_t attr_handle,
                                                     uint8_t att_error);
embac_status_t embac_nrf_bt_transport_random(void* output, size_t length);
embac_status_t embac_nrf_bt_transport_adv_start(uint16_t minimum,
                                                uint16_t maximum,
                                                const char* name);
embac_status_t embac_nrf_bt_transport_adv_stop(void);
embac_status_t embac_nrf_bt_transport_disconnect(uint16_t conn_handle,
                                                 uint8_t reason);
embac_status_t embac_nrf_bt_transport_exchange_mtu(uint16_t conn_handle);
embac_status_t embac_nrf_bt_transport_gatt_update(
    embac_bt_gatt_characteristic_t* characteristic, const void* data,
    size_t length);
embac_status_t embac_nrf_bt_transport_gatt_notify(
    uint16_t conn_handle, embac_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length);
uint32_t embac_nrf_bt_transport_tx_count(void);

#endif
