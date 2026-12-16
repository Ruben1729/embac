/* C11 unified Bluetooth LE peripheral example; compiles identically against
 * STM32WB35 (stm32wb-ipcc) and nRF54LM20A (nrf54l-sdc). */
#include <embac/bluetooth.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct {
	embac_bt_t bt;
	embac_bt_gatt_service_t service;
	embac_bt_gatt_characteristic_t characteristics[2];
	uint8_t last_command[32];
	size_t last_command_length;
	bool connected;
	bool notify_enabled;
} example_bt_peripheral_t;

static void on_connected(const embac_bt_conn_t* connection, void* user) {
	(void)connection;
	example_bt_peripheral_t* ctx = user;
	ctx->connected = true;
}

static void on_disconnected(const embac_bt_conn_t* connection, uint8_t reason,
                            void* user) {
	(void)connection;
	(void)reason;
	example_bt_peripheral_t* ctx = user;
	ctx->connected = false;
	ctx->notify_enabled = false;
}

static void on_subscription(const embac_bt_conn_t* connection,
                            embac_bt_gatt_characteristic_t* characteristic,
                            bool enabled, void* user) {
	(void)connection;
	example_bt_peripheral_t* ctx = user;
	if (characteristic == &ctx->characteristics[1])
		ctx->notify_enabled = enabled;
}

static uint8_t on_command_write(const embac_bt_conn_t* connection,
                                embac_bt_gatt_characteristic_t* characteristic,
                                const uint8_t* data, size_t length,
                                void* user) {
	(void)connection;
	(void)characteristic;
	example_bt_peripheral_t* ctx = user;
	if (length > sizeof(ctx->last_command))
		return 0x0du; /* ATT Invalid Attribute Value Length */
	if (length)
		memcpy(ctx->last_command, data, length);
	ctx->last_command_length = length;
	return 0u;
}

embac_status_t example_bt_peripheral_start(example_bt_peripheral_t* ctx,
                                           const embac_clocks_t* clocks,
                                           const char* name,
                                           const uint8_t identity[6],
                                           uint32_t boot_timeout_ms) {
	if (!ctx)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	*ctx = (example_bt_peripheral_t){0};

	embac_bt_config_t config = embac_bt_config();
	embac_bt_with_clocks(&config, clocks);
	embac_bt_with_name(&config, name);
	embac_bt_with_identity(&config, identity);
	embac_bt_with_att_mtu(&config, 247u);
	embac_bt_with_callbacks(
	    &config, (embac_bt_conn_callbacks_t){.connected = on_connected,
	                                         .disconnected = on_disconnected,
	                                         .subscription_changed =
	                                             on_subscription,
	                                         .user = ctx});

	embac_status_t status = embac_bt_build(&config, &ctx->bt);
	if (status != EMBAC_OK)
		return status;

	ctx->characteristics[0] = (embac_bt_gatt_characteristic_t){
	    .uuid = EMBAC_BT_UUID16(0xfff1u),
	    .properties = EMBAC_BT_GATT_WRITE,
	    .maximum_length = sizeof(ctx->last_command),
	    .write = on_command_write,
	    .user = ctx};
	ctx->characteristics[1] = (embac_bt_gatt_characteristic_t){
	    .uuid = EMBAC_BT_UUID16(0xfff2u),
	    .properties = EMBAC_BT_GATT_READ | EMBAC_BT_GATT_NOTIFY,
	    .maximum_length = 32u};
	ctx->service = (embac_bt_gatt_service_t){
	    .uuid = EMBAC_BT_UUID16(0xfff0u),
	    .characteristics = ctx->characteristics,
	    .count = 2u};

	status = embac_bt_gatt_service_register(&ctx->bt, &ctx->service);
	if (status != EMBAC_OK)
		return status;

	status = embac_bt_enable(&ctx->bt, boot_timeout_ms);
	if (status != EMBAC_OK)
		return status;

	/* 100 ms .. 150 ms connectable advertising (0.625 ms units). */
	return embac_bt_le_adv_start(&ctx->bt, 0x00a0u, 0x00f0u);
}

embac_status_t example_bt_peripheral_step(example_bt_peripheral_t* ctx,
                                          const uint8_t* telemetry,
                                          size_t length) {
	if (!ctx)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = embac_bt_poll(&ctx->bt);
	if (status != EMBAC_OK)
		return status;
	if (ctx->connected && ctx->notify_enabled && telemetry && length) {
		if (length > embac_bt_value_capacity(&ctx->bt))
			return EMBAC_ERROR_INVALID_CONFIGURATION;
		return embac_bt_gatt_notify(&ctx->bt, &ctx->characteristics[1],
		                            telemetry, length);
	}
	return EMBAC_OK;
}

#ifndef EMBAC_EXAMPLES_LIBRARY
#include <embac/device.h>
#include <embac/hal/time.h>

static volatile uint32_t app_ticks_ms;
static uint32_t app_now_ms(void* user) {
	(void)user;
	return app_ticks_ms;
}

int main(void) {
	static embac_clocks_t clocks;
	static example_bt_peripheral_t peripheral;
	static const uint8_t identity[6] = {0x11u, 0x22u, 0x33u,
	                                    0x44u, 0x55u, 0xc0u};

	(void)embac_time_set_source(app_now_ms, NULL);
	embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
	if (embac_clocks_build(&ccfg, &clocks) != EMBAC_OK)
		return 1;

	if (example_bt_peripheral_start(&peripheral, &clocks, "embac-ble", identity,
	                                1000u) != EMBAC_OK)
		return 1;

	const uint8_t sample[4] = {1u, 2u, 3u, 4u};
	for (;;) {
		(void)example_bt_peripheral_step(&peripheral, sample, sizeof(sample));
	}
}
#endif
