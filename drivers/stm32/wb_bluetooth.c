#include <stmini/bluetooth.h>
#include <string.h>

#include "ble_gap_aci.h"
#include "ble_gatt_aci.h"
#include "ble_hal_aci.h"
#include "ble_hci_le.h"
#include "internal.h"
#include "wb_transport.h"

static stmini_bt_t* active;
static bool valid(const stmini_bt_t* driver) {
	return driver && active == driver && driver->_self == driver;
}
static uint16_t le16(const uint8_t* data) {
	return (uint16_t)(data[0] | ((uint16_t)data[1] << 8u));
}
static bool uuid_valid(const stmini_bt_uuid_t* uuid) {
	return uuid->type == 1u || uuid->type == 2u;
}
static stmini_status_t result(stmini_bt_t* driver, tBleStatus status) {
	driver->hci_status = status;
	if (!status)
		return STMINI_OK;
	if (status == BLE_STATUS_BUSY ||
	    status == BLE_STATUS_INSUFFICIENT_RESOURCES)
		return STMINI_ERROR_RESOURCE_BUSY;
	return status == BLE_STATUS_TIMEOUT ? STMINI_ERROR_TIMEOUT
	                                    : STMINI_ERROR_IO;
}
/* Adapter for the unmodified ST command serializers. No ST HAL is linked. */
void* Osal_MemCpy(void* destination, const void* source, unsigned int size) {
	return memcpy(destination, source, size);
}
void* Osal_MemSet(void* destination, int value, unsigned int size) {
	return memset(destination, value, size);
}
int Osal_MemCmp(const void* left, const void* right, unsigned int size) {
	return memcmp(left, right, size);
}
int hci_send_req(struct hci_request* request, uint8_t asynchronous) {
	(void)asynchronous;
	if (!request || request->clen < 0 || request->clen > 255 ||
	    request->rlen < 0)
		return -1;
	size_t received = 0;
	stmini_status_t status = stmini_wb_ble_command(
	    (uint16_t)((request->ogf << 10u) | request->ocf), request->cparam,
	    (uint8_t)request->clen, request->rparam, (size_t)request->rlen,
	    &received, 1000u);
	if (status != STMINI_OK || !received)
		return -1;
	/* Error command-completes contain just Status, omitting success fields. */
	if (received != (size_t)request->rlen && !((uint8_t*)request->rparam)[0])
		return -1;
	return 0;
}
stmini_status_t stmini_bt_build(const stmini_bt_config_t* config,
                                stmini_bt_t* driver) {
	if (!config || !driver || !config->name ||
	    !stmini_clocks_valid(config->clocks) || config->att_mtu < 23u ||
	    config->att_mtu > 247u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (active || driver->_self)
		return STMINI_ERROR_RESOURCE_BUSY;
	size_t length = 0;
	while (length < 21u && config->name[length])
		++length;
	if (!length || length > 20u || (config->identity[5] & 0xc0u) != 0xc0u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	bool all_zero = true, all_one = true;
	for (unsigned i = 0; i < 6u; ++i) {
		uint8_t mask = i == 5u ? 0x3fu : 0xffu;
		if (config->identity[i] & mask)
			all_zero = false;
		if ((config->identity[i] & mask) != mask)
			all_one = false;
	}
	if (all_zero || all_one)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	stmini_status_t status = stmini_clock_acquire(config->clocks);
	if (status != STMINI_OK)
		return status;
	*driver = (stmini_bt_t){._self = driver,
	                        ._clocks = config->clocks,
	                        .state = STMINI_BT_CONFIGURED,
	                        .connection.handle = STMINI_BT_CONN_NONE,
	                        ._callbacks = config->callbacks,
	                        ._att_mtu = config->att_mtu};
	memcpy(driver->_name, config->name, length + 1u);
	memcpy(driver->_identity, config->identity, 6u);
	active = driver;
	return STMINI_OK;
}
stmini_status_t stmini_bt_gatt_service_register(
    stmini_bt_t* driver, stmini_bt_gatt_service_t* service) {
	if (!valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (driver->state != STMINI_BT_CONFIGURED || driver->_dispatching)
		return STMINI_ERROR_RESOURCE_BUSY;
	if (!service || !uuid_valid(&service->uuid) || !service->characteristics ||
	    !service->count || service->count > STMINI_BT_MAX_CHARACTERISTICS ||
	    driver->_service_count >= STMINI_BT_MAX_SERVICES ||
	    driver->_characteristic_count + service->count >
	        STMINI_BT_MAX_CHARACTERISTICS)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	for (size_t i = 0; i < driver->_service_count; ++i) {
		if (driver->_services[i] == service)
			return STMINI_ERROR_RESOURCE_BUSY;
		for (size_t a = 0; a < driver->_services[i]->count; ++a)
			for (size_t b = 0; b < service->count; ++b)
				if (&driver->_services[i]->characteristics[a] ==
				    &service->characteristics[b])
					return STMINI_ERROR_RESOURCE_BUSY;
	}
	for (size_t i = 0; i < service->count; ++i) {
		stmini_bt_gatt_characteristic_t* characteristic =
		    &service->characteristics[i];
		if (!uuid_valid(&characteristic->uuid) ||
		    !characteristic->maximum_length ||
		    characteristic->maximum_length > STMINI_BT_MAX_VALUE ||
		    characteristic->maximum_length > driver->_att_mtu - 3u ||
		    !characteristic->properties ||
		    (characteristic->properties &
		     ~(STMINI_BT_GATT_READ | STMINI_BT_GATT_WRITE |
		       STMINI_BT_GATT_NOTIFY)) ||
		    characteristic->initial_length > characteristic->maximum_length ||
		    (characteristic->initial_length &&
		     !characteristic->initial_value) ||
		    ((characteristic->properties & STMINI_BT_GATT_WRITE) &&
		     !characteristic->write))
			return STMINI_ERROR_INVALID_CONFIGURATION;
	}
	driver->_services[driver->_service_count++] = service;
	driver->_characteristic_count += service->count;
	return STMINI_OK;
}
/* SHCI_C2_BLE_INIT wire layout, pinned to CubeWB 1.22.0. Explicit 32-bit
 * reserved fields avoid native pointers leaking into the serialized CPU2
 * command. */
typedef struct __attribute__((packed)) {
	uint32_t reserved_address, reserved_size;
	uint16_t attributes, services, values;
	uint8_t links, extended_length, prepared_writes, blocks;
	uint16_t mtu, peripheral_sca;
	uint8_t central_sca, ls_source;
	uint32_t maximum_event;
	uint16_t hs_startup;
	uint8_t viterbi, options, hardware, coc;
	int8_t min_power, max_power;
	uint8_t rx_model, advertising_sets;
	uint16_t advertising_length;
	int16_t tx_compensation, rx_compensation;
	uint8_t core_version, options_extension;
} ble_init_t;
_Static_assert(sizeof(ble_init_t) == 46u, "CPU2 init ABI");
static stmini_status_t initialize_stack(stmini_bt_t* driver) {
	ble_init_t init = {.attributes = 80u,
	                   .services = 8u,
	                   .values = 1024u,
	                   .links = 1u,
	                   .prepared_writes = 1u,
	                   .blocks = driver->_att_mtu > 23u ? 32u : 8u,
	                   .extended_length = driver->_att_mtu > 23u ? 1u : 0u,
	                   .mtu = driver->_att_mtu,
	                   .peripheral_sca = 500u,
	                   .maximum_event = UINT32_MAX,
	                   .hs_startup = 0x148u,
	                   .options = 4u,
	                   .min_power = -40,
	                   .max_power = 6,
	                   .advertising_sets = 1u,
	                   .advertising_length = 31u,
	                   .core_version = 13u};
	uint8_t response[8];
	size_t received = 0;
	stmini_status_t status = stmini_wb_system_command(
	    0xfc66u, &init, sizeof(init), response, sizeof(response), &received,
	    1000u);
	if (status != STMINI_OK)
		return status;
	if (received != 1u)
		return STMINI_ERROR_PROTOCOL;
	status = result(driver, response[0]);
	if (status != STMINI_OK)
		return status;
	status = result(driver, hci_reset());
	if (status != STMINI_OK)
		return status;
	status = result(
	    driver, aci_hal_write_config_data(CONFIG_DATA_RANDOM_ADDRESS_OFFSET, 6u,
	                                      driver->_identity));
	if (status != STMINI_OK)
		return status;
	status = result(driver, aci_hal_set_tx_power_level(1u, 0x18u));
	if (status != STMINI_OK)
		return status;
	status = result(driver, aci_gatt_init());
	if (status != STMINI_OK)
		return status;
	uint16_t service, name, appearance;
	status = result(driver, aci_gap_init(1u, 0u, (uint8_t)strlen(driver->_name),
	                                     &service, &name, &appearance));
	if (status != STMINI_OK)
		return status;
	status = result(driver,
	                aci_gatt_update_char_value(service, name, 0u,
	                                           (uint8_t)strlen(driver->_name),
	                                           (const uint8_t*)driver->_name));
	if (status != STMINI_OK)
		return status;
	for (size_t s = 0; s < driver->_service_count; ++s) {
		stmini_bt_gatt_service_t* entry = driver->_services[s];
		Service_UUID_t uuid;
		memcpy(&uuid, entry->uuid.value, entry->uuid.type == 1u ? 2u : 16u);
		unsigned attributes = 1u;
		for (size_t i = 0; i < entry->count; ++i)
			attributes += (entry->characteristics[i].properties &
			               STMINI_BT_GATT_NOTIFY)
			                  ? 3u
			                  : 2u;
		status = result(
		    driver, aci_gatt_add_service(entry->uuid.type, &uuid, 1u,
		                                 (uint8_t)attributes, &entry->_handle));
		if (status != STMINI_OK)
			return status;
		for (size_t i = 0; i < entry->count; ++i) {
			stmini_bt_gatt_characteristic_t* characteristic =
			    &entry->characteristics[i];
			Char_UUID_t char_uuid;
			memcpy(&char_uuid, characteristic->uuid.value,
			       characteristic->uuid.type == 1u ? 2u : 16u);
			uint8_t event_mask =
			    (characteristic->properties & STMINI_BT_GATT_WRITE) ? 2u : 0u;
			if (characteristic->properties & STMINI_BT_GATT_NOTIFY)
				event_mask |= 1u;
			status = result(
			    driver, aci_gatt_add_char(
			                entry->_handle, characteristic->uuid.type,
			                &char_uuid, characteristic->maximum_length,
			                characteristic->properties, 0u, event_mask, 16u, 1u,
			                &characteristic->_declaration_handle));
			if (status != STMINI_OK)
				return status;
			characteristic->_service_handle = entry->_handle;
			if (characteristic->initial_length) {
				status = result(driver, aci_gatt_update_char_value(
				                            entry->_handle,
				                            characteristic->_declaration_handle,
				                            0u, characteristic->initial_length,
				                            characteristic->initial_value));
				if (status != STMINI_OK)
					return status;
			}
		}
	}
	return STMINI_OK;
}
stmini_status_t stmini_bt_enable(stmini_bt_t* driver, uint32_t timeout_ms) {
	if (!valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (driver->state != STMINI_BT_CONFIGURED || driver->_dispatching)
		return STMINI_ERROR_RESOURCE_BUSY;
	stmini_status_t status = stmini_timeout_valid(timeout_ms);
	if (status != STMINI_OK)
		return status;
	status = stmini_wb_transport_init(driver->_clocks);
	if (status != STMINI_OK)
		return status;
	driver->state = STMINI_BT_BOOTING;
	uint32_t start = stmini_time_now_ms();
	while (!stmini_wb_info.ready) {
		stmini_wb_transport_poll();
		if (stmini_expired(start, timeout_ms)) {
			status = STMINI_ERROR_TIMEOUT;
			goto fail;
		}
	}
	if (stmini_wb_info.ready == 2u) {
		driver->state = STMINI_BT_NEEDS_FIRMWARE;
		driver->error = STMINI_ERROR_NOT_INITIALIZED;
		return driver->error;
	}
	status = initialize_stack(driver);
	if (status != STMINI_OK)
		goto fail;
	driver->state = STMINI_BT_READY;
	return STMINI_OK;
fail:
	driver->state = STMINI_BT_FAULT;
	driver->error = status;
	return status;
}
stmini_status_t stmini_bt_random(stmini_bt_t* driver, void* output,
                                 size_t length) {
	if (!valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (driver->_dispatching)
		return STMINI_ERROR_RESOURCE_BUSY;
	if (driver->state < STMINI_BT_READY || driver->state > STMINI_BT_CONNECTED)
		return STMINI_ERROR_NOT_INITIALIZED;
	if (length && !output)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	uint8_t* destination = output;
	while (length) {
		uint8_t random[8];
		stmini_status_t status = result(driver, hci_le_rand(random));
		if (status != STMINI_OK)
			return status;
		size_t count = length < sizeof(random) ? length : sizeof(random);
		memcpy(destination, random, count);
		destination += count;
		length -= count;
	}
	return STMINI_OK;
}
static bool characteristic_owned(
    const stmini_bt_t* driver,
    const stmini_bt_gatt_characteristic_t* characteristic) {
	for (size_t s = 0; s < driver->_service_count; ++s)
		for (size_t i = 0; i < driver->_services[s]->count; ++i)
			if (&driver->_services[s]->characteristics[i] == characteristic)
				return true;
	return false;
}
stmini_status_t stmini_bt_le_adv_start(stmini_bt_t* driver, uint16_t minimum,
                                       uint16_t maximum) {
	if (!valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (driver->state != STMINI_BT_READY || driver->_dispatching)
		return STMINI_ERROR_RESOURCE_BUSY;
	if (minimum < 0x20u || maximum < minimum || maximum > 0x4000u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	uint8_t name[21];
	size_t length = strlen(driver->_name);
	name[0] = 9u;
	memcpy(name + 1u, driver->_name, length);
	/* ST emits the flags and the local name; no application payload
	 * assumptions. */
	stmini_status_t status = result(
	    driver, aci_gap_set_discoverable(0u, minimum, maximum, 1u, 0u,
	                                     (uint8_t)(length + 1u), name, 0u, NULL,
	                                     0u, 0u));
	if (status == STMINI_OK)
		driver->state = STMINI_BT_ADVERTISING;
	return status;
}
stmini_status_t stmini_bt_le_adv_stop(stmini_bt_t* driver) {
	if (!valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (driver->state != STMINI_BT_ADVERTISING || driver->_dispatching)
		return STMINI_ERROR_RESOURCE_BUSY;
	stmini_status_t status = result(driver, aci_gap_set_non_discoverable());
	if (status == STMINI_OK)
		driver->state = STMINI_BT_READY;
	return status;
}
stmini_status_t stmini_bt_conn_disconnect(stmini_bt_t* driver, uint8_t reason) {
	if (!valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (driver->state != STMINI_BT_CONNECTED || driver->_dispatching)
		return STMINI_ERROR_RESOURCE_BUSY;
	/* The full CPU2 stack owns GAP: terminate through ACI, not the controller
	 * HCI command (which this stack rejects with Unknown HCI Command). */
	return result(driver, aci_gap_terminate(driver->connection.handle, reason));
}
stmini_status_t stmini_bt_exchange_mtu(stmini_bt_t* driver) {
	if (!valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (driver->state != STMINI_BT_CONNECTED || driver->_dispatching)
		return STMINI_ERROR_RESOURCE_BUSY;
	return result(driver, aci_gatt_exchange_config(driver->connection.handle));
}
size_t stmini_bt_value_capacity(const stmini_bt_t* driver) {
	if (!valid(driver) || driver->state != STMINI_BT_CONNECTED ||
	    driver->connection.mtu < 23u)
		return 0u;
	size_t length = driver->connection.mtu - 3u;
	return length < STMINI_BT_MAX_VALUE ? length : STMINI_BT_MAX_VALUE;
}
stmini_status_t stmini_bt_gatt_update(
    stmini_bt_t* driver, stmini_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length) {
	if (!valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (driver->_dispatching || driver->state < STMINI_BT_READY ||
	    driver->state > STMINI_BT_CONNECTED)
		return STMINI_ERROR_RESOURCE_BUSY;
	if (!characteristic || !characteristic_owned(driver, characteristic) ||
	    length > characteristic->maximum_length || (length && !data))
		return STMINI_ERROR_INVALID_CONFIGURATION;
	return result(driver, aci_gatt_update_char_value_ext(
	                          0u, characteristic->_service_handle,
	                          characteristic->_declaration_handle, 0u,
	                          (uint16_t)length, 0u, (uint8_t)length, data));
}
stmini_status_t stmini_bt_gatt_notify(
    stmini_bt_t* driver, stmini_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length) {
	if (!valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (driver->state != STMINI_BT_CONNECTED)
		return STMINI_ERROR_NOT_INITIALIZED;
	if (!characteristic || !characteristic_owned(driver, characteristic) ||
	    !(characteristic->properties & STMINI_BT_GATT_NOTIFY))
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!characteristic->_subscribed)
		return STMINI_ERROR_NOT_INITIALIZED;
	if (driver->_dispatching)
		return STMINI_ERROR_RESOURCE_BUSY;
	if (length > characteristic->maximum_length ||
	    length > stmini_bt_value_capacity(driver) || (length && !data))
		return STMINI_ERROR_INVALID_CONFIGURATION;
	return result(
	    driver, aci_gatt_update_char_value_ext(
	                driver->connection.handle, characteristic->_service_handle,
	                characteristic->_declaration_handle, 1u, (uint16_t)length,
	                0u, (uint8_t)length, data));
}
static void clear_subscriptions(stmini_bt_t* driver) {
	for (size_t s = 0; s < driver->_service_count; ++s)
		for (size_t i = 0; i < driver->_services[s]->count; ++i)
			driver->_services[s]->characteristics[i]._subscribed = false;
}
static stmini_status_t event(stmini_bt_t* driver, const uint8_t* data,
                             size_t length) {
	if (length < 3u || length != (size_t)data[2] + 3u || data[0] != 4u)
		return STMINI_ERROR_PROTOCOL;
	const uint8_t* payload = data + 3u;
	size_t size = length - 3u;
	if (data[1] == 0x3eu && size && payload[0] == 1u) {
		if (size != 19u)
			return STMINI_ERROR_PROTOCOL;
		if (payload[1]) {
			driver->state = STMINI_BT_READY;
			return STMINI_OK;
		}
		driver->connection = (stmini_bt_conn_t){.handle = le16(payload + 2u),
		                                        .peer_type = payload[5],
		                                        .interval = le16(payload + 12u),
		                                        .latency = le16(payload + 14u),
		                                        .timeout = le16(payload + 16u),
		                                        .mtu = 23u};
		memcpy(driver->connection.peer, payload + 6u, 6u);
		clear_subscriptions(driver);
		driver->state = STMINI_BT_CONNECTED;
		if (driver->_callbacks.connected)
			driver->_callbacks.connected(&driver->connection,
			                             driver->_callbacks.user);
	} else if (data[1] == 5u) {
		if (size != 4u)
			return STMINI_ERROR_PROTOCOL;
		if (!payload[0] && le16(payload + 1u) == driver->connection.handle) {
			driver->state = STMINI_BT_READY;
			clear_subscriptions(driver);
			if (driver->_callbacks.disconnected)
				driver->_callbacks.disconnected(&driver->connection, payload[3],
				                                driver->_callbacks.user);
			driver->connection.handle = STMINI_BT_CONN_NONE;
		}
	} else if (data[1] == 0xffu) {
		if (size < 2u)
			return STMINI_ERROR_PROTOCOL;
		uint16_t code = le16(payload);
		payload += 2u;
		size -= 2u;
		if (code == 0x0c03u) {
			if (size != 4u || le16(payload) != driver->connection.handle ||
			    le16(payload + 2u) < 23u)
				return STMINI_ERROR_PROTOCOL;
			uint16_t mtu = le16(payload + 2u);
			driver->connection.mtu = mtu < driver->_att_mtu ? mtu
			                                                : driver->_att_mtu;
			return STMINI_OK;
		}
		if (code != 0x0c01u && code != 0x0c13u)
			return STMINI_OK;
		if (size < (code == 0x0c01u ? 8u : 5u))
			return STMINI_ERROR_PROTOCOL;
		uint16_t connection = le16(payload), handle = le16(payload + 2u);
		if (connection != driver->connection.handle)
			return STMINI_ERROR_PROTOCOL;
		if (code == 0x0c13u) {
			size_t written = payload[4];
			if (written + 5u != size)
				return STMINI_ERROR_PROTOCOL;
			/* When the peer initiates MTU exchange, ST does not publish the
			 * client-side response event here. An ATT value accepted by CPU2
			 * proves this conservative lower bound on the negotiated MTU. */
			if (written <= driver->_att_mtu - 3u &&
			    written + 3u > driver->connection.mtu)
				driver->connection.mtu = (uint16_t)(written + 3u);
			uint8_t error = 3u;
			for (size_t s = 0; s < driver->_service_count; ++s) {
				for (size_t i = 0; i < driver->_services[s]->count; ++i) {
					stmini_bt_gatt_characteristic_t* characteristic =
					    &driver->_services[s]->characteristics[i];
					if (handle != characteristic->_declaration_handle + 1u)
						continue;
					if (written > characteristic->maximum_length)
						error = 0x0du;
					else if (characteristic->write)
						error = characteristic->write(
						    &driver->connection, characteristic, payload + 5u,
						    written, characteristic->user);
				}
			}
			return result(driver, aci_gatt_write_resp(
			                          connection, handle, error ? 1u : 0u,
			                          error, (uint8_t)written, payload + 5u));
		}
		size_t written = le16(payload + 6u);
		if (written + 8u != size || le16(payload + 4u))
			return STMINI_ERROR_PROTOCOL;
		for (size_t s = 0; s < driver->_service_count; ++s) {
			for (size_t i = 0; i < driver->_services[s]->count; ++i) {
				stmini_bt_gatt_characteristic_t* characteristic =
				    &driver->_services[s]->characteristics[i];
				if (!(characteristic->properties & STMINI_BT_GATT_NOTIFY) ||
				    handle != characteristic->_declaration_handle + 2u)
					continue;
				if (written != 2u)
					return STMINI_ERROR_PROTOCOL;
				characteristic->_subscribed = (le16(payload + 8u) & 1u) != 0u;
				if (driver->_callbacks.subscription_changed)
					driver->_callbacks.subscription_changed(
					    &driver->connection, characteristic,
					    characteristic->_subscribed, driver->_callbacks.user);
			}
		}
	}
	return STMINI_OK;
}
stmini_status_t stmini_bt_poll(stmini_bt_t* driver) {
	if (!valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (driver->_dispatching)
		return STMINI_ERROR_RESOURCE_BUSY;
	if (driver->state == STMINI_BT_FAULT)
		return driver->error;
	if (driver->state == STMINI_BT_CONFIGURED ||
	    driver->state == STMINI_BT_BOOTING)
		return STMINI_ERROR_NOT_INITIALIZED;
	stmini_wb_transport_poll();
	if (stmini_wb_info.error != STMINI_OK) {
		driver->error = stmini_wb_info.error;
		driver->state = STMINI_BT_FAULT;
		return driver->error;
	}
	stmini_wb_event_t next;
	driver->_dispatching = true;
	while (stmini_wb_transport_event(&next)) {
		stmini_status_t status = event(driver, next.data, next.size);
		if (status != STMINI_OK) {
			++driver->malformed_events;
			driver->error = status;
			driver->state = STMINI_BT_FAULT;
			driver->_dispatching = false;
			return status;
		}
	}
	driver->_dispatching = false;
	return STMINI_OK;
}
