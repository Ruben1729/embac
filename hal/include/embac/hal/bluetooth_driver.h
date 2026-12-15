/* Lower-level Bluetooth driver contract implemented per platform
 * (e.g. STM32WB CPU2 IPCC, nRF54L SoftDevice Controller / HCI). */
#ifndef EMBAC_HAL_BLUETOOTH_DRIVER_H
#define EMBAC_HAL_BLUETOOTH_DRIVER_H
#include <embac/bluetooth.h>

typedef struct embac_bt_driver {
	const char* name;
	embac_status_t (*acquire_clocks)(const embac_clocks_t* clocks);
	embac_status_t (*enable)(embac_bt_t* driver, uint32_t timeout_ms);
	embac_status_t (*poll)(embac_bt_t* driver);
	embac_status_t (*random)(embac_bt_t* driver, void* output, size_t length);
	embac_status_t (*adv_start)(embac_bt_t* driver, uint16_t minimum,
	                            uint16_t maximum);
	embac_status_t (*adv_stop)(embac_bt_t* driver);
	embac_status_t (*disconnect)(embac_bt_t* driver, uint8_t reason);
	embac_status_t (*exchange_mtu)(embac_bt_t* driver);
	embac_status_t (*gatt_update)(
	    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
	    const void* data, size_t length);
	embac_status_t (*gatt_notify)(
	    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
	    const void* data, size_t length);
} embac_bt_driver_t;

/* Default lower-level Bluetooth driver supplied by the selected device. */
const embac_bt_driver_t* embac_bt_platform_driver(void);

/* Shared event-delivery helpers called by lower-level drivers during poll(). */
void embac_bt_driver_clear_subscriptions(embac_bt_t* driver);
void embac_bt_driver_on_connected(embac_bt_t* driver,
                                  const embac_bt_conn_t* connection);
void embac_bt_driver_on_disconnected(embac_bt_t* driver, uint8_t reason);
void embac_bt_driver_on_mtu_updated(embac_bt_t* driver, uint16_t mtu);
uint8_t embac_bt_driver_on_write(
    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
    const uint8_t* data, size_t length);
void embac_bt_driver_on_subscription(
    embac_bt_t* driver, embac_bt_gatt_characteristic_t* characteristic,
    bool enabled);
#endif
