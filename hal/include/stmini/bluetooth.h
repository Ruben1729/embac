/* Small foreground Bluetooth peripheral API, inspired by Zephyr's GAP/GATT
 * model. This is not source/ABI compatibility with Zephyr or its host stack. */
#ifndef STMINI_BLUETOOTH_H
#define STMINI_BLUETOOTH_H
#include <stmini/hal/clocks.h>
/* Fits the 255-byte ST HCI command payload. */
#define STMINI_BT_MAX_VALUE 240u
#define STMINI_BT_MAX_SERVICES 4u
#define STMINI_BT_MAX_CHARACTERISTICS 16u
#define STMINI_BT_CONN_NONE UINT16_MAX
typedef enum {
	STMINI_BT_CONFIGURED,
	STMINI_BT_BOOTING,
	STMINI_BT_NEEDS_FIRMWARE,
	STMINI_BT_READY,
	STMINI_BT_ADVERTISING,
	STMINI_BT_CONNECTED,
	STMINI_BT_FAULT
} stmini_bt_state_t;
typedef struct {
	uint8_t type, value[16];
} stmini_bt_uuid_t;
#define STMINI_BT_UUID16(value_)                                             \
	{                                                                        \
		.type = 1u, .value = {(uint8_t)(value_), (uint8_t)((value_) >> 8u) } \
	}
/* UUID128 bytes use the Bluetooth little-endian wire order. */
#define STMINI_BT_UUID128(...)               \
	{                                        \
		.type = 2u, .value = { __VA_ARGS__ } \
	}
enum {
	STMINI_BT_GATT_READ = 0x02u,
	STMINI_BT_GATT_WRITE = 0x08u,
	STMINI_BT_GATT_NOTIFY = 0x10u
};
typedef struct {
	uint16_t handle;
	uint8_t peer_type, peer[6];
	uint16_t interval, latency, timeout, mtu;
} stmini_bt_conn_t;
struct stmini_bt_gatt_characteristic;
/* Return zero to accept or an ATT error (e.g. 0x0d invalid length) to reject.
 * Data is valid for this call only. Callbacks must not reenter Bluetooth APIs.
 */
typedef uint8_t (*stmini_bt_write_fn)(
    const stmini_bt_conn_t* connection,
    struct stmini_bt_gatt_characteristic* characteristic, const uint8_t* data,
    size_t length, void* user);
typedef struct stmini_bt_gatt_characteristic {
	stmini_bt_uuid_t uuid;
	uint8_t properties, maximum_length;
	const uint8_t* initial_value;
	uint8_t initial_length;
	stmini_bt_write_fn write;
	void* user;
	uint16_t _service_handle, _declaration_handle;
	bool _subscribed;
} stmini_bt_gatt_characteristic_t;
typedef struct {
	stmini_bt_uuid_t uuid;
	stmini_bt_gatt_characteristic_t* characteristics;
	size_t count;
	uint16_t _handle;
} stmini_bt_gatt_service_t;
typedef struct {
	void (*connected)(const stmini_bt_conn_t* connection, void* user);
	void (*disconnected)(const stmini_bt_conn_t* connection, uint8_t reason,
	                     void* user);
	void (*subscription_changed)(
	    const stmini_bt_conn_t* connection,
	    stmini_bt_gatt_characteristic_t* characteristic, bool enabled,
	    void* user);
	void* user;
} stmini_bt_conn_callbacks_t;
typedef struct {
	const stmini_clocks_t* clocks;
	const char* name;
	uint8_t identity[6]; /* Persistent static random address: top two bits of
	                        byte 5 set. */
	stmini_bt_conn_callbacks_t callbacks;
	uint16_t att_mtu; /* 23..247; default 23. Negotiated per connection. */
} stmini_bt_config_t;
typedef struct {
	const void* _self;
	const stmini_clocks_t* _clocks;
	stmini_bt_state_t state;
	stmini_status_t error;
	uint8_t hci_status;
	stmini_bt_conn_t connection;
	stmini_bt_conn_callbacks_t _callbacks;
	stmini_bt_gatt_service_t* _services[STMINI_BT_MAX_SERVICES];
	size_t _service_count, _characteristic_count;
	char _name[21];
	uint8_t _identity[6];
	uint16_t _att_mtu;
	bool _dispatching;
	uint32_t malformed_events;
} stmini_bt_t;
static inline stmini_bt_config_t stmini_bt_config(void) {
	return (stmini_bt_config_t){.name = "stmini", .att_mtu = 23u};
}
static inline void stmini_bt_with_clocks(stmini_bt_config_t* config,
                                         const stmini_clocks_t* clocks) {
	if (config)
		config->clocks = clocks;
}
static inline void stmini_bt_with_name(stmini_bt_config_t* config,
                                       const char* name) {
	if (config)
		config->name = name;
}
static inline void stmini_bt_with_identity(stmini_bt_config_t* config,
                                           const uint8_t identity[6]) {
	if (config && identity)
		for (unsigned i = 0; i < 6u; ++i)
			config->identity[i] = identity[i];
}
static inline void stmini_bt_with_callbacks(
    stmini_bt_config_t* config, stmini_bt_conn_callbacks_t callbacks) {
	if (config)
		config->callbacks = callbacks;
}
stmini_status_t stmini_bt_build(const stmini_bt_config_t* config,
                                stmini_bt_t* driver);
/* Register caller-owned declarations before enable; keep them at stable
 * addresses. */
stmini_status_t stmini_bt_gatt_service_register(
    stmini_bt_t* driver, stmini_bt_gatt_service_t* service);
/* Enables CPU2 once. Hardware initialization failures retain ownership until
 * reset. STMINI_BT_NEEDS_FIRMWARE means FUS is running without a usable
 * wireless image. */
stmini_status_t stmini_bt_enable(stmini_bt_t* driver, uint32_t timeout_ms);
stmini_status_t stmini_bt_poll(stmini_bt_t* driver);
stmini_status_t stmini_bt_exchange_mtu(stmini_bt_t* driver);
size_t stmini_bt_value_capacity(const stmini_bt_t* driver);
/* Controller cryptographic random bytes (HCI LE Rand). Foreground only, after
 * enable; never call from callbacks. No fallback on controller failure. */
stmini_status_t stmini_bt_random(stmini_bt_t* driver, void* output,
                                 size_t length);
/* Connectable legacy advertising, intervals in 0.625 ms units, minimum 0x20. */
stmini_status_t stmini_bt_le_adv_start(stmini_bt_t* driver, uint16_t minimum,
                                       uint16_t maximum);
stmini_status_t stmini_bt_le_adv_stop(stmini_bt_t* driver);
stmini_status_t stmini_bt_conn_disconnect(stmini_bt_t* driver, uint8_t reason);
/* Update only the readable database value; no implicit notification. */
stmini_status_t stmini_bt_gatt_update(
    stmini_bt_t* driver, stmini_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length);
/* Update and enqueue a notification for the subscribed connection. Busy means
 * the TX pool is full; retry later. Success is queued, not an over-air ACK. */
stmini_status_t stmini_bt_gatt_notify(
    stmini_bt_t* driver, stmini_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length);
#endif
