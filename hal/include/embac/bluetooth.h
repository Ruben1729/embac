/* Unified foreground Bluetooth LE peripheral HAL across platforms.
 * Lower-level radio/controller/stack operations are supplied by a platform
 * driver (e.g. STM32WB CPU2 IPCC or nRF54L SDC/HCI). */
#ifndef EMBAC_BLUETOOTH_H
#define EMBAC_BLUETOOTH_H
#include <embac/hal/clocks.h>
/* Conservative GATT value limit shared across supported controllers. */
#define EMBAC_BT_MAX_VALUE 240u
#define EMBAC_BT_MAX_SERVICES 4u
#define EMBAC_BT_MAX_CHARACTERISTICS 16u
#define EMBAC_BT_CONN_NONE UINT16_MAX
typedef enum {
	EMBAC_BT_CONFIGURED,
	EMBAC_BT_BOOTING,
	EMBAC_BT_NEEDS_FIRMWARE,
	EMBAC_BT_READY,
	EMBAC_BT_ADVERTISING,
	EMBAC_BT_CONNECTED,
	EMBAC_BT_FAULT
} embac_bt_state_t;
typedef struct {
	uint8_t type, value[16];
} embac_bt_uuid_t;
#define EMBAC_BT_UUID16(value_)                                             \
	{                                                                       \
		.type = 1u, .value = {(uint8_t)(value_), (uint8_t)((value_) >> 8u) } \
	}
/* UUID128 bytes use the Bluetooth little-endian wire order. */
#define EMBAC_BT_UUID128(...)                \
	{                                        \
		.type = 2u, .value = { __VA_ARGS__ } \
	}
enum {
	EMBAC_BT_GATT_READ = 0x02u,
	EMBAC_BT_GATT_WRITE = 0x08u,
	EMBAC_BT_GATT_NOTIFY = 0x10u
};
typedef struct {
	uint16_t handle;
	uint8_t peer_type, peer[6];
	uint16_t interval, latency, timeout, mtu;
} embac_bt_conn_t;
struct embac_bt_gatt_characteristic;
struct embac_bt_driver;
/* Return zero to accept or an ATT error (e.g. 0x0d invalid length) to reject.
 * Data is valid for this call only. Callbacks must not reenter Bluetooth APIs.
 */
typedef uint8_t (*embac_bt_write_fn)(
    const embac_bt_conn_t* connection,
    struct embac_bt_gatt_characteristic* characteristic, const uint8_t* data,
    size_t length, void* user);
typedef struct embac_bt_gatt_characteristic {
	embac_bt_uuid_t uuid;
	uint8_t properties, maximum_length;
	const uint8_t* initial_value;
	uint8_t initial_length;
	embac_bt_write_fn write;
	void* user;
	uint16_t _service_handle, _declaration_handle;
	bool _subscribed;
} embac_bt_gatt_characteristic_t;
typedef struct {
	embac_bt_uuid_t uuid;
	embac_bt_gatt_characteristic_t* characteristics;
	size_t count;
	uint16_t _handle;
} embac_bt_gatt_service_t;
typedef struct {
	void (*connected)(const embac_bt_conn_t* connection, void* user);
	void (*disconnected)(const embac_bt_conn_t* connection, uint8_t reason,
	                     void* user);
	void (*subscription_changed)(
	    const embac_bt_conn_t* connection,
	    embac_bt_gatt_characteristic_t* characteristic, bool enabled,
	    void* user);
	void* user;
} embac_bt_conn_callbacks_t;
typedef struct {
	const embac_clocks_t* clocks;
	const char* name;
	uint8_t identity[6]; /* Persistent static random address: top two bits of
	                        byte 5 set. */
	embac_bt_conn_callbacks_t callbacks;
	uint16_t att_mtu; /* 23..247; default 23. Negotiated per connection. */
	const struct embac_bt_driver* driver; /* NULL selects platform default. */
} embac_bt_config_t;
typedef struct {
	const void* _self;
	const embac_clocks_t* _clocks;
	const struct embac_bt_driver* _driver;
	embac_bt_state_t state;
	embac_status_t error;
	uint8_t hci_status;
	embac_bt_conn_t connection;
	embac_bt_conn_callbacks_t _callbacks;
	embac_bt_gatt_service_t* _services[EMBAC_BT_MAX_SERVICES];
	size_t _service_count, _characteristic_count;
	char _name[21];
	uint8_t _identity[6];
	uint16_t _att_mtu;
	bool _dispatching;
	uint32_t malformed_events;
} embac_bt_t;
static inline embac_bt_config_t embac_bt_config(void) {
	return (embac_bt_config_t){.name = "embac", .att_mtu = 23u};
}
static inline void embac_bt_with_clocks(embac_bt_config_t* config,
                                        const embac_clocks_t* clocks) {
	if (config)
		config->clocks = clocks;
}
static inline void embac_bt_with_name(embac_bt_config_t* config,
                                      const char* name) {
	if (config)
		config->name = name;
}
static inline void embac_bt_with_identity(embac_bt_config_t* config,
                                          const uint8_t identity[6]) {
	if (config && identity)
		for (unsigned i = 0; i < 6u; ++i)
			config->identity[i] = identity[i];
}
static inline void embac_bt_with_callbacks(
    embac_bt_config_t* config, embac_bt_conn_callbacks_t callbacks) {
	if (config)
		config->callbacks = callbacks;
}
static inline void embac_bt_with_att_mtu(embac_bt_config_t* config,
                                         uint16_t att_mtu) {
	if (config)
		config->att_mtu = att_mtu;
}
static inline void embac_bt_with_driver(
    embac_bt_config_t* config, const struct embac_bt_driver* driver) {
	if (config)
		config->driver = driver;
}
embac_status_t embac_bt_build(const embac_bt_config_t* config,
                              embac_bt_t* driver);
const char* embac_bt_driver_name(const embac_bt_t* driver);
/* Register caller-owned declarations before enable; keep them at stable
 * addresses. */
embac_status_t embac_bt_gatt_service_register(
    embac_bt_t* driver, embac_bt_gatt_service_t* service);
/* Boots and configures the active Bluetooth lower-level driver once. Hardware
 * initialization failures retain clock/radio ownership until reset.
 * EMBAC_BT_NEEDS_FIRMWARE indicates missing wireless coprocessor firmware. */
embac_status_t embac_bt_enable(embac_bt_t* driver, uint32_t timeout_ms);
embac_status_t embac_bt_poll(embac_bt_t* driver);
embac_status_t embac_bt_exchange_mtu(embac_bt_t* driver);
size_t embac_bt_value_capacity(const embac_bt_t* driver);
/* Controller cryptographic random bytes. Foreground only, after enable; never
 * call from callbacks. No fallback on controller failure. */
embac_status_t embac_bt_random(embac_bt_t* driver, void* output, size_t length);
/* Connectable legacy advertising, intervals in 0.625 ms units, minimum 0x20. */
embac_status_t embac_bt_le_adv_start(embac_bt_t* driver, uint16_t minimum,
                                     uint16_t maximum);
embac_status_t embac_bt_le_adv_stop(embac_bt_t* driver);
embac_status_t embac_bt_conn_disconnect(embac_bt_t* driver, uint8_t reason);
/* Update only the readable database value; no implicit notification. */
embac_status_t embac_bt_gatt_update(
    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length);
/* Update and enqueue a notification for the subscribed connection. Busy means
 * the TX pool is full; retry later. Success is queued, not an over-air ACK. */
embac_status_t embac_bt_gatt_notify(
    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length);
#endif
