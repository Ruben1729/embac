/* Cooperative zero-heap event loop / work queue.
 * ISRs post lightweight callbacks into a caller-owned power-of-two ring buffer;
 * foreground code drains them in order and optionally enters low-power idle. */
#ifndef EMBAC_RUNTIME_LOOP_H
#define EMBAC_RUNTIME_LOOP_H

#include <embac/hal/types.h>

typedef void (*embac_loop_fn)(void* user);

typedef struct {
	embac_loop_fn fn;
	void* user;
} embac_loop_item_t;

typedef struct {
	const void* _self;
	embac_loop_item_t* _items;
	size_t _capacity, _mask;
	volatile size_t _head, _tail;
	embac_loop_fn _idle;
	void* _idle_user;
	uint32_t _dropped;
} embac_loop_t;

embac_status_t embac_loop_init(embac_loop_t* loop, embac_loop_item_t* storage,
                               size_t capacity, embac_loop_fn idle,
                               void* idle_user);
/* ISR-safe when called with external interrupt masking or single-producer
 * discipline. Returns EMBAC_ERROR_OVERFLOW if the ring is full. */
embac_status_t embac_loop_post(embac_loop_t* loop, embac_loop_fn fn,
                               void* user);
bool embac_loop_step(embac_loop_t* loop);
size_t embac_loop_drain(embac_loop_t* loop);
size_t embac_loop_run_once(embac_loop_t* loop);
size_t embac_loop_pending(const embac_loop_t* loop);
uint32_t embac_loop_dropped(const embac_loop_t* loop);

#endif
