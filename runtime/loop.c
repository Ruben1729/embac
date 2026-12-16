#include <embac/runtime/loop.h>

#include "critical.h"

static bool valid(const embac_loop_t* loop) {
	return loop && loop->_self == loop && loop->_items && loop->_capacity;
}

embac_status_t embac_loop_init(embac_loop_t* loop, embac_loop_item_t* storage,
                               size_t capacity, embac_loop_fn idle,
                               void* idle_user) {
	if (!loop || !storage || capacity == 0u || (capacity & (capacity - 1u)))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	*loop = (embac_loop_t){._self = loop,
	                       ._items = storage,
	                       ._capacity = capacity,
	                       ._mask = capacity - 1u,
	                       ._idle = idle,
	                       ._idle_user = idle_user};
	return EMBAC_OK;
}

embac_status_t embac_loop_post(embac_loop_t* loop, embac_loop_fn fn,
                               void* user) {
	if (!valid(loop))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (!fn)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	uint32_t key = embac_rt_enter_critical();
	if ((size_t)(loop->_tail - loop->_head) >= loop->_capacity) {
		++loop->_dropped;
		embac_rt_exit_critical(key);
		return EMBAC_ERROR_OVERFLOW;
	}
	loop->_items[loop->_tail & loop->_mask] =
	    (embac_loop_item_t){.fn = fn, .user = user};
	loop->_tail = loop->_tail + 1u;
	embac_rt_exit_critical(key);
	return EMBAC_OK;
}

bool embac_loop_step(embac_loop_t* loop) {
	if (!valid(loop))
		return false;
	uint32_t key = embac_rt_enter_critical();
	if (loop->_head == loop->_tail) {
		embac_rt_exit_critical(key);
		return false;
	}
	embac_loop_item_t item = loop->_items[loop->_head & loop->_mask];
	loop->_head = loop->_head + 1u;
	embac_rt_exit_critical(key);
	item.fn(item.user);
	return true;
}

size_t embac_loop_drain(embac_loop_t* loop) {
	size_t count = 0u;
	while (embac_loop_step(loop))
		++count;
	return count;
}

size_t embac_loop_run_once(embac_loop_t* loop) {
	if (!valid(loop))
		return 0u;
	size_t ran = embac_loop_drain(loop);
	if (ran == 0u && loop->_idle)
		loop->_idle(loop->_idle_user);
	return ran;
}

size_t embac_loop_pending(const embac_loop_t* loop) {
	if (!valid(loop))
		return 0u;
	uint32_t key = embac_rt_enter_critical();
	size_t n = (size_t)(loop->_tail - loop->_head);
	embac_rt_exit_critical(key);
	return n;
}

uint32_t embac_loop_dropped(const embac_loop_t* loop) {
	if (!valid(loop))
		return 0u;
	uint32_t key = embac_rt_enter_critical();
	uint32_t dropped = loop->_dropped;
	embac_rt_exit_critical(key);
	return dropped;
}
