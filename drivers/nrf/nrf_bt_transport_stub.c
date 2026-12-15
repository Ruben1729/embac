#include "nrf_bt_transport.h"

/* Weak default nRF54L Bluetooth transport when no SoftDevice Controller /
 * MPSL adapter is linked. Override these symbols in application firmware when
 * integrating Nordic's SoftDevice Controller (sdk-nrfxlib). */
__attribute__((weak)) embac_nrf_bt_transport_info_t embac_nrf_bt_info = {
    .ready = 2u, .error = EMBAC_OK};

__attribute__((weak)) embac_status_t embac_nrf_bt_transport_init(
    const embac_clocks_t* clocks, const uint8_t identity[6], const char* name,
    uint16_t att_mtu) {
	(void)clocks;
	(void)identity;
	(void)name;
	(void)att_mtu;
	embac_nrf_bt_info.ready = 2u;
	return EMBAC_OK;
}
__attribute__((weak)) embac_status_t embac_nrf_bt_transport_add_service(
    embac_bt_gatt_service_t* service) {
	(void)service;
	return EMBAC_ERROR_UNSUPPORTED;
}
__attribute__((weak)) embac_status_t embac_nrf_bt_transport_add_characteristic(
    embac_bt_gatt_service_t* service,
    embac_bt_gatt_characteristic_t* characteristic) {
	(void)service;
	(void)characteristic;
	return EMBAC_ERROR_UNSUPPORTED;
}
__attribute__((weak)) void embac_nrf_bt_transport_poll(void) {}
__attribute__((weak)) bool embac_nrf_bt_transport_event(
    embac_nrf_bt_event_t* event) {
	(void)event;
	return false;
}
__attribute__((weak)) embac_status_t embac_nrf_bt_transport_write_response(
    uint16_t conn_handle, uint16_t attr_handle, uint8_t att_error) {
	(void)conn_handle;
	(void)attr_handle;
	(void)att_error;
	return EMBAC_ERROR_UNSUPPORTED;
}
__attribute__((weak)) embac_status_t embac_nrf_bt_transport_random(
    void* output, size_t length) {
	(void)output;
	(void)length;
	return EMBAC_ERROR_UNSUPPORTED;
}
__attribute__((weak)) embac_status_t embac_nrf_bt_transport_adv_start(
    uint16_t minimum, uint16_t maximum, const char* name) {
	(void)minimum;
	(void)maximum;
	(void)name;
	return EMBAC_ERROR_UNSUPPORTED;
}
__attribute__((weak)) embac_status_t embac_nrf_bt_transport_adv_stop(void) {
	return EMBAC_ERROR_UNSUPPORTED;
}
__attribute__((weak)) embac_status_t embac_nrf_bt_transport_disconnect(
    uint16_t conn_handle, uint8_t reason) {
	(void)conn_handle;
	(void)reason;
	return EMBAC_ERROR_UNSUPPORTED;
}
__attribute__((weak)) embac_status_t embac_nrf_bt_transport_exchange_mtu(
    uint16_t conn_handle) {
	(void)conn_handle;
	return EMBAC_ERROR_UNSUPPORTED;
}
__attribute__((weak)) embac_status_t embac_nrf_bt_transport_gatt_update(
    embac_bt_gatt_characteristic_t* characteristic, const void* data,
    size_t length) {
	(void)characteristic;
	(void)data;
	(void)length;
	return EMBAC_ERROR_UNSUPPORTED;
}
__attribute__((weak)) embac_status_t embac_nrf_bt_transport_gatt_notify(
    uint16_t conn_handle, embac_bt_gatt_characteristic_t* characteristic,
    const void* data, size_t length) {
	(void)conn_handle;
	(void)characteristic;
	(void)data;
	(void)length;
	return EMBAC_ERROR_UNSUPPORTED;
}
