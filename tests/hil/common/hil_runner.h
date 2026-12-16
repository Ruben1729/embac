/* Freestanding on-target Hardware-in-the-Loop (HIL) test runner.
 * Publishes results into g_embac_hil_report (inspectable via SWD/J-Link/GDB)
 * and captures tokenized binary embac_log frames for host decoding. */
#ifndef EMBAC_HIL_RUNNER_H
#define EMBAC_HIL_RUNNER_H

#include <embac/runtime/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EMBAC_HIL_MAGIC 0x4548494Cu /* 'EHIL' */
#define EMBAC_HIL_MAX_TESTS 32u

typedef enum {
	EMBAC_HIL_RUNNING = 0,
	EMBAC_HIL_REBOOTING_FOR_PANIC = 1,
	EMBAC_HIL_PASSED = 2,
	EMBAC_HIL_FAILED = 3,
	EMBAC_HIL_REBOOTING_FOR_WDT = 4
} embac_hil_status_t;

typedef struct {
	uint32_t magic;
	uint32_t status;
	uint32_t total;
	uint32_t passed;
	uint32_t failed;
	uint32_t pass_mask;
	uint32_t fail_mask;
	uint32_t first_fail_test;
	uint32_t first_fail_code;
} embac_hil_report_t;

extern volatile embac_hil_report_t g_embac_hil_report;

void embac_hil_begin(embac_log_t* log);
void embac_hil_record(uint32_t test_id, bool ok, uint32_t fail_code);
void embac_hil_finish(void);
const uint8_t* embac_hil_log_bytes(size_t* out_length);

#endif
