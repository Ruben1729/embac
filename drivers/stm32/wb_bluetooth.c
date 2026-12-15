#include <embac/hal/bluetooth_driver.h>
#include <string.h>

#include "ble_gap_aci.h"
#include "ble_gatt_aci.h"
#include "ble_hal_aci.h"
#include "ble_hci_le.h"
#include "internal.h"
#include "wb_transport.h"

static uint16_t le16(const uint8_t* data) {
	return (uint16_t)(data[0] | ((uint16_t)data[1] << 8u));
}

static embac_status_t result(embac_bt_t* driver, tBleStatus status) {
	driver->hci_status = status;
	if (!status)
		return EMBAC_OK;
	if (status == BLE_STATUS_BUSY ||
	    status == BLE_STATUS_INSUFFICIENT_RESOURCES)
		return EMBAC_ERROR_RESOURCE_BUSY;
	return status == BLE_STATUS_TIMEOUT ? EMBAC_ERROR_TIMEOUT : EMBAC_ERROR_IO;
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
	embac_status_t status = embac_wb_ble_command(
	    (uint16_t)((request->ogf << 10u) | request->ocf), request->cparam,
	    (uint8_t)request->clen, request->rparam, (size_t)request->rlen,
	    &received, 1000u);
	if (status != EMBAC_OK || !received)
		return -1;
	/* Error command-completes contain just Status, omitting success fields. */
	if (received != (size_t)request->rlen && !((uint8_t*)request->rparam)[0])
		return -1;
	return 0;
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

static embac_status_t wb_acquire_clocks(const embac_clocks_t* clocks) {
	if (!embac_clocks_valid(clocks))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	return embac_clock_acquire(clocks);
}

static embac_status_t initialize_stack(embac_bt_t* driver) {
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
	embac_status_t status = embac_wb_system_command(
	    0xfc66u, &init, sizeof(init), response, sizeof(response), &received,
	    1000u);
	if (status != EMBAC_OK)
		return status;
	if (received != 1u)
		return EMBAC_ERROR_PROTOCOL;
	status = result(driver, response[0]);
	if (status != EMBAC_OK)
		return status;
	status = result(driver, hci_reset());
	if (status != EMBAC_OK)
		return status;
	status = result(
	    driver, aci_hal_write_config_data(CONFIG_DATA_RANDOM_ADDRESS_OFFSET, 6u,
	                                      driver->_identity));
	if (status != EMBAC_OK)
		return status;
	status = result(driver, aci_hal_set_tx_power_level(1u, 0x18u));
	if (status != EMBAC_OK)
		return status;
	status = result(driver, aci_gatt_init());
	if (status != EMBAC_OK)
		return status;
	uint16_t service, name, appearance;
	status = result(driver, aci_gap_init(1u, 0u, (uint8_t)strlen(driver->_name),
	                                     &service, &name, &appearance));
	if (status != EMBAC_OK)
		return status;
	status = result(driver,
	                aci_gatt_update_char_value(service, name, 0u,
	                                           (uint8_t)strlen(driver->_name),
	                                           (const uint8_t*)driver->_name));
	if (status != EMBAC_OK)
		return status;
	for (size_t s = 0; s < driver->_service_count; ++s) {
		embac_bt_gatt_service_t* entry = driver->_services[s];
		Service_UUID_t uuid;
		memcpy(&uuid, entry->uuid.value, entry->uuid.type == 1u ? 2u : 16u);
		unsigned attributes = 1u;
		for (size_t i = 0; i < entry->count; ++i)
			attributes += (entry->characteristics[i].properties &
			               EMBAC_BT_GATT_NOTIFY)
			                  ? 3u
			                  : 2u;
		status = result(
		    driver, aci_gatt_add_service(entry->uuid.type, &uuid, 1u,
		                                 (uint8_t)attributes, &entry->_handle));
		if (status != EMBAC_OK)
			return status;
		for (size_t i = 0; i < entry->count; ++i) {
			embac_bt_gatt_characteristic_t* characteristic =
			    &entry->characteristics[i];
			Char_UUID_t char_uuid;
			memcpy(&char_uuid, characteristic->uuid.value,
			       characteristic->uuid.type == 1u ? 2u : 16u);
			uint8_t event_mask =
			    (characteristic->properties & EMBAC_BT_GATT_WRITE) ? 2u : 0u;
			if (characteristic->properties & EMBAC_BT_GATT_NOTIFY)
				event_mask |= 1u;
			status = result(
			    driver, aci_gatt_add_char(
			                entry->_handle, characteristic->uuid.type,
			                &char_uuid, characteristic->maximum_length,
			                characteristic->properties, 0u, event_mask, 16u, 1u,
			                &characteristic->_declaration_handle));
			if (status != EMBAC_OK)
				return status;
			characteristic->_service_handle = entry->_handle;
			if (characteristic->initial_length) {
				status = result(driver, aci_gatt_update_char_value(
				                            entry->_handle,
				                            characteristic->_declaration_handle,
				                            0u, characteristic->initial_length,
				                            characteristic->initial_value));
				if (status != EMBAC_OK)
					return status;
			}
		}
	}
	return EMBAC_OK;
}

static embac_status_t wb_enable(embac_bt_t* driver, uint32_t timeout_ms) {
	embac_status_t status = embac_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;
	status = embac_wb_transport_init(driver->_clocks);
	if (status != EMBAC_OK)
		return status;
	driver->state = EMBAC_BT_BOOTING;
	uint32_t start = embac_time_now_ms();
	while (!embac_wb_info.ready) {
		embac_wb_transport_poll();
		if (embac_expired(start, timeout_ms)) {
			status = EMBAC_ERROR_TIMEOUT;
			goto fail;
		}
	}
	if (embac_wb_info.ready == 2u) {
		driver->state = EMBAC_BT_NEEDS_FIRMWARE;
		driver->error = EMBAC_ERROR_NOT_INITIALIZED;
		return driver->error;
	}
	status = initialize_stack(driver);
	if (status != EMBAC_OK)
		goto fail;
	driver->state = EMBAC_BT_READY;
	return EMBAC_OK;
fail:
	driver->state = EMBAC_BT_FAULT;
	driver->error = status;
	return status;
}

static embac_status_t wb_random(embac_bt_t* driver, void* output,
                                size_t length) {
	uint8_t* destination = output;
	while (length) {
		uint8_t random[8];
		embac_status_t status = result(driver, hci_le_rand(random));
		if (status != EMBAC_OK)
			return status;
		size_t count = length < sizeof(random) ? length : sizeof(random);
		memcpy(destination, random, count);
		destination += count;
		length -= count;
	}
	return EMBAC_OK;
}

static embac_status_t wb_adv_start(embac_bt_t* driver, uint16_t minimum,
                                   uint16_t maximum) {
	uint8_t name[21];
	size_t length = strlen(driver->_name);
	name[0] = 9u;
	memcpy(name + 1u, driver->_name, length);
	return result(driver, aci_gap_set_discoverable(0u, minimum, maximum, 1u, 0u,
	                                               (uint8_t)(length + 1u), name,
	                                               0u, NULL, 0u, 0u));
}

static embac_status_t wb_adv_stop(embac_bt_t* driver) {
	return result(driver, aci_gap_set_non_discoverable());
}

static embac_status_t wb_disconnect(embac_bt_t* driver, uint8_t reason) {
	/* The full CPU2 stack owns GAP: terminate through ACI, not the controller
	 * HCI command (which this stack rejects with Unknown HCI Command). */
	return result(driver, aci_gap_terminate(driver->connection.handle, reason));
}

static embac_status_t wb_exchange_mtu(embac_bt_t* driver) {
	return result(driver, aci_gatt_exchange_config(driver->connection.handle));
}

static embac_status_t wb_gatt_update(
    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length) {
	return result(driver, aci_gatt_update_char_value_ext(
	                          0u, characteristic->_service_handle,
	                          characteristic->_declaration_handle, 0u,
	                          (uint16_t)length, 0u, (uint8_t)length, data));
}

static embac_status_t wb_gatt_notify(
    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length) {
	return result(
	    driver, aci_gatt_update_char_value_ext(
	                driver->connection.handle, characteristic->_service_handle,
	                characteristic->_declaration_handle, 1u, (uint16_t)length,
	                0u, (uint8_t)length, data));
}

static embac_status_t wb_event(embac_bt_t* driver, const uint8_t* data,
                               size_t length) {
	if (length < 3u || length != (size_t)data[2] + 3u || data[0] != 4u)
		return EMBAC_ERROR_PROTOCOL;
	const uint8_t* payload = data + 3u;
	size_t size = length - 3u;
	if (data[1] == 0x3eu && size && payload[0] == 1u) {
		if (size != 19u)
			return EMBAC_ERROR_PROTOCOL;
		if (payload[1]) {
			driver->state = EMBAC_BT_READY;
			return EMBAC_OK;
		}
		embac_bt_conn_t conn = {.handle = le16(payload + 2u),
		                        .peer_type = payload[5],
		                        .interval = le16(payload + 12u),
		                        .latency = le16(payload + 14u),
		                        .timeout = le16(payload + 16u),
		                        .mtu = 23u};
		memcpy(conn.peer, payload + 6u, 6u);
		embac_bt_driver_on_connected(driver, &conn);
	} else if (data[1] == 5u) {
		if (size != 4u)
			return EMBAC_ERROR_PROTOCOL;
		if (!payload[0] && le16(payload + 1u) == driver->connection.handle)
			embac_bt_driver_on_disconnected(driver, payload[3]);
	} else if (data[1] == 0xffu) {
		if (size < 2u)
			return EMBAC_ERROR_PROTOCOL;
		uint16_t code = le16(payload);
		payload += 2u;
		size -= 2u;
		if (code == 0x0c03u) {
			if (size != 4u || le16(payload) != driver->connection.handle ||
			    le16(payload + 2u) < 23u)
				return EMBAC_ERROR_PROTOCOL;
			embac_bt_driver_on_mtu_updated(driver, le16(payload + 2u));
			return EMBAC_OK;
		}
		if (code != 0x0c01u && code != 0x0c13u)
			return EMBAC_OK;
		if (size < (code == 0x0c01u ? 8u : 5u))
			return EMBAC_ERROR_PROTOCOL;
		uint16_t connection = le16(payload), handle = le16(payload + 2u);
		if (connection != driver->connection.handle)
			return EMBAC_ERROR_PROTOCOL;
		if (code == 0x0c13u) {
			size_t written = payload[4];
			if (written + 5u != size)
				return EMBAC_ERROR_PROTOCOL;
			embac_bt_gatt_characteristic_t* found = NULL;
			for (size_t s = 0; s < driver->_service_count; ++s) {
				for (size_t i = 0; i < driver->_services[s]->count; ++i) {
					embac_bt_gatt_characteristic_t* ch =
					    &driver->_services[s]->characteristics[i];
					if (handle == ch->_declaration_handle + 1u)
						found = ch;
				}
			}
			uint8_t error = embac_bt_driver_on_write(driver, found,
			                                         payload + 5u, written);
			return result(driver, aci_gatt_write_resp(
			                          connection, handle, error ? 1u : 0u,
			                          error, (uint8_t)written, payload + 5u));
		}
		size_t written = le16(payload + 6u);
		if (written + 8u != size || le16(payload + 4u))
			return EMBAC_ERROR_PROTOCOL;
		for (size_t s = 0; s < driver->_service_count; ++s) {
			for (size_t i = 0; i < driver->_services[s]->count; ++i) {
				embac_bt_gatt_characteristic_t* ch =
				    &driver->_services[s]->characteristics[i];
				if (!(ch->properties & EMBAC_BT_GATT_NOTIFY) ||
				    handle != ch->_declaration_handle + 2u)
					continue;
				if (written != 2u)
					return EMBAC_ERROR_PROTOCOL;
				embac_bt_driver_on_subscription(driver, ch,
				                                (le16(payload + 8u) & 1u) != 0u);
			}
		}
	}
	return EMBAC_OK;
}

static embac_status_t wb_poll(embac_bt_t* driver) {
	embac_wb_transport_poll();
	if (embac_wb_info.error != EMBAC_OK) {
		driver->error = embac_wb_info.error;
		driver->state = EMBAC_BT_FAULT;
		return driver->error;
	}
	embac_wb_event_t next;
	while (embac_wb_transport_event(&next)) {
		embac_status_t status = wb_event(driver, next.data, next.size);
		if (status != EMBAC_OK) {
			++driver->malformed_events;
			driver->error = status;
			driver->state = EMBAC_BT_FAULT;
			return status;
		}
	}
	return EMBAC_OK;
}

static const embac_bt_driver_t wb_bt_driver = {
    .name = "stm32wb-ipcc",
    .acquire_clocks = wb_acquire_clocks,
    .enable = wb_enable,
    .poll = wb_poll,
    .random = wb_random,
    .adv_start = wb_adv_start,
    .adv_stop = wb_adv_stop,
    .disconnect = wb_disconnect,
    .exchange_mtu = wb_exchange_mtu,
    .gatt_update = wb_gatt_update,
    .gatt_notify = wb_gatt_notify};

const embac_bt_driver_t* embac_bt_platform_driver(void) {
	return &wb_bt_driver;
}
