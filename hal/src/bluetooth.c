#include <embac/hal/bluetooth_driver.h>
#include <embac/hal/time.h>
#include <limits.h>
#include <string.h>

static embac_bt_t* active;

static bool valid(const embac_bt_t* driver) {
	return driver && active == driver && driver->_self == driver &&
	       driver->_driver != NULL;
}

static bool uuid_valid(const embac_bt_uuid_t* uuid) {
	return uuid->type == 1u || uuid->type == 2u;
}

static bool characteristic_owned(
    const embac_bt_t* driver,
    const embac_bt_gatt_characteristic_t* characteristic) {
	for (size_t s = 0; s < driver->_service_count; ++s)
		for (size_t i = 0; i < driver->_services[s]->count; ++i)
			if (&driver->_services[s]->characteristics[i] == characteristic)
				return true;
	return false;
}

void embac_bt_driver_clear_subscriptions(embac_bt_t* driver) {
	for (size_t s = 0; s < driver->_service_count; ++s)
		for (size_t i = 0; i < driver->_services[s]->count; ++i)
			driver->_services[s]->characteristics[i]._subscribed = false;
}

void embac_bt_driver_on_connected(embac_bt_t* driver,
                                  const embac_bt_conn_t* connection) {
	driver->connection = *connection;
	embac_bt_driver_clear_subscriptions(driver);
	driver->state = EMBAC_BT_CONNECTED;
	if (driver->_callbacks.connected)
		driver->_callbacks.connected(&driver->connection,
		                             driver->_callbacks.user);
}

void embac_bt_driver_on_disconnected(embac_bt_t* driver, uint8_t reason) {
	driver->state = EMBAC_BT_READY;
	embac_bt_driver_clear_subscriptions(driver);
	if (driver->_callbacks.disconnected)
		driver->_callbacks.disconnected(&driver->connection, reason,
		                                driver->_callbacks.user);
	driver->connection.handle = EMBAC_BT_CONN_NONE;
}

void embac_bt_driver_on_mtu_updated(embac_bt_t* driver, uint16_t mtu) {
	if (mtu < 23u)
		return;
	driver->connection.mtu = mtu < driver->_att_mtu ? mtu : driver->_att_mtu;
}

uint8_t embac_bt_driver_on_write(
    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
    const uint8_t* data, size_t length) {
	if (length <= driver->_att_mtu - 3u && length + 3u > driver->connection.mtu)
		driver->connection.mtu = (uint16_t)(length + 3u);
	if (!characteristic)
		return 0x03u;
	if (length > characteristic->maximum_length)
		return 0x0du;
	if (!characteristic->write)
		return 0x03u;
	return characteristic->write(&driver->connection, characteristic, data,
	                             length, characteristic->user);
}

void embac_bt_driver_on_subscription(
    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
    bool enabled) {
	if (!characteristic)
		return;
	characteristic->_subscribed = enabled;
	if (driver->_callbacks.subscription_changed)
		driver->_callbacks.subscription_changed(
		    &driver->connection, characteristic, enabled,
		    driver->_callbacks.user);
}

embac_status_t embac_bt_build(const embac_bt_config_t* config,
                              embac_bt_t* driver) {
	if (!config || !driver || !config->name || !config->clocks ||
	    config->att_mtu < 23u || config->att_mtu > 247u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	const embac_bt_driver_t* backend =
	    config->driver ? config->driver : embac_bt_platform_driver();
	if (!backend || !backend->acquire_clocks || !backend->enable ||
	    !backend->poll || !backend->random || !backend->adv_start ||
	    !backend->adv_stop || !backend->disconnect || !backend->exchange_mtu ||
	    !backend->gatt_update || !backend->gatt_notify)
		return EMBAC_ERROR_UNSUPPORTED;
	if (active || driver->_self)
		return EMBAC_ERROR_RESOURCE_BUSY;
	size_t length = 0;
	while (length < 21u && config->name[length])
		++length;
	if (!length || length > 20u || (config->identity[5] & 0xc0u) != 0xc0u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	bool all_zero = true, all_one = true;
	for (unsigned i = 0; i < 6u; ++i) {
		uint8_t mask = i == 5u ? 0x3fu : 0xffu;
		if (config->identity[i] & mask)
			all_zero = false;
		if ((config->identity[i] & mask) != mask)
			all_one = false;
	}
	if (all_zero || all_one)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = backend->acquire_clocks(config->clocks);
	if (status != EMBAC_OK)
		return status;
	*driver = (embac_bt_t){._self = driver,
	                       ._clocks = config->clocks,
	                       ._driver = backend,
	                       .state = EMBAC_BT_CONFIGURED,
	                       .connection.handle = EMBAC_BT_CONN_NONE,
	                       ._callbacks = config->callbacks,
	                       ._att_mtu = config->att_mtu};
	memcpy(driver->_name, config->name, length + 1u);
	memcpy(driver->_identity, config->identity, 6u);
	active = driver;
	return EMBAC_OK;
}

const char* embac_bt_driver_name(const embac_bt_t* driver) {
	return valid(driver) && driver->_driver->name ? driver->_driver->name : "";
}

embac_status_t embac_bt_gatt_service_register(
    embac_bt_t* driver, embac_bt_gatt_service_t* service) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->state != EMBAC_BT_CONFIGURED || driver->_dispatching)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (!service || !uuid_valid(&service->uuid) || !service->characteristics ||
	    !service->count || service->count > EMBAC_BT_MAX_CHARACTERISTICS ||
	    driver->_service_count >= EMBAC_BT_MAX_SERVICES ||
	    driver->_characteristic_count + service->count >
	        EMBAC_BT_MAX_CHARACTERISTICS)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	for (size_t i = 0; i < driver->_service_count; ++i) {
		if (driver->_services[i] == service)
			return EMBAC_ERROR_RESOURCE_BUSY;
		for (size_t a = 0; a < driver->_services[i]->count; ++a)
			for (size_t b = 0; b < service->count; ++b)
				if (&driver->_services[i]->characteristics[a] ==
				    &service->characteristics[b])
					return EMBAC_ERROR_RESOURCE_BUSY;
	}
	for (size_t i = 0; i < service->count; ++i) {
		embac_bt_gatt_characteristic_t* characteristic =
		    &service->characteristics[i];
		if (!uuid_valid(&characteristic->uuid) ||
		    !characteristic->maximum_length ||
		    characteristic->maximum_length > EMBAC_BT_MAX_VALUE ||
		    characteristic->maximum_length > driver->_att_mtu - 3u ||
		    !characteristic->properties ||
		    (characteristic->properties &
		     ~(EMBAC_BT_GATT_READ | EMBAC_BT_GATT_WRITE |
		       EMBAC_BT_GATT_NOTIFY)) ||
		    characteristic->initial_length > characteristic->maximum_length ||
		    (characteristic->initial_length &&
		     !characteristic->initial_value) ||
		    ((characteristic->properties & EMBAC_BT_GATT_WRITE) &&
		     !characteristic->write))
			return EMBAC_ERROR_INVALID_CONFIGURATION;
	}
	driver->_services[driver->_service_count++] = service;
	driver->_characteristic_count += service->count;
	return EMBAC_OK;
}

