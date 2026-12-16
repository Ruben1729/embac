/* Zero-blob bare-metal nRF54L Bluetooth LE broadcaster + CRACEN hardware TRNG.
 * All symbols remain weak so applications linking Nordic's SoftDevice Controller
 * (sdk-nrfxlib) can override this transport for full GATT connections. */
#include "nrf_bt_transport.h"

#include <embac/hal/time.h>
#include <nrf.h>
#include <string.h>

__attribute__((weak)) embac_nrf_bt_transport_info_t embac_nrf_bt_info = {
    .ready = 0u, .error = EMBAC_OK};

static uint8_t bt_identity[6];
static uint16_t bt_uuid16[EMBAC_BT_MAX_SERVICES];
static size_t bt_uuid16_count;
static uint16_t bt_next_handle = 1u;
static bool bt_cracen_ready;
static bool bt_adv_active;
static uint32_t bt_adv_interval_ms = 100u;
static uint32_t bt_last_adv_ms;
static uint32_t bt_tx_packets;
static __attribute__((aligned(4))) uint8_t bt_adv_pdu[40];

static bool bt_expired(uint32_t start_ms, uint32_t timeout_ms) {
	return (uint32_t)(embac_time_now_ms() - start_ms) >= timeout_ms;
}

static embac_status_t bt_ensure_hfxo(uint32_t timeout_ms) {
	if ((NRF_CLOCK->XO.STAT & CLOCK_XO_STAT_STATE_Msk) != 0u)
		return EMBAC_OK;
	NRF_CLOCK->EVENTS_XOSTARTED = 0u;
	(void)NRF_CLOCK->EVENTS_XOSTARTED;
	NRF_CLOCK->TASKS_XOSTART = 1u;
	uint32_t start = embac_time_now_ms();
	while (NRF_CLOCK->EVENTS_XOSTARTED == 0u) {
		if ((NRF_CLOCK->XO.STAT & CLOCK_XO_STAT_STATE_Msk) != 0u)
			return EMBAC_OK;
		if (bt_expired(start, timeout_ms))
			return EMBAC_ERROR_TIMEOUT;
	}
	return EMBAC_OK;
}

static void bt_cracen_rng_soft_reset(void) {
	uint32_t ctrl = NRF_CRACENCORE->RNGCONTROL.CONTROL;
	NRF_CRACENCORE->RNGCONTROL.CONTROL =
	    ctrl | CRACENCORE_RNGCONTROL_CONTROL_SOFTRST_Msk;
	NRF_CRACENCORE->RNGCONTROL.CONTROL =
	    ctrl & ~CRACENCORE_RNGCONTROL_CONTROL_SOFTRST_Msk;
}

static embac_status_t bt_cracen_init(void) {
	if (bt_cracen_ready &&
	    (NRF_CRACEN->ENABLE & CRACEN_ENABLE_RNG_Msk) != 0u) {
		uint32_t fsm = (NRF_CRACENCORE->RNGCONTROL.STATUS &
		                CRACENCORE_RNGCONTROL_STATUS_STATE_Msk) >>
		               CRACENCORE_RNGCONTROL_STATUS_STATE_Pos;
		if (fsm != CRACENCORE_RNGCONTROL_STATUS_STATE_RESET &&
		    fsm != CRACENCORE_RNGCONTROL_STATUS_STATE_ERROR)
			return EMBAC_OK;
	}

	bt_cracen_ready = false;
	NRF_CRACEN->ENABLE |= CRACEN_ENABLE_RNG_Msk;
	(void)NRF_CRACEN->ENABLE;

	/* nRF54LM20A CRACEN Lite NIST SP800-90B health-test cut-offs */
	NRF_CRACENCORE->RNGCONTROL.REPEATTHRESHOLD = 21u;
	NRF_CRACENCORE->RNGCONTROL.PROPTESTCUTOFF = 311u;

	bt_cracen_rng_soft_reset();

	uint32_t depth = NRF_CRACENCORE->RNGCONTROL.FIFODEPTH;
	uint32_t threshold = depth >= 8u ? (depth / 4u - 1u) : 3u;
	NRF_CRACENCORE->RNGCONTROL.FIFOTHRESHOLD = threshold;
	NRF_CRACENCORE->RNGCONTROL.COOLDOWNPERIOD = 0u;
	NRF_CRACENCORE->RNGCONTROL.SAMPLINGPERIOD = 241u;
	NRF_CRACENCORE->RNGCONTROL.WARMUPPERIOD = 512u;
	NRF_CRACENCORE->RNGCONTROL.CONTROL =
	    CRACENCORE_RNGCONTROL_CONTROL_ENABLE_Msk |
	    (4UL << CRACENCORE_RNGCONTROL_CONTROL_NB128BITBLOCKS_Pos);

	uint32_t start = embac_time_now_ms();
	while (NRF_CRACENCORE->RNGCONTROL.FIFOLEVEL < 4u) {
		uint32_t st = (NRF_CRACENCORE->RNGCONTROL.STATUS &
		               CRACENCORE_RNGCONTROL_STATUS_STATE_Msk) >>
		              CRACENCORE_RNGCONTROL_STATUS_STATE_Pos;
		if (st == CRACENCORE_RNGCONTROL_STATUS_STATE_ERROR)
			return EMBAC_ERROR_IO;
		if (bt_expired(start, 100u))
			return EMBAC_ERROR_TIMEOUT;
	}
	for (unsigned i = 0u; i < 4u; ++i)
		NRF_CRACENCORE->RNGCONTROL.KEY[i] =
		    NRF_CRACENCORE->RNGCONTROL.FIFO[0];

	/* Flush pre-key FIFO data and restart conditioned entropy generation */
	bt_cracen_rng_soft_reset();
	NRF_CRACENCORE->RNGCONTROL.CONTROL |=
	    CRACENCORE_RNGCONTROL_CONTROL_ENABLE_Msk;
	bt_cracen_ready = true;
	return EMBAC_OK;
}

