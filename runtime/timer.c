#include <embac/runtime/timer.h>
#include <limits.h>

#include "critical.h"

static bool valid(const embac_timer_queue_t* queue) {
	return queue && queue->_self == queue;
}

static void unlink_timer(embac_timer_queue_t* queue, embac_timer_t* target) {
	embac_timer_t** link = &queue->_head;
	while (*link) {
		if (*link == target) {
			*link = target->_next;
			target->_next = NULL;
			target->_active = false;
			return;
		}
		link = &(*link)->_next;
	}
}

embac_status_t embac_timer_queue_init(embac_timer_queue_t* queue,
                                      embac_loop_t* loop) {
	if (!queue)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	*queue = (embac_timer_queue_t){._self = queue, ._loop = loop};
	return EMBAC_OK;
}

static embac_status_t start_timer(embac_timer_queue_t* queue,
                                  embac_timer_t* timer, uint32_t delay_ms,
                                  bool periodic, embac_timer_fn fn,
                                  void* user) {
	if (!valid(queue))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (!timer || !fn || delay_ms > (uint32_t)INT32_MAX ||
	    (periodic && delay_ms == 0u))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	uint32_t now = embac_time_now_ms();
	uint32_t key = embac_rt_enter_critical();
	if (timer->_active)
		unlink_timer(queue, timer);
	*timer = (embac_timer_t){._next = queue->_head,
	                         ._fn = fn,
	                         ._user = user,
	                         ._deadline_ms = now + delay_ms,
	                         ._period_ms = delay_ms,
	                         ._active = true,
	                         ._periodic = periodic};
	queue->_head = timer;
	embac_rt_exit_critical(key);
	return EMBAC_OK;
}

embac_status_t embac_timer_start_oneshot(embac_timer_queue_t* queue,
                                         embac_timer_t* timer,
                                         uint32_t delay_ms, embac_timer_fn fn,
                                         void* user) {
	return start_timer(queue, timer, delay_ms, false, fn, user);
}

embac_status_t embac_timer_start_periodic(embac_timer_queue_t* queue,
                                          embac_timer_t* timer,
                                          uint32_t period_ms, embac_timer_fn fn,
                                          void* user) {
	return start_timer(queue, timer, period_ms, true, fn, user);
}

embac_status_t embac_timer_cancel(embac_timer_queue_t* queue,
                                  embac_timer_t* timer) {
	if (!valid(queue))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (!timer)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	uint32_t key = embac_rt_enter_critical();
	unlink_timer(queue, timer);
	embac_rt_exit_critical(key);
	return EMBAC_OK;
}

uint32_t embac_timer_queue_poll(embac_timer_queue_t* queue) {
	if (!valid(queue))
		return UINT32_MAX;
	uint32_t now = embac_time_now_ms();
	uint32_t next_wait = UINT32_MAX;

	/* Scan and fire expired timers safely (callback may cancel/rearm). */
	for (;;) {
		uint32_t key = embac_rt_enter_critical();
		embac_timer_t* due = NULL;
		for (embac_timer_t* t = queue->_head; t; t = t->_next) {
			if ((int32_t)(now - t->_deadline_ms) >= 0) {
				due = t;
				break;
			}
		}
		if (!due) {
			embac_rt_exit_critical(key);
			break;
		}
		embac_timer_fn fn = due->_fn;
		void* user = due->_user;
		if (due->_periodic) {
			due->_deadline_ms += due->_period_ms;
		} else {
			unlink_timer(queue, due);
		}
		embac_loop_t* loop = queue->_loop;
		embac_rt_exit_critical(key);
		if (loop)
			(void)embac_loop_post(loop, fn, user);
		else
			fn(user);
	}

	uint32_t key = embac_rt_enter_critical();
	for (embac_timer_t* t = queue->_head; t; t = t->_next) {
		uint32_t remaining = t->_deadline_ms - now;
		if (remaining < next_wait)
			next_wait = remaining;
	}
	embac_rt_exit_critical(key);
	return next_wait;
}
