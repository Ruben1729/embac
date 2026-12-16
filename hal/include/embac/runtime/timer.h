/* Intrusive zero-heap software timers built on embac_time_now_ms(). */
#ifndef EMBAC_RUNTIME_TIMER_H
#define EMBAC_RUNTIME_TIMER_H

#include <embac/hal/time.h>
#include <embac/runtime/loop.h>

typedef void (*embac_timer_fn)(void* user);

typedef struct embac_timer {
	struct embac_timer* _next;
	embac_timer_fn _fn;
	void* _user;
	uint32_t _deadline_ms, _period_ms;
	bool _active, _periodic;
} embac_timer_t;

typedef struct {
	const void* _self;
	embac_loop_t* _loop;
	embac_timer_t* _head;
} embac_timer_queue_t;

/* loop is optional: if non-NULL, expired timers post to loop; otherwise their
 * callbacks run directly inside embac_timer_queue_poll(). */
embac_status_t embac_timer_queue_init(embac_timer_queue_t* queue,
                                      embac_loop_t* loop);
embac_status_t embac_timer_start_oneshot(embac_timer_queue_t* queue,
                                         embac_timer_t* timer,
                                         uint32_t delay_ms, embac_timer_fn fn,
                                         void* user);
embac_status_t embac_timer_start_periodic(embac_timer_queue_t* queue,
                                          embac_timer_t* timer,
                                          uint32_t period_ms, embac_timer_fn fn,
                                          void* user);
embac_status_t embac_timer_cancel(embac_timer_queue_t* queue,
                                  embac_timer_t* timer);
/* Fires all expired timers and returns milliseconds until the next deadline,
 * or UINT32_MAX if no timers are active. */
uint32_t embac_timer_queue_poll(embac_timer_queue_t* queue);

#endif
