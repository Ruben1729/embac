/* STM32WB35 CPU1 transport. Mailbox ABI follows ST AN5289 / CubeWB 1.22.0.
 * CPU1 consumes queues only while owning the corresponding IPCC notification.
 * Callbacks run later in the Bluetooth foreground dispatcher, never here. */
#include "wb_transport.h"

#include <string.h>

#include "internal.h"
#include "wb_protocol.h"

typedef struct node {
	struct node* volatile next, * volatile previous;
} node_t;
typedef struct {
	node_t node;
	uint8_t bytes[260];
} packet_t;
_Static_assert(sizeof(node_t) == 8u, "CPU2 mailbox nodes use 32-bit addresses");
typedef struct {
	uint32_t device, ble, thread, system, memory, traces, mac, zigbee, lld,
	    ble_lld;
} reference_t;
typedef struct {
	uint32_t command, status, events, acl;
} ble_table_t;
typedef struct {
	uint32_t command, events;
} system_table_t;
typedef struct {
	uint32_t spare_ble, spare_system, pool, pool_size, free_queue, trace_pool,
	    trace_size;
} memory_table_t;
/* Shared objects must be at 0x20030000 + IPCCDBA*4, before CPU2 is booted. */
__attribute__((section(".stmini_wpan_ref"), aligned(4),
               used)) static volatile reference_t reference;
__attribute__((section(".stmini_wpan"), aligned(4), used)) static struct {
	volatile uint32_t
	    device[16]; /* FUS info is larger; CPU2 publishes it asynchronously. */
	ble_table_t ble;
	system_table_t system;
	memory_table_t memory;
	uint32_t traces;
	node_t ble_queue, system_queue, free_queue, traces_queue;
	packet_t ble_command, system_command, ble_status, spare_ble, spare_system;
	uint8_t pool[8u * sizeof(packet_t)];
} shared;

static node_t local_free;
static stmini_wb_event_t events[8];
static unsigned event_read, event_write, event_count;
static bool initialized, command_busy, response_ready;
static uint16_t expected_opcode;
static uint8_t command_response[255];
static size_t command_response_length;
stmini_wb_transport_info_t stmini_wb_info;

