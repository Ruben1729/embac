#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <embac/bluetooth.h>
#include <embac/device.h>
#include <embac/hal/time.h>
#include <stdio.h>
#include <string.h>

#ifdef EMBAC_DEVICE_NRF54LM20A
#include "fake_nrf_bt_transport.h"
#include "internal.h"
#else
#include "fake_wb_transport.h"
#include "internal.h"
#include "wb_protocol.h"
#endif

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

/* --- Platform-specific transport fixture adapters --- */
#ifdef EMBAC_DEVICE_NRF54LM20A

static void bt_fixture_reset(void) {
	embac_nrf_test_reset();
	embac_fake_nrf_bt_reset();
}

static embac_clocks_config_t bt_fixture_clocks_config(void) {
	return embac_clocks_config(EMBAC_CLOCKS);
}

static void bt_fixture_push_connected(uint16_t handle, uint16_t interval,
                                      uint16_t timeout) {
	embac_nrf_bt_event_t evt = {
	    .type = EMBAC_NRF_BT_EVT_CONNECTED,
	    .connection = {.handle = handle,
	                   .mtu = 23u,
	                   .interval = interval,
	                   .timeout = timeout}};
	embac_fake_nrf_bt_push_event(&evt);
}

static void bt_fixture_push_subscription(uint16_t handle, uint16_t cccd_handle,
                                         bool enabled) {
	embac_nrf_bt_event_t evt = {.type = EMBAC_NRF_BT_EVT_GATT_SUBSCRIPTION,
	                            .connection.handle = handle,
	                            .attr_handle = cccd_handle,
	                            .subscribed = enabled};
	embac_fake_nrf_bt_push_event(&evt);
}

static void bt_fixture_push_write(uint16_t handle, uint16_t value_handle,
                                  const uint8_t* data, size_t length) {
	embac_nrf_bt_event_t evt = {.type = EMBAC_NRF_BT_EVT_GATT_WRITE,
	                            .connection.handle = handle,
	                            .attr_handle = value_handle,
	                            .length = length};
	memcpy(evt.data, data, length);
	embac_fake_nrf_bt_push_event(&evt);
}

static void bt_fixture_push_mtu(uint16_t handle, uint16_t mtu) {
	embac_nrf_bt_event_t evt = {.type = EMBAC_NRF_BT_EVT_MTU_UPDATED,
	                            .connection.handle = handle,
	                            .mtu = mtu};
	embac_fake_nrf_bt_push_event(&evt);
}

static void bt_fixture_push_disconnected(uint16_t handle, uint8_t reason) {
	embac_nrf_bt_event_t evt = {.type = EMBAC_NRF_BT_EVT_DISCONNECTED,
	                            .connection.handle = handle,
	                            .reason = reason};
	embac_fake_nrf_bt_push_event(&evt);
}

#else

static void bt_fixture_reset(void) { embac_test_reset(); }

static embac_clocks_config_t bt_fixture_clocks_config(void) {
	return embac_clocks_config(EMBAC_RCC);
}

static void bt_fixture_push_connected(uint16_t handle, uint16_t interval,
                                      uint16_t timeout) {
	uint8_t connection[19] = {1u,
	                          0u,
	                          (uint8_t)(handle & 0xffu),
	                          (uint8_t)(handle >> 8u),
	                          1u,
	                          1u,
	                          1u,
	                          2u,
	                          3u,
	                          4u,
	                          5u,
	                          6u,
	                          (uint8_t)(interval & 0xffu),
	                          (uint8_t)(interval >> 8u),
	                          0u,
	                          0u,
	                          (uint8_t)(timeout & 0xffu),
	                          (uint8_t)(timeout >> 8u),
	                          0u};
	embac_test_ble_event(0x3eu, connection, sizeof(connection));
}

static void bt_fixture_push_subscription(uint16_t handle, uint16_t cccd_handle,
                                         bool enabled) {
	uint8_t subscription[] = {1u,
	                          0x0cu,
	                          (uint8_t)(handle & 0xffu),
	                          (uint8_t)(handle >> 8u),
	                          (uint8_t)(cccd_handle & 0xffu),
	                          (uint8_t)(cccd_handle >> 8u),
	                          0u,
	                          0u,
	                          2u,
	                          0u,
	                          enabled ? 1u : 0u,
	                          0u};
	embac_test_ble_event(0xffu, subscription, sizeof(subscription));
}

