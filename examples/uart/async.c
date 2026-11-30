/* C11 peripheral example; compile against the selected stmini device.
 * Shared foreground/callback operations for interrupt and DMA modes. */
#include "common.h"

/* Avoid a library lock in an ISR. This example requires lock-free atomic bool.
 */
_Static_assert(ATOMIC_BOOL_LOCK_FREE == 2,
               "ISR publication needs lock-free bool");

void example_uart_async_prepare(example_uart_async_t* context) {
	atomic_init(&context->tx.done, false);
	atomic_init(&context->rx.done, false);
	context->tx.pending = false;
	context->rx.pending = false;
	context->initialized = false;
}

/* Runs in the driver's completion context, normally an ISR. Cancellation may
 * call it from abort(). Do not block, rearm, log, or release drivers here. */
static void example_uart_complete(void* user, stmini_status_t status,
                                  size_t transferred) {
	example_uart_completion_t* completion = user;
	completion->result.status = status;
	completion->result.transferred = transferred;
	atomic_store_explicit(&completion->done, true, memory_order_release);
}

static stmini_status_t example_uart_prepare_transfer(
    example_uart_completion_t* completion) {
	if (completion->pending) {
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	atomic_store_explicit(&completion->done, false, memory_order_relaxed);
	completion->pending = true;
	return STMINI_OK;
}

stmini_status_t example_uart_start_write(example_uart_async_t* context,
                                         const uint8_t* data, size_t length) {
	if (!context->initialized || data == NULL || length == 0u) {
		return STMINI_ERROR_INVALID_CONFIGURATION;
	}
	stmini_status_t status = example_uart_prepare_transfer(&context->tx);
	if (status != STMINI_OK) {
		return status;
	}

	status = stmini_uart_write_async(&context->uart, data, length,
	                                 example_uart_complete, &context->tx);
	if (status != STMINI_OK) {
		/* A rejected start borrows no buffer and schedules no callback. */
		context->tx.pending = false;
	}
	return status;
}

stmini_status_t example_uart_start_read(example_uart_async_t* context,
                                        uint8_t* data, size_t length) {
	if (!context->initialized || data == NULL || length == 0u) {
		return STMINI_ERROR_INVALID_CONFIGURATION;
	}
	stmini_status_t status = example_uart_prepare_transfer(&context->rx);
	if (status != STMINI_OK) {
		return status;
	}

	status = stmini_uart_read_async(&context->uart, data, length,
	                                example_uart_complete, &context->rx);
	if (status != STMINI_OK) {
		context->rx.pending = false;
	}
	return status;
}

static bool example_uart_take_result(example_uart_completion_t* completion,
                                     example_uart_result_t* result) {
	if (!completion->pending ||
	    !atomic_load_explicit(&completion->done, memory_order_acquire)) {
		return false;
	}
	*result = completion->result;
	completion->pending = false;
	return true;
}

bool example_uart_take_tx_result(example_uart_async_t* context,
                                 example_uart_result_t* result) {
	return example_uart_take_result(&context->tx, result);
}

bool example_uart_take_rx_result(example_uart_async_t* context,
                                 example_uart_result_t* result) {
	return example_uart_take_result(&context->rx, result);
}

void example_uart_irq(example_uart_async_t* context) {
	stmini_uart_on_irq(&context->uart);
}

stmini_status_t example_uart_async_close(example_uart_async_t* context,
                                         uint32_t abort_timeout_ms) {
	if (!context->initialized) {
		return STMINI_OK;
	}

	/* A successful abort is a buffer/callback quiescence boundary. */
	stmini_status_t status = stmini_uart_abort(&context->uart,
	                                           abort_timeout_ms);
	if (status != STMINI_OK) {
		return status;
	}
	status = stmini_uart_deinit(&context->uart);
	if (status == STMINI_OK) {
		context->initialized = false;
	}
	return status;
}