static void bt_radio_configure_ble1m(void) {
	if (NRF_RADIO->STATE != RADIO_STATE_STATE_Disabled) {
		NRF_RADIO->SHORTS = 0u;
		NRF_RADIO->EVENTS_DISABLED = 0u;
		(void)NRF_RADIO->EVENTS_DISABLED;
		NRF_RADIO->TASKS_DISABLE = 1u;
		for (uint32_t spin = 0u;
		     spin < 200000u && NRF_RADIO->EVENTS_DISABLED == 0u; ++spin) {
		}
	}
	NRF_RADIO->MODE = (RADIO_MODE_MODE_Ble_1Mbit << RADIO_MODE_MODE_Pos);
	NRF_RADIO->TIMING = (RADIO_TIMING_RU_Fast << RADIO_TIMING_RU_Pos);
	NRF_RADIO->TXPOWER =
	    (RADIO_TXPOWER_TXPOWER_0dBm << RADIO_TXPOWER_TXPOWER_Pos);
	/* BLE Primary Advertising Access Address 0x8E89BED6 */
	NRF_RADIO->BASE0 = 0x89BED600UL;
	NRF_RADIO->PREFIX0 = 0x0000008EUL;
	NRF_RADIO->TXADDRESS = 0u;
	NRF_RADIO->RXADDRESSES = RADIO_RXADDRESSES_ADDR0_Msk;
	NRF_RADIO->PCNF0 = (1UL << RADIO_PCNF0_S0LEN_Pos) |
	                   (8UL << RADIO_PCNF0_LFLEN_Pos) |
	                   (RADIO_PCNF0_PLEN_8bit << RADIO_PCNF0_PLEN_Pos);
	NRF_RADIO->PCNF1 =
	    (37UL << RADIO_PCNF1_MAXLEN_Pos) | (3UL << RADIO_PCNF1_BALEN_Pos) |
	    (RADIO_PCNF1_ENDIAN_Little << RADIO_PCNF1_ENDIAN_Pos) |
	    (RADIO_PCNF1_WHITEEN_Enabled << RADIO_PCNF1_WHITEEN_Pos);
	NRF_RADIO->CRCCNF = (RADIO_CRCCNF_LEN_Three << RADIO_CRCCNF_LEN_Pos) |
	                    (RADIO_CRCCNF_SKIPADDR_Skip << RADIO_CRCCNF_SKIPADDR_Pos);
	NRF_RADIO->CRCPOLY = 0x00065BUL;
	NRF_RADIO->CRCINIT = 0x00555555UL;
}