embac_status_t embac_bt_enable(embac_bt_t* driver, uint32_t timeout_ms) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->state != EMBAC_BT_CONFIGURED || driver->_dispatching)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (timeout_ms > (uint32_t)INT32_MAX)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	return driver->_driver->enable(driver, timeout_ms);
}

embac_status_t embac_bt_poll(embac_bt_t* driver) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->_dispatching)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (driver->state == EMBAC_BT_FAULT)
		return driver->error;
	if (driver->state == EMBAC_BT_CONFIGURED ||
	    driver->state == EMBAC_BT_BOOTING)
		return EMBAC_ERROR_NOT_INITIALIZED;
	driver->_dispatching = true;
	embac_status_t status = driver->_driver->poll(driver);
	driver->_dispatching = false;
	return status;
}

embac_status_t embac_bt_random(embac_bt_t* driver, void* output,
                               size_t length) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->_dispatching)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (driver->state < EMBAC_BT_READY || driver->state > EMBAC_BT_CONNECTED)
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (length && !output)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	return driver->_driver->random(driver, output, length);
}

embac_status_t embac_bt_le_adv_start(embac_bt_t* driver, uint16_t minimum,
                                     uint16_t maximum) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->state != EMBAC_BT_READY || driver->_dispatching)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (minimum < 0x20u || maximum < minimum || maximum > 0x4000u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = driver->_driver->adv_start(driver, minimum, maximum);
	if (status == EMBAC_OK)
		driver->state = EMBAC_BT_ADVERTISING;
	return status;
}

embac_status_t embac_bt_le_adv_stop(embac_bt_t* driver) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->state != EMBAC_BT_ADVERTISING || driver->_dispatching)
		return EMBAC_ERROR_RESOURCE_BUSY;
	embac_status_t status = driver->_driver->adv_stop(driver);
	if (status == EMBAC_OK)
		driver->state = EMBAC_BT_READY;
	return status;
}

embac_status_t embac_bt_conn_disconnect(embac_bt_t* driver, uint8_t reason) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->state != EMBAC_BT_CONNECTED || driver->_dispatching)
		return EMBAC_ERROR_RESOURCE_BUSY;
	return driver->_driver->disconnect(driver, reason);
}

embac_status_t embac_bt_exchange_mtu(embac_bt_t* driver) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->state != EMBAC_BT_CONNECTED || driver->_dispatching)
		return EMBAC_ERROR_RESOURCE_BUSY;
	return driver->_driver->exchange_mtu(driver);
}

size_t embac_bt_value_capacity(const embac_bt_t* driver) {
	if (!valid(driver) || driver->state != EMBAC_BT_CONNECTED ||
	    driver->connection.mtu < 23u)
		return 0u;
	size_t length = driver->connection.mtu - 3u;
	return length < EMBAC_BT_MAX_VALUE ? length : EMBAC_BT_MAX_VALUE;
}

embac_status_t embac_bt_gatt_update(
    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->_dispatching || driver->state < EMBAC_BT_READY ||
	    driver->state > EMBAC_BT_CONNECTED)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (!characteristic || !characteristic_owned(driver, characteristic) ||
	    length > characteristic->maximum_length || (length && !data))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	return driver->_driver->gatt_update(driver, characteristic, data, length);
}

embac_status_t embac_bt_gatt_notify(
    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->state != EMBAC_BT_CONNECTED)
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (!characteristic || !characteristic_owned(driver, characteristic) ||
	    !(characteristic->properties & EMBAC_BT_GATT_NOTIFY))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!characteristic->_subscribed)
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->_dispatching)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (length > characteristic->maximum_length ||
	    length > embac_bt_value_capacity(driver) || (length && !data))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	return driver->_driver->gatt_notify(driver, characteristic, data, length);
}