static void bt_fixture_push_write(uint16_t handle, uint16_t value_handle,
                                  const uint8_t* data, size_t length) {
	uint8_t frame[16] = {0x13u,
	                     0x0cu,
	                     (uint8_t)(handle & 0xffu),
	                     (uint8_t)(handle >> 8u),
	                     (uint8_t)(value_handle & 0xffu),
	                     (uint8_t)(value_handle >> 8u),
	                     (uint8_t)length};
	memcpy(frame + 7u, data, length);
	embac_test_ble_event(0xffu, frame, 7u + length);
}

static void bt_fixture_push_mtu(uint16_t handle, uint16_t mtu) {
	uint8_t frame[] = {3u,
	                   0x0cu,
	                   (uint8_t)(handle & 0xffu),
	                   (uint8_t)(handle >> 8u),
	                   (uint8_t)(mtu & 0xffu),
	                   (uint8_t)(mtu >> 8u)};
	embac_test_ble_event(0xffu, frame, sizeof(frame));
}

static void bt_fixture_push_disconnected(uint16_t handle, uint8_t reason) {
	uint8_t frame[] = {0u, (uint8_t)(handle & 0xffu), (uint8_t)(handle >> 8u),
	                   reason};
	embac_test_ble_event(5u, frame, sizeof(frame));
}

static void test_wb_protocol_decode(void) {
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
}

#endif

