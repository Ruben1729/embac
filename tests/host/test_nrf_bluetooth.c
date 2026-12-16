#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <embac/bluetooth.h>
#include <embac/device.h>
#include <embac/hal/time.h>
#include <stdio.h>
#include <string.h>

#include "fake_nrf_bt_transport.h"
#include "internal.h"

static uint32_t ticks;
static uint32_t now_ms(void* user) {
	(void)user;
	return ticks++;
}

static embac_bt_t bluetooth;
static unsigned connected_count, disconnected_count, subscription_count, writes;
static uint8_t write_error;

static void connected(const embac_bt_conn_t* connection, void* user) {
	(void)user;
	assert(connection->handle == 0x55u);
	++connected_count;
	assert(embac_bt_poll(&bluetooth) == EMBAC_ERROR_RESOURCE_BUSY);
}

static void disconnected(const embac_bt_conn_t* connection, uint8_t reason,
                         void* user) {
	(void)user;
	assert(connection->handle == 0x55u && reason == 0x13u);
	++disconnected_count;
	assert(embac_bt_le_adv_start(&bluetooth, 0xa0u, 0xf0u) ==
	       EMBAC_ERROR_RESOURCE_BUSY);
}

static void subscribed(const embac_bt_conn_t* connection,
                       embac_bt_gatt_characteristic_t* characteristic,
                       bool enabled, void* user) {
	(void)user;
	assert(connection->handle == 0x55u && characteristic && enabled);
	++subscription_count;
}

static uint8_t receive(const embac_bt_conn_t* connection,
                       embac_bt_gatt_characteristic_t* characteristic,
                       const uint8_t* data, size_t length, void* user) {
	(void)user;
	assert(connection->handle == 0x55u && characteristic && length == 3u &&
	       !memcmp(data, "nrf", 3u));
	++writes;
	return write_error;
}

int main(void) {
	embac_nrf_test_reset();
	embac_fake_nrf_bt_reset();
	assert(embac_time_set_source(now_ms, NULL) == EMBAC_OK);

	embac_clocks_t clocks = {0};
	embac_clocks_config_t clock_config = embac_clocks_config(EMBAC_CLOCKS);
	assert(embac_clocks_build(&clock_config, &clocks) == EMBAC_OK);

	embac_bt_config_t config = embac_bt_config();
	embac_bt_with_clocks(&config, &clocks);
	uint8_t identity[6] = {1u, 2u, 3u, 4u, 5u, 0xc0u};
	embac_bt_with_identity(&config, identity);
	embac_bt_with_name(&config, "embac-nrf54");
	embac_bt_with_att_mtu(&config, 247u);
	embac_bt_with_callbacks(&config,
	                        (embac_bt_conn_callbacks_t){
	                            .connected = connected,
	                            .disconnected = disconnected,
	                            .subscription_changed = subscribed});
	assert(embac_bt_build(&config, &bluetooth) == EMBAC_OK);
	assert(strcmp(embac_bt_driver_name(&bluetooth), "nrf54l-sdc") == 0);
	assert(embac_clocks_deinit(&clocks) == EMBAC_ERROR_RESOURCE_BUSY);

	embac_bt_gatt_characteristic_t characteristics[] = {
	    {.uuid = EMBAC_BT_UUID16(0xfff1),
	     .properties = EMBAC_BT_GATT_WRITE,
	     .maximum_length = 240u,
	     .write = receive},
	    {.uuid = EMBAC_BT_UUID16(0xfff2),
	     .properties = EMBAC_BT_GATT_READ | EMBAC_BT_GATT_NOTIFY,
	     .maximum_length = 240u}};
	embac_bt_gatt_service_t service = {.uuid = EMBAC_BT_UUID16(0xfff0),
	                                   .characteristics = characteristics,
	                                   .count = 2u};
	assert(embac_bt_gatt_service_register(&bluetooth, &service) == EMBAC_OK);
	assert(embac_bt_enable(&bluetooth, 100u) == EMBAC_OK);
	assert(bluetooth.state == EMBAC_BT_READY);

	uint8_t random[8] = {0};
	assert(embac_bt_random(&bluetooth, random, sizeof(random)) == EMBAC_OK);
	assert(random[0] == 0xA0u && random[7] == 0xA7u);

	assert(embac_bt_le_adv_start(&bluetooth, 0xa0u, 0xf0u) == EMBAC_OK);
	assert(bluetooth.state == EMBAC_BT_ADVERTISING);

	embac_nrf_bt_event_t conn_evt = {
	    .type = EMBAC_NRF_BT_EVT_CONNECTED,
	    .connection = {.handle = 0x55u, .mtu = 23u, .interval = 24u}};
	embac_fake_nrf_bt_push_event(&conn_evt);
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(connected_count == 1u && bluetooth.state == EMBAC_BT_CONNECTED);
	assert(embac_bt_value_capacity(&bluetooth) == 20u);

	assert(embac_bt_exchange_mtu(&bluetooth) == EMBAC_OK);
	embac_nrf_bt_event_t mtu_evt = {
	    .type = EMBAC_NRF_BT_EVT_MTU_UPDATED,
	    .connection.handle = 0x55u,
	    .mtu = 185u};
	embac_fake_nrf_bt_push_event(&mtu_evt);
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(embac_bt_value_capacity(&bluetooth) == 182u);

	embac_nrf_bt_event_t write_evt = {
	    .type = EMBAC_NRF_BT_EVT_GATT_WRITE,
	    .connection.handle = 0x55u,
	    .attr_handle = (uint16_t)(characteristics[0]._declaration_handle + 1u),
	    .data = {'n', 'r', 'f'},
	    .length = 3u};
	embac_fake_nrf_bt_push_event(&write_evt);
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(writes == 1u && embac_fake_nrf_bt.write_responses == 1u &&
	       embac_fake_nrf_bt.last_att_error == 0u);

	write_error = 0x0du;
	embac_fake_nrf_bt_push_event(&write_evt);
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(writes == 2u && embac_fake_nrf_bt.last_att_error == 0x0du);

	embac_nrf_bt_event_t sub_evt = {
	    .type = EMBAC_NRF_BT_EVT_GATT_SUBSCRIPTION,
	    .connection.handle = 0x55u,
	    .attr_handle = (uint16_t)(characteristics[1]._declaration_handle + 2u),
	    .subscribed = true};
	embac_fake_nrf_bt_push_event(&sub_evt);
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(subscription_count == 1u);

	uint8_t payload[4] = {1u, 2u, 3u, 4u};
	assert(embac_bt_gatt_update(&bluetooth, &characteristics[1], payload,
	                            sizeof(payload)) == EMBAC_OK);
	assert(embac_bt_gatt_notify(&bluetooth, &characteristics[1], payload,
	                            sizeof(payload)) == EMBAC_OK);
	assert(embac_fake_nrf_bt.gatt_notifies == 1u);

	assert(embac_bt_conn_disconnect(&bluetooth, 0x13u) == EMBAC_OK);
	embac_nrf_bt_event_t disc_evt = {.type = EMBAC_NRF_BT_EVT_DISCONNECTED,
	                                 .connection.handle = 0x55u,
	                                 .reason = 0x13u};
	embac_fake_nrf_bt_push_event(&disc_evt);
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(disconnected_count == 1u && bluetooth.state == EMBAC_BT_READY);

	puts("nRF54LM20A Bluetooth tests passed");
	return 0;
}