static void queue_init(node_t* head) {
	head->next = head;
	head->previous = head;
}
static bool queue_empty(const node_t* head) { return head->next == head; }
static node_t* queue_pop(node_t* head) {
	node_t* node = head->next;
	head->next = node->next;
	node->next->previous = head;
	return node;
}
static void queue_append(node_t* head, node_t* node) {
	node->next = head;
	node->previous = head->previous;
	head->previous->next = node;
	head->previous = node;
}
static uint16_t le16(const uint8_t* data) {
	return (uint16_t)(data[0] | ((uint16_t)data[1] << 8u));
}
static void free_buffers(void) {
	if ((IPCC->C1TOC2SR & (1u << 3u)) || queue_empty(&local_free))
		return;
	while (!queue_empty(&local_free))
		queue_append(&shared.free_queue, queue_pop(&local_free));
	__DMB();
	IPCC->C1SCR = 1u << 19u;
}
static void consume(node_t* queue, bool system) {
	/* The sender waits for its notification to be acknowledged before
	 * appending. */
	while (!queue_empty(queue)) {
		packet_t* packet = (packet_t*)queue_pop(queue);
		const uint8_t* data = packet->bytes;
		size_t length = (size_t)data[2] + 3u;
		++stmini_wb_info.received;
		if (system && data[1] == 0xffu && data[2] >= 3u &&
		    le16(data + 3u) == 0x9200u) {
			stmini_wb_info.ready = data[5] == 0u ? 1u : 2u;
		} else if (!system && command_busy && data[1] == 0x0eu &&
		           data[2] >= 3u && le16(data + 4u) == expected_opcode) {
			stmini_status_t status = stmini_wb_decode_response(
			    data, length, expected_opcode, command_response,
			    sizeof(command_response), &command_response_length);
			response_ready = status == STMINI_OK;
			if (status != STMINI_OK)
				stmini_wb_info.error = status;
		} else if (!system && command_busy && data[1] == 0x0fu &&
		           data[2] == 4u && le16(data + 5u) == expected_opcode) {
			command_response[0] = data[3];
			command_response_length = 1u;
			response_ready = true;
		} else if (!system) {
			if (event_count == 8u) {
				++stmini_wb_info.dropped;
				stmini_wb_info.error = STMINI_ERROR_OVERFLOW;
			} else {
				events[event_write].size = (uint16_t)length;
				memcpy(events[event_write].data, data, length);
				event_write = (event_write + 1u) % 8u;
				++event_count;
			}
		} else if (data[1] == 0xffu && data[2] >= 3u &&
		           le16(data + 3u) == 0x9201u) {
			stmini_wb_info.error = STMINI_ERROR_IO;
		}
		queue_append(&local_free, &packet->node);
		++stmini_wb_info.released;
	}
}
void stmini_wb_transport_poll(void) {
	if (!initialized)
		return;
	if (IPCC->C2TOC1SR & 2u) {
		__DMB();
		consume(&shared.system_queue, true);
		__DMB();
		IPCC->C1SCR = 2u;
	}
	if (IPCC->C2TOC1SR & 1u) {
		__DMB();
		consume(&shared.ble_queue, false);
		__DMB();
		IPCC->C1SCR = 1u;
	}
	if (IPCC->C2TOC1SR & 8u) {
		__DMB();
		while (!queue_empty(&shared.traces_queue))
			queue_append(&local_free, queue_pop(&shared.traces_queue));
		__DMB();
		IPCC->C1SCR = 8u;
	}
	free_buffers();
	/* FUS and wireless images publish different device information layouts. */
	if (shared.device[0] == 0xa94656b9u) {
		stmini_wb_info.fus_version = shared.device[3];
		stmini_wb_info.wireless_version = shared.device[5];
		stmini_wb_info.wireless_info = shared.device[7];
	} else {
		stmini_wb_info.fus_version = shared.device[1];
		stmini_wb_info.wireless_version = shared.device[4];
		stmini_wb_info.wireless_info = shared.device[6];
	}
}
bool stmini_wb_transport_event(stmini_wb_event_t* event) {
	if (!event || !event_count)
		return false;
	*event = events[event_read];
	event_read = (event_read + 1u) % 8u;
	--event_count;
	return true;
}
stmini_status_t stmini_wb_transport_init(const stmini_clocks_t* clocks) {
	if (initialized || (PWR->CR4 & PWR_CR4_C2BOOT))
		return STMINI_ERROR_RESOURCE_BUSY;
	if (!stmini_clocks_valid(clocks) ||
	    clocks->_config.hse_crystal_hz != 32000000u ||
	    clocks->_config.lse_crystal_hz != 32768u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if ((FLASH->IPCCBR & FLASH_IPCCBR_IPCCDBA) ||
	    (uintptr_t)&reference != 0x20030000u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	stmini_status_t status = stmini_clock_acquire(clocks);
	if (status != STMINI_OK)
		return status;
	memset(&shared, 0, sizeof(shared));
	queue_init(&shared.ble_queue);
	queue_init(&shared.system_queue);
	queue_init(&shared.free_queue);
	queue_init(&shared.traces_queue);
	queue_init(&local_free);
	shared.ble = (ble_table_t){(uint32_t)&shared.ble_command,
	                           (uint32_t)&shared.ble_status,
	                           (uint32_t)&shared.ble_queue, 0u};
	shared.system = (system_table_t){(uint32_t)&shared.system_command,
	                                 (uint32_t)&shared.system_queue};
	shared.memory = (memory_table_t){(uint32_t)&shared.spare_ble,
	                                 (uint32_t)&shared.spare_system,
	                                 (uint32_t)shared.pool,
	                                 sizeof(shared.pool),
	                                 (uint32_t)&shared.free_queue,
	                                 0u,
	                                 0u};
	shared.traces = (uint32_t)&shared.traces_queue;
	reference = (reference_t){.device = (uint32_t)shared.device,
	                          .ble = (uint32_t)&shared.ble,
	                          .system = (uint32_t)&shared.system,
	                          .memory = (uint32_t)&shared.memory,
	                          .traces = (uint32_t)&shared.traces};
	RCC->AHB3ENR |= RCC_AHB3ENR_IPCCEN;
	RCC->C2AHB3ENR |= RCC_C2AHB3ENR_IPCCEN;
	(void)RCC->AHB3ENR;
	IPCC->C1CR = 0u;
	IPCC->C1MR = 0x003f003fu; /* Foreground polling owns CPU1. */
	EXTI->RTSR2 |= 1u << 9u;
	EXTI->C2EMR2 |= 1u << 9u; /* CPU2 wakeup on IPCC RX, EXTI41. */
	/* Keep the CPU2 system clock sourced from HCLK and radio wakeup from LSE.
	 */
	RCC->EXTCFGR = (RCC->EXTCFGR & ~RCC_EXTCFGR_C2HPRE) |
	               (stmini_clocks_system_hz(clocks) > 32000000u
	                    ? (8u << RCC_EXTCFGR_C2HPRE_Pos)
	                    : 0u);
	RCC->CSR = (RCC->CSR & ~RCC_CSR_RFWKPSEL) | RCC_CSR_RFWKPSEL_0;
	__DMB();
	initialized = true;
	__SEV();
	__WFE();
	PWR->CR4 |= PWR_CR4_C2BOOT;
	return STMINI_OK;
}
static stmini_status_t command(bool system, uint16_t opcode,
                               const void* parameters, uint8_t length,
                               uint8_t* response, size_t capacity,
                               size_t* received, uint32_t timeout_ms) {
	if (!initialized)
		return STMINI_ERROR_NOT_INITIALIZED;
	if (stmini_wb_info.error != STMINI_OK)
		return stmini_wb_info.error;
	if (command_busy)
		return STMINI_ERROR_RESOURCE_BUSY;
	if ((length && !parameters) || (capacity && !response) || !received)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	*received = 0u;
	stmini_status_t status = stmini_timeout_valid(timeout_ms);
	if (status != STMINI_OK)
		return status;
	uint32_t flag = system ? 2u : 1u, start = stmini_time_now_ms();
	/* A timed-out mailbox is never overwritten while CPU2 still owns it. */
	if (IPCC->C1TOC2SR & flag)
		return STMINI_ERROR_RESOURCE_BUSY;
	command_busy = true;
	response_ready = false;
	expected_opcode = opcode;
	packet_t* packet = system ? &shared.system_command : &shared.ble_command;
	packet->bytes[0] = system ? 0x10u : 0x01u;
	packet->bytes[1] = (uint8_t)opcode;
	packet->bytes[2] = (uint8_t)(opcode >> 8u);
	packet->bytes[3] = length;
	if (length)
		memcpy(packet->bytes + 4u, parameters, length);
	__DMB();
	IPCC->C1SCR = flag << 16u;
	for (;;) {
		stmini_wb_transport_poll();
		if (system && !(IPCC->C1TOC2SR & flag)) {
			__DMB();
			/* System command-complete replaces the buffer from byte zero,
			 * omitting the linked-list header used by every other packet. */
			const uint8_t* serial = (const uint8_t*)packet;
			status = stmini_wb_decode_response(
			    serial, (size_t)serial[2] + 3u, opcode, command_response,
			    sizeof(command_response), &command_response_length);
			if (status != STMINI_OK)
				break;
			response_ready = true;
		}
		if (response_ready) {
			if (command_response_length > capacity)
				status = STMINI_ERROR_OVERFLOW;
			else {
				if (command_response_length)
					memcpy(response, command_response, command_response_length);
				*received = command_response_length;
			}
			break;
		}
		if (stmini_expired(start, timeout_ms)) {
			status = STMINI_ERROR_TIMEOUT;
			break;
		}
	}
	command_busy = false;
	if (status == STMINI_ERROR_TIMEOUT || status == STMINI_ERROR_PROTOCOL)
		stmini_wb_info.error = status;
	return status;
}
stmini_status_t stmini_wb_system_command(uint16_t opcode,
                                         const void* parameters, uint8_t length,
                                         uint8_t* response, size_t capacity,
                                         size_t* received,
                                         uint32_t timeout_ms) {
	return command(true, opcode, parameters, length, response, capacity,
	               received, timeout_ms);
}
stmini_status_t stmini_wb_ble_command(uint16_t opcode, const void* parameters,
                                      uint8_t length, uint8_t* response,
                                      size_t capacity, size_t* received,
                                      uint32_t timeout_ms) {
	return command(false, opcode, parameters, length, response, capacity,
	               received, timeout_ms);
}
