#include <embac/hal/bluetooth_driver.h>

#include "internal.h"
#include "nrf_bt_transport.h"

static embac_status_t nrf_acquire_clocks(const embac_clocks_t* clocks) {
	if (!embac_nrf_clocks_valid(clocks))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	return embac_nrf_clock_acquire(clocks);
}

static embac_status_t nrf_enable(embac_bt_t* driver, uint32_t timeout_ms) {
	embac_status_t status = embac_nrf_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;
	status = embac_nrf_bt_transport_init(driver->_clocks, driver->_identity,
	                                     driver->_name, driver->_att_mtu);
	if (status != EMBAC_OK)
		return status;
	driver->state = EMBAC_BT_BOOTING;
	uint32_t start = embac_time_now_ms();
	while (!embac_nrf_bt_info.ready) {
		embac_nrf_bt_transport_poll();
		if (embac_nrf_expired(start, timeout_ms)) {
			status = EMBAC_ERROR_TIMEOUT;
			goto fail;
		}
	}
	if (embac_nrf_bt_info.ready == 2u) {
		driver->state = EMBAC_BT_NEEDS_FIRMWARE;
		driver->error = EMBAC_ERROR_NOT_INITIALIZED;
		return driver->error;
	}
	for (size_t s = 0; s < driver->_service_count; ++s) {
		embac_bt_gatt_service_t* service = driver->_services[s];
		status = embac_nrf_bt_transport_add_service(service);
		if (status != EMBAC_OK)
			goto fail;
		for (size_t i = 0; i < service->count; ++i) {
			status = embac_nrf_bt_transport_add_characteristic(
			    service, &service->characteristics[i]);
			if (status != EMBAC_OK)
				goto fail;
		}
	}
	driver->state = EMBAC_BT_READY;
	return EMBAC_OK;
fail:
	driver->state = EMBAC_BT_FAULT;
	driver->error = status;
	return status;
}

static embac_status_t nrf_random(embac_bt_t* driver, void* output,
                                 size_t length) {
	(void)driver;
	return embac_nrf_bt_transport_random(output, length);
}

static embac_status_t nrf_adv_start(embac_bt_t* driver, uint16_t minimum,
                                    uint16_t maximum) {
	return embac_nrf_bt_transport_adv_start(minimum, maximum, driver->_name);
}

static embac_status_t nrf_adv_stop(embac_bt_t* driver) {
	(void)driver;
	return embac_nrf_bt_transport_adv_stop();
}

static embac_status_t nrf_disconnect(embac_bt_t* driver, uint8_t reason) {
	return embac_nrf_bt_transport_disconnect(driver->connection.handle, reason);
}

static embac_status_t nrf_exchange_mtu(embac_bt_t* driver) {
	return embac_nrf_bt_transport_exchange_mtu(driver->connection.handle);
}

static embac_status_t nrf_gatt_update(
    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length) {
	(void)driver;
	return embac_nrf_bt_transport_gatt_update(characteristic, data, length);
}

static embac_status_t nrf_gatt_notify(
    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length) {
	return embac_nrf_bt_transport_gatt_notify(driver->connection.handle,
	                                          characteristic, data, length);
}

static embac_bt_gatt_characteristic_t* find_characteristic(
    embac_bt_t* driver, uint16_t handle, uint16_t offset) {
	for (size_t s = 0; s < driver->_service_count; ++s) {
		for (size_t i = 0; i < driver->_services[s]->count; ++i) {
			embac_bt_gatt_characteristic_t* ch =
			    &driver->_services[s]->characteristics[i];
			if (handle == ch->_declaration_handle + offset)
				return ch;
		}
	}
	return NULL;
}

static embac_status_t nrf_poll(embac_bt_t* driver) {
	embac_nrf_bt_transport_poll();
	if (embac_nrf_bt_info.error != EMBAC_OK) {
		driver->error = embac_nrf_bt_info.error;
		driver->state = EMBAC_BT_FAULT;
		return driver->error;
	}
	embac_nrf_bt_event_t evt;
	while (embac_nrf_bt_transport_event(&evt)) {
		if (evt.type == EMBAC_NRF_BT_EVT_CONNECTED) {
			if (evt.connection.mtu < 23u)
				evt.connection.mtu = 23u;
			embac_bt_driver_on_connected(driver, &evt.connection);
		} else if (evt.type == EMBAC_NRF_BT_EVT_DISCONNECTED) {
			if (evt.connection.handle == driver->connection.handle)
				embac_bt_driver_on_disconnected(driver, evt.reason);
		} else if (evt.type == EMBAC_NRF_BT_EVT_MTU_UPDATED) {
			if (evt.connection.handle != driver->connection.handle ||
			    evt.mtu < 23u) {
				++driver->malformed_events;
				driver->error = EMBAC_ERROR_PROTOCOL;
				driver->state = EMBAC_BT_FAULT;
				return driver->error;
			}
			embac_bt_driver_on_mtu_updated(driver, evt.mtu);
		} else if (evt.type == EMBAC_NRF_BT_EVT_GATT_WRITE) {
			if (evt.connection.handle != driver->connection.handle ||
			    evt.length > EMBAC_BT_MAX_VALUE) {
				++driver->malformed_events;
				driver->error = EMBAC_ERROR_PROTOCOL;
				driver->state = EMBAC_BT_FAULT;
				return driver->error;
			}
			embac_bt_gatt_characteristic_t* ch =
			    find_characteristic(driver, evt.attr_handle, 1u);
			uint8_t att_err =
			    embac_bt_driver_on_write(driver, ch, evt.data, evt.length);
			embac_status_t status = embac_nrf_bt_transport_write_response(
			    evt.connection.handle, evt.attr_handle, att_err);
			if (status != EMBAC_OK) {
				driver->error = status;
				driver->state = EMBAC_BT_FAULT;
				return status;
			}
		} else if (evt.type == EMBAC_NRF_BT_EVT_GATT_SUBSCRIPTION) {
			if (evt.connection.handle != driver->connection.handle) {
				++driver->malformed_events;
				driver->error = EMBAC_ERROR_PROTOCOL;
				driver->state = EMBAC_BT_FAULT;
				return driver->error;
			}
			embac_bt_gatt_characteristic_t* ch =
			    find_characteristic(driver, evt.attr_handle, 2u);
			if (ch && (ch->properties & EMBAC_BT_GATT_NOTIFY))
				embac_bt_driver_on_subscription(driver, ch, evt.subscribed);
		} else {
			++driver->malformed_events;
			driver->error = EMBAC_ERROR_PROTOCOL;
			driver->state = EMBAC_BT_FAULT;
			return driver->error;
		}
	}
	return EMBAC_OK;
}

static const embac_bt_driver_t nrf_bt_driver = {
    .name = "nrf54l-sdc",
    .acquire_clocks = nrf_acquire_clocks,
    .enable = nrf_enable,
    .poll = nrf_poll,
    .random = nrf_random,
    .adv_start = nrf_adv_start,
    .adv_stop = nrf_adv_stop,
    .disconnect = nrf_disconnect,
    .exchange_mtu = nrf_exchange_mtu,
    .gatt_update = nrf_gatt_update,
    .gatt_notify = nrf_gatt_notify};

const embac_bt_driver_t* embac_bt_platform_driver(void) {
	return &nrf_bt_driver;
}
