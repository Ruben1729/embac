#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <embac/bluetooth.h>
#include <string.h>

#include "fake_wb_transport.h"
#include "internal.h"
#include "wb_protocol.h"
static uint32_t ticks;
static uint32_t now(void* user) {
	(void)user;
	return ticks++;
}
static embac_bt_t bluetooth;
static unsigned connected_count, disconnected_count, subscription_count, writes;
static uint8_t write_error;
static void connected(const embac_bt_conn_t* connection, void* user) {
	(void)user;
	assert(connection->handle == 0x42u);
	++connected_count;
	assert(embac_bt_poll(&bluetooth) == EMBAC_ERROR_RESOURCE_BUSY);
}
static void disconnected(const embac_bt_conn_t* connection, uint8_t reason,
                         void* user) {
	(void)user;
	assert(connection->handle == 0x42u && reason == 0x13u);
	++disconnected_count;
	assert(embac_bt_le_adv_start(&bluetooth, 0xa0u, 0xf0u) ==
	       EMBAC_ERROR_RESOURCE_BUSY);
}
static void subscribed(const embac_bt_conn_t* connection,
                       embac_bt_gatt_characteristic_t* characteristic,
                       bool enabled, void* user) {
	(void)user;
	assert(connection->handle == 0x42u && characteristic && enabled);
	++subscription_count;
}
static uint8_t receive(const embac_bt_conn_t* connection,
                       embac_bt_gatt_characteristic_t* characteristic,
                       const uint8_t* data, size_t length, void* user) {
	(void)user;
	assert(connection->handle == 0x42u && characteristic && length == 3u &&
	       !memcmp(data, "abc", 3u));
	++writes;
	return write_error;
}
int main(void) {
	/* Actual FUS headerless response from hardware: type 0x11, complete, 2
	 * bytes. */
	uint8_t fus[] = {0x11u, 0x0eu, 5u, 0xffu, 0x52u, 0xfcu, 0u, 0u};
	uint8_t response[8] = {0};
	size_t received = 99u;
	assert(embac_wb_decode_response(fus, sizeof(fus), 0xfc52u, response,
	                                 sizeof(response), &received) == EMBAC_OK);
	assert(received == 2u && response[0] == 0u && response[1] == 0u);
	assert(embac_wb_decode_response(fus, sizeof(fus), 0xfc54u, response,
	                                 sizeof(response),
	                                 &received) == EMBAC_ERROR_PROTOCOL);
	assert(embac_wb_decode_response(fus, sizeof(fus) - 1u, 0xfc52u, response,
	                                 sizeof(response),
	                                 &received) == EMBAC_ERROR_PROTOCOL);
	assert(embac_wb_decode_response(fus, sizeof(fus), 0xfc52u, response, 1u,
	                                 &received) == EMBAC_ERROR_OVERFLOW);
	uint8_t status[] = {4u, 0x0fu, 4u, 0x12u, 1u, 6u, 4u};
	assert(embac_wb_decode_response(status, sizeof(status), 0x0406u, response,
	                                 sizeof(response), &received) == EMBAC_OK);
	assert(received == 1u && response[0] == 0x12u);
	embac_test_reset();
	assert(embac_time_set_source(now, NULL) == EMBAC_OK);
	embac_clocks_t clocks = {0};
	embac_clocks_config_t clock_config = embac_clocks_config(EMBAC_RCC);
	assert(embac_clocks_build(&clock_config, &clocks) == EMBAC_OK);
	embac_bt_config_t config = embac_bt_config();
	config.clocks = &clocks;
	assert(embac_bt_build(&config, &bluetooth) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	config.identity[0] = 1u;
	config.identity[5] = 0xc0u;
	config.name = "123456789012345678901";
	assert(embac_bt_build(&config, &bluetooth) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	config.name = "embac-test";
	config.att_mtu = 247u;
	config.callbacks = (embac_bt_conn_callbacks_t){
	    .connected = connected,
	    .disconnected = disconnected,
	    .subscription_changed = subscribed};
	assert(embac_bt_build(&config, &bluetooth) == EMBAC_OK);
	assert(embac_clocks_deinit(&clocks) == EMBAC_ERROR_RESOURCE_BUSY);
	embac_bt_t copy = bluetooth;
	assert(embac_bt_poll(&copy) == EMBAC_ERROR_NOT_INITIALIZED);
	embac_bt_gatt_characteristic_t characteristics[] = {
	    {.uuid = EMBAC_BT_UUID16(0xfff1),
	     .properties = EMBAC_BT_GATT_WRITE,
	     .maximum_length = 20u,
	     .write = receive},
	    {.uuid = EMBAC_BT_UUID16(0xfff2),
	     .properties = EMBAC_BT_GATT_READ | EMBAC_BT_GATT_NOTIFY,
	     .maximum_length = 20u}};
	embac_bt_gatt_service_t service = {.uuid = EMBAC_BT_UUID16(0xfff0),
	                                    .characteristics = characteristics,
	                                    .count = 2u};
	characteristics[0].maximum_length = 241u;
	assert(embac_bt_gatt_service_register(&bluetooth, &service) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	characteristics[0].maximum_length = 240u;
	characteristics[1].maximum_length = 240u;
	assert(embac_bt_gatt_service_register(&bluetooth, &service) == EMBAC_OK);
	assert(embac_bt_gatt_service_register(&bluetooth, &service) ==
	       EMBAC_ERROR_RESOURCE_BUSY);
	assert(embac_bt_enable(&bluetooth, 100u) == EMBAC_OK);
	assert(bluetooth.state == EMBAC_BT_READY);
	uint8_t random[13] = {0};
	assert(embac_bt_random(&copy, random, sizeof(random)) ==
	       EMBAC_ERROR_NOT_INITIALIZED);
	assert(embac_bt_random(&bluetooth, NULL, 1u) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	assert(embac_bt_random(&bluetooth, random, sizeof(random)) == EMBAC_OK);
	assert(embac_test_ble_opcode == 0x2018u && embac_test_ble_length == 0u);
	for (unsigned i = 0; i < sizeof(random); ++i)
		assert(random[i] == (uint8_t)(0x41u + i % 8u));
	embac_test_ble_status = 0x12u;
	assert(embac_bt_random(&bluetooth, random, 1u) == EMBAC_ERROR_IO);
	embac_test_ble_status = 0u;
	assert(service._handle == 12u &&
	       characteristics[0]._declaration_handle == 13u &&
	       characteristics[1]._declaration_handle == 15u);
	assert(embac_bt_le_adv_start(&bluetooth, 0u, 0xf0u) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	embac_test_ble_status = 0x12u;
	assert(embac_bt_le_adv_start(&bluetooth, 0xa0u, 0xf0u) == EMBAC_ERROR_IO);
	assert(bluetooth.hci_status == 0x12u && bluetooth.state == EMBAC_BT_READY);
	embac_test_ble_status = 0;
	assert(embac_bt_le_adv_start(&bluetooth, 0xa0u, 0xf0u) == EMBAC_OK);
	assert(embac_bt_le_adv_start(&bluetooth, 0xa0u, 0xf0u) ==
	       EMBAC_ERROR_RESOURCE_BUSY);
	uint8_t connection[19] = {1u, 0u, 0x42u, 0u, 1u, 1u, 1u,   2u, 3u, 4u,
	                          5u, 6u, 24u,   0u, 0u, 0u, 200u, 0u, 0u};
	embac_test_ble_event(0x3eu, connection, sizeof(connection));
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(connected_count == 1u && bluetooth.state == EMBAC_BT_CONNECTED);
	assert(bluetooth.connection.interval == 24u &&
	       bluetooth.connection.timeout == 200u);
	assert(embac_bt_value_capacity(&bluetooth) == 20u);
	assert(embac_bt_gatt_notify(&bluetooth, &characteristics[1], "abc", 3u) ==
	       EMBAC_ERROR_NOT_INITIALIZED);
	uint8_t subscription[] = {1u, 0x0cu, 0x42u, 0u, 17u, 0u,
	                          0u, 0u,    2u,    0u, 1u,  0u};
	embac_test_ble_event(0xffu, subscription, sizeof(subscription));
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(subscription_count == 1u && characteristics[1]._subscribed);
	embac_bt_gatt_characteristic_t copied_char = characteristics[1];
	assert(embac_bt_gatt_notify(&bluetooth, &copied_char, "abc", 3u) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	assert(embac_bt_gatt_notify(&bluetooth, &characteristics[1], "abc", 21u) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	assert(embac_bt_gatt_notify(&bluetooth, &characteristics[1], "abc", 3u) ==
	       EMBAC_OK);
	assert(embac_test_ble_opcode == 0xfd2cu &&
	       embac_test_ble_parameters[6] == 1u);
	assert(embac_bt_gatt_update(&bluetooth, &characteristics[1], "abc", 3u) ==
	       EMBAC_OK);
	assert(embac_test_ble_opcode == 0xfd2cu &&
	       embac_test_ble_parameters[6] == 0u);
	uint8_t write[] = {0x13u, 0x0cu, 0x42u, 0u, 14u, 0u, 3u, 'a', 'b', 'c'};
	embac_test_ble_event(0xffu, write, sizeof(write));
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK && writes == 1u);
	assert(embac_test_ble_opcode == 0xfd26u &&
	       embac_test_ble_parameters[4] == 0u);
	write_error = 0x0du;
	embac_test_ble_event(0xffu, write, sizeof(write));
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK && writes == 2u);
	assert(embac_test_ble_parameters[4] == 1u &&
	       embac_test_ble_parameters[5] == 0x0du);
	uint8_t mtu[] = {3u, 0x0cu, 0x42u, 0u, 247u, 0u};
	embac_test_ble_event(0xffu, mtu, sizeof(mtu));
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(bluetooth.connection.mtu == 247u &&
	       embac_bt_value_capacity(&bluetooth) == 240u);
	uint8_t large[240];
	memset(large, 0x5au, sizeof(large));
	assert(embac_bt_gatt_notify(&bluetooth, &characteristics[1], large,
	                             sizeof(large)) == EMBAC_OK);
	assert(embac_test_ble_length == 252u &&
	       embac_test_ble_parameters[11] == 240u);
	uint8_t disconnect[] = {0u, 0x42u, 0u, 0x13u};
	assert(embac_bt_conn_disconnect(&bluetooth, 0x13u) == EMBAC_OK);
	assert(embac_test_ble_opcode == 0xfc93u && embac_test_ble_length == 3u);
	assert(embac_test_ble_parameters[0] == 0x42u &&
	       embac_test_ble_parameters[2] == 0x13u);
	embac_test_ble_event(5u, disconnect, sizeof(disconnect));
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(disconnected_count == 1u && !characteristics[1]._subscribed &&
	       bluetooth.state == EMBAC_BT_READY);
	assert(bluetooth.connection.handle == EMBAC_BT_CONN_NONE);
	assert(embac_bt_gatt_notify(&bluetooth, &characteristics[1], "abc", 3u) ==
	       EMBAC_ERROR_NOT_INITIALIZED);
	assert(embac_bt_le_adv_start(&bluetooth, 0xa0u, 0xf0u) == EMBAC_OK);
	assert(embac_bt_le_adv_stop(&bluetooth) == EMBAC_OK);
	/* A truncated peer event must never reach the application callback. */
	embac_test_ble_event(0x3eu, connection, 2u);
	assert(embac_bt_poll(&bluetooth) == EMBAC_ERROR_PROTOCOL);
	assert(bluetooth.state == EMBAC_BT_FAULT &&
	       bluetooth.malformed_events == 1u && connected_count == 1u);
	puts(
	    "Bluetooth: serialization, ownership, configuration, callbacks, "
	    "writes/rejection, subscriptions, reconnect policy and malformed "
	    "events passed");
	return 0;
}