static void bt_build_adv_pdu(const char* name) {
	/* ADV_NONCONN_IND (0x02) | TxAdd random static address (0x40) */
	bt_adv_pdu[0] = 0x42u;
	memcpy(&bt_adv_pdu[2], bt_identity, 6u);

	size_t pos = 8u; /* Max PDU bytes = 2 header + 6 AdvA + 31 AdvData = 39 */
	/* AD 1: Flags (LE General Discoverable | BR/EDR Not Supported) */
	bt_adv_pdu[pos++] = 2u;
	bt_adv_pdu[pos++] = 0x01u;
	bt_adv_pdu[pos++] = 0x06u;

	/* AD 2: Registered 16-bit GATT Service UUIDs */
	if (bt_uuid16_count > 0u && pos + 2u + bt_uuid16_count * 2u <= 39u) {
		bt_adv_pdu[pos++] = (uint8_t)(1u + bt_uuid16_count * 2u);
		bt_adv_pdu[pos++] = 0x03u;
		for (size_t i = 0u; i < bt_uuid16_count; ++i) {
			bt_adv_pdu[pos++] = (uint8_t)(bt_uuid16[i] & 0xFFu);
			bt_adv_pdu[pos++] = (uint8_t)((bt_uuid16[i] >> 8u) & 0xFFu);
		}
	}

	/* AD 3: Complete (0x09) or Shortened (0x08) Local Name */
	if (name && name[0] != '\0' && pos + 2u < 39u) {
		size_t full_len = 0u;
		while (name[full_len] != '\0')
			++full_len;
		size_t room = 39u - (pos + 2u);
		size_t copy_len = full_len <= room ? full_len : room;
		bt_adv_pdu[pos++] = (uint8_t)(1u + copy_len);
		bt_adv_pdu[pos++] = copy_len == full_len ? 0x09u : 0x08u;
		memcpy(&bt_adv_pdu[pos], name, copy_len);
		pos += copy_len;
	}

	bt_adv_pdu[1] = (uint8_t)(pos - 2u);
}

static embac_status_t bt_tx_adv_event(void) {
	static const uint8_t ble_channels[3] = {37u, 38u, 39u};
	static const uint8_t ble_freqs[3] = {2u, 26u, 80u};

	embac_status_t status = bt_ensure_hfxo(50u);
	if (status != EMBAC_OK)
		return status;

	bt_radio_configure_ble1m();
	NRF_RADIO->PACKETPTR = (uint32_t)(uintptr_t)bt_adv_pdu;
	NRF_RADIO->SHORTS =
	    RADIO_SHORTS_TXREADY_START_Msk | RADIO_SHORTS_PHYEND_DISABLE_Msk;

	for (unsigned i = 0u; i < 3u; ++i) {
		NRF_RADIO->FREQUENCY = ble_freqs[i];
		NRF_RADIO->DATAWHITE =
		    RADIO_DATAWHITE_ResetValue | (uint32_t)ble_channels[i];
		NRF_RADIO->EVENTS_PHYEND = 0u;
		NRF_RADIO->EVENTS_DISABLED = 0u;
		(void)NRF_RADIO->EVENTS_DISABLED;
		NRF_RADIO->TASKS_TXEN = 1u;

		uint32_t spins = 0u;
		while (NRF_RADIO->EVENTS_DISABLED == 0u) {
			if (++spins > 500000u) {
				NRF_RADIO->SHORTS = 0u;
				NRF_RADIO->TASKS_DISABLE = 1u;
				return EMBAC_ERROR_TIMEOUT;
			}
		}
		if (NRF_RADIO->EVENTS_PHYEND == 0u)
			return EMBAC_ERROR_IO;
		++bt_tx_packets;
	}
	NRF_RADIO->SHORTS = 0u;
	return EMBAC_OK;
}

__attribute__((weak)) uint32_t embac_nrf_bt_transport_tx_count(void) {
	return bt_tx_packets;
}

__attribute__((weak)) embac_status_t embac_nrf_bt_transport_init(
    const embac_clocks_t* clocks, const uint8_t identity[6], const char* name,
    uint16_t att_mtu) {
	(void)clocks;
	(void)name;
	(void)att_mtu;
	embac_status_t status = bt_ensure_hfxo(100u);
	if (status != EMBAC_OK)
		return status;
	status = bt_cracen_init();
	if (status != EMBAC_OK)
		return status;

	memcpy(bt_identity, identity, 6u);
	bt_uuid16_count = 0u;
	bt_next_handle = 1u;
	bt_adv_active = false;
	bt_tx_packets = 0u;
	embac_nrf_bt_info.error = EMBAC_OK;
	embac_nrf_bt_info.ready = 1u;
	return EMBAC_OK;
}