int main(void) {
#ifndef EMBAC_DEVICE_NRF54LM20A
	test_wb_protocol_decode();
#endif

	bt_fixture_reset();
	assert(embac_time_set_source(now, NULL) == EMBAC_OK);

	embac_clocks_t clocks = {0};
	embac_clocks_config_t clock_config = bt_fixture_clocks_config();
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
#ifdef EMBAC_DEVICE_NRF54LM20A
	assert(strcmp(embac_bt_driver_name(&bluetooth), "nrf54l-sdc") == 0);
#endif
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
#ifdef EMBAC_DEVICE_NRF54LM20A
	assert(random[0] == 0xA0u && random[7] == 0xA7u);
#else
	assert(embac_test_ble_opcode == 0x2018u && embac_test_ble_length == 0u);
	for (unsigned i = 0; i < sizeof(random); ++i)
		assert(random[i] == (uint8_t)(0x41u + i % 8u));
	embac_test_ble_status = 0x12u;
	assert(embac_bt_random(&bluetooth, random, 1u) == EMBAC_ERROR_IO);
	embac_test_ble_status = 0u;
	assert(service._handle == 12u &&
	       characteristics[0]._declaration_handle == 13u &&
	       characteristics[1]._declaration_handle == 15u);
#endif

	assert(embac_bt_le_adv_start(&bluetooth, 0u, 0xf0u) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);
#ifndef EMBAC_DEVICE_NRF54LM20A
	embac_test_ble_status = 0x12u;
	assert(embac_bt_le_adv_start(&bluetooth, 0xa0u, 0xf0u) == EMBAC_ERROR_IO);
	assert(bluetooth.hci_status == 0x12u && bluetooth.state == EMBAC_BT_READY);
	embac_test_ble_status = 0u;
#endif
	assert(embac_bt_le_adv_start(&bluetooth, 0xa0u, 0xf0u) == EMBAC_OK);
	assert(bluetooth.state == EMBAC_BT_ADVERTISING);
	assert(embac_bt_le_adv_start(&bluetooth, 0xa0u, 0xf0u) ==
	       EMBAC_ERROR_RESOURCE_BUSY);

	bt_fixture_push_connected(0x42u, 24u, 200u);
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(connected_count == 1u && bluetooth.state == EMBAC_BT_CONNECTED);
	assert(bluetooth.connection.interval == 24u &&
	       bluetooth.connection.timeout == 200u);
	assert(embac_bt_value_capacity(&bluetooth) == 20u);
	assert(embac_bt_gatt_notify(&bluetooth, &characteristics[1], "abc", 3u) ==
	       EMBAC_ERROR_NOT_INITIALIZED);

	bt_fixture_push_subscription(
	    0x42u, (uint16_t)(characteristics[1]._declaration_handle + 2u), true);
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(subscription_count == 1u && characteristics[1]._subscribed);

	embac_bt_gatt_characteristic_t copied_char = characteristics[1];
	assert(embac_bt_gatt_notify(&bluetooth, &copied_char, "abc", 3u) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	assert(embac_bt_gatt_notify(&bluetooth, &characteristics[1], "abc", 21u) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	assert(embac_bt_gatt_notify(&bluetooth, &characteristics[1], "abc", 3u) ==
	       EMBAC_OK);
#ifdef EMBAC_DEVICE_NRF54LM20A
	assert(embac_fake_nrf_bt.gatt_notifies == 1u);
#else
	assert(embac_test_ble_opcode == 0xfd2cu &&
	       embac_test_ble_parameters[6] == 1u);
#endif
	assert(embac_bt_gatt_update(&bluetooth, &characteristics[1], "abc", 3u) ==
	       EMBAC_OK);
#ifndef EMBAC_DEVICE_NRF54LM20A
	assert(embac_test_ble_opcode == 0xfd2cu &&
	       embac_test_ble_parameters[6] == 0u);
#endif

	const uint8_t payload[3] = {'a', 'b', 'c'};
	bt_fixture_push_write(
	    0x42u, (uint16_t)(characteristics[0]._declaration_handle + 1u),
	    payload, sizeof(payload));
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK && writes == 1u);
#ifdef EMBAC_DEVICE_NRF54LM20A
	assert(embac_fake_nrf_bt.write_responses == 1u &&
	       embac_fake_nrf_bt.last_att_error == 0u);
#else
	assert(embac_test_ble_opcode == 0xfd26u &&
	       embac_test_ble_parameters[4] == 0u);
#endif

	write_error = 0x0du;
	bt_fixture_push_write(
	    0x42u, (uint16_t)(characteristics[0]._declaration_handle + 1u),
	    payload, sizeof(payload));
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK && writes == 2u);
#ifdef EMBAC_DEVICE_NRF54LM20A
	assert(embac_fake_nrf_bt.last_att_error == 0x0du);
#else
	assert(embac_test_ble_parameters[4] == 1u &&
	       embac_test_ble_parameters[5] == 0x0du);
#endif

#ifdef EMBAC_DEVICE_NRF54LM20A
	assert(embac_bt_exchange_mtu(&bluetooth) == EMBAC_OK);
#endif
	bt_fixture_push_mtu(0x42u, 247u);
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(bluetooth.connection.mtu == 247u &&
	       embac_bt_value_capacity(&bluetooth) == 240u);

	uint8_t large[240];
	memset(large, 0x5au, sizeof(large));
	assert(embac_bt_gatt_notify(&bluetooth, &characteristics[1], large,
	                            sizeof(large)) == EMBAC_OK);
#ifdef EMBAC_DEVICE_NRF54LM20A
	assert(embac_fake_nrf_bt.gatt_notifies == 2u);
#else
	assert(embac_test_ble_length == 252u &&
	       embac_test_ble_parameters[11] == 240u);
#endif

	assert(embac_bt_conn_disconnect(&bluetooth, 0x13u) == EMBAC_OK);
#ifndef EMBAC_DEVICE_NRF54LM20A
	assert(embac_test_ble_opcode == 0xfc93u && embac_test_ble_length == 3u);
	assert(embac_test_ble_parameters[0] == 0x42u &&
	       embac_test_ble_parameters[2] == 0x13u);
#endif
	bt_fixture_push_disconnected(0x42u, 0x13u);
	assert(embac_bt_poll(&bluetooth) == EMBAC_OK);
	assert(disconnected_count == 1u && !characteristics[1]._subscribed &&
	       bluetooth.state == EMBAC_BT_READY);
	assert(bluetooth.connection.handle == EMBAC_BT_CONN_NONE);
	assert(embac_bt_gatt_notify(&bluetooth, &characteristics[1], "abc", 3u) ==
	       EMBAC_ERROR_NOT_INITIALIZED);
	assert(embac_bt_le_adv_start(&bluetooth, 0xa0u, 0xf0u) == EMBAC_OK);
	assert(embac_bt_le_adv_stop(&bluetooth) == EMBAC_OK);

#ifndef EMBAC_DEVICE_NRF54LM20A
	/* A truncated peer event must never reach the application callback. */
	uint8_t truncated[2] = {1u, 0u};
	embac_test_ble_event(0x3eu, truncated, sizeof(truncated));
	assert(embac_bt_poll(&bluetooth) == EMBAC_ERROR_PROTOCOL);
	assert(bluetooth.state == EMBAC_BT_FAULT &&
	       bluetooth.malformed_events == 1u && connected_count == 1u);
#endif

	puts("Bluetooth unified HAL tests passed");
	return 0;
}