__attribute__((weak)) embac_status_t embac_nrf_bt_transport_add_service(
    embac_bt_gatt_service_t* service) {
	if (!service)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	service->_handle = bt_next_handle++;
	if (service->uuid.type == 1u && bt_uuid16_count < EMBAC_BT_MAX_SERVICES) {
		bt_uuid16[bt_uuid16_count++] =
		    (uint16_t)service->uuid.value[0] |
		    ((uint16_t)service->uuid.value[1] << 8u);
	}
	return EMBAC_OK;
}

__attribute__((weak)) embac_status_t embac_nrf_bt_transport_add_characteristic(
    embac_bt_gatt_service_t* service,
    embac_bt_gatt_characteristic_t* characteristic) {
	if (!service || !characteristic)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	characteristic->_service_handle = service->_handle;
	characteristic->_declaration_handle = bt_next_handle;
	bt_next_handle = (uint16_t)(bt_next_handle +
	                            ((characteristic->properties &
	                              EMBAC_BT_GATT_NOTIFY)
	                                 ? 3u
	                                 : 2u));
	return EMBAC_OK;
}

__attribute__((weak)) void embac_nrf_bt_transport_poll(void) {
	if (!bt_adv_active)
		return;
	uint32_t now = embac_time_now_ms();
	if ((uint32_t)(now - bt_last_adv_ms) >= bt_adv_interval_ms) {
		bt_last_adv_ms = now;
		embac_status_t st = bt_tx_adv_event();
		if (st != EMBAC_OK)
			embac_nrf_bt_info.error = st;
	}
}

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
	if (length == 0u)
		return EMBAC_OK;
	if (!output)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = bt_cracen_init();
	if (status != EMBAC_OK)
		return status;

	uint8_t* dst = (uint8_t*)output;
	size_t written = 0u;
	while (written < length) {
		uint32_t start = embac_time_now_ms();
		while (NRF_CRACENCORE->RNGCONTROL.FIFOLEVEL == 0u) {
			uint32_t st = (NRF_CRACENCORE->RNGCONTROL.STATUS &
			               CRACENCORE_RNGCONTROL_STATUS_STATE_Msk) >>
			              CRACENCORE_RNGCONTROL_STATUS_STATE_Pos;
			if (st == CRACENCORE_RNGCONTROL_STATUS_STATE_ERROR) {
				bt_cracen_ready = false;
				return EMBAC_ERROR_IO;
			}
			if (bt_expired(start, 50u))
				return EMBAC_ERROR_TIMEOUT;
		}
		uint32_t word = NRF_CRACENCORE->RNGCONTROL.FIFO[0];
		for (unsigned b = 0u; b < 4u && written < length; ++b) {
			dst[written++] = (uint8_t)(word & 0xFFu);
			word >>= 8u;
		}
	}
	return EMBAC_OK;
}

__attribute__((weak)) embac_status_t embac_nrf_bt_transport_adv_start(
    uint16_t minimum, uint16_t maximum, const char* name) {
	(void)maximum;
	bt_build_adv_pdu(name);
	uint32_t interval_ms = ((uint32_t)minimum * 5u) / 8u;
	if (interval_ms < 20u)
		interval_ms = 20u;
	bt_adv_interval_ms = interval_ms;
	embac_status_t status = bt_tx_adv_event();
	if (status != EMBAC_OK)
		return status;
	bt_last_adv_ms = embac_time_now_ms();
	bt_adv_active = true;
	return EMBAC_OK;
}

__attribute__((weak)) embac_status_t embac_nrf_bt_transport_adv_stop(void) {
	bt_adv_active = false;
	NRF_RADIO->SHORTS = 0u;
	if (NRF_RADIO->STATE != RADIO_STATE_STATE_Disabled) {
		NRF_RADIO->EVENTS_DISABLED = 0u;
		(void)NRF_RADIO->EVENTS_DISABLED;
		NRF_RADIO->TASKS_DISABLE = 1u;
		for (uint32_t spin = 0u;
		     spin < 200000u && NRF_RADIO->EVENTS_DISABLED == 0u; ++spin) {
		}
	}
	return EMBAC_OK;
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
	if (!characteristic || length > characteristic->maximum_length ||
	    (length && !data))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	return EMBAC_OK;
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
