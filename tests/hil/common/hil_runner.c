#include "hil_runner.h"

volatile embac_hil_report_t g_embac_hil_report;
static embac_log_t* hil_log;
static uint8_t hil_log_snapshot[512];
static size_t hil_log_snapshot_len;

void embac_hil_begin(embac_log_t* log) {
	hil_log = log;
	hil_log_snapshot_len = 0u;
	g_embac_hil_report.magic = EMBAC_HIL_MAGIC;
	g_embac_hil_report.status = EMBAC_HIL_RUNNING;
	g_embac_hil_report.total = 0u;
	g_embac_hil_report.passed = 0u;
	g_embac_hil_report.failed = 0u;
	g_embac_hil_report.pass_mask = 0u;
	g_embac_hil_report.fail_mask = 0u;
	g_embac_hil_report.first_fail_test = 0u;
	g_embac_hil_report.first_fail_code = 0u;
	if (hil_log)
		EMBAC_LOG0(hil_log, EMBAC_LOG_INFO, "HIL suite start");
}

void embac_hil_record(uint32_t test_id, bool ok, uint32_t fail_code) {
	g_embac_hil_report.total = g_embac_hil_report.total + 1u;
	if (ok) {
		g_embac_hil_report.passed = g_embac_hil_report.passed + 1u;
		if (test_id < 32u)
			g_embac_hil_report.pass_mask |= (1u << test_id);
		if (hil_log)
			EMBAC_LOG1(hil_log, EMBAC_LOG_INFO, "HIL PASS test=%u", test_id);
	} else {
		g_embac_hil_report.failed = g_embac_hil_report.failed + 1u;
		if (test_id < 32u)
			g_embac_hil_report.fail_mask |= (1u << test_id);
		if (g_embac_hil_report.first_fail_code == 0u) {
			g_embac_hil_report.first_fail_test = test_id;
			g_embac_hil_report.first_fail_code = fail_code ? fail_code : 1u;
		}
		if (hil_log)
			EMBAC_LOG2(hil_log, EMBAC_LOG_ERROR, "HIL FAIL test=%u code=%u",
			           test_id, fail_code);
	}
}

void embac_hil_finish(void) {
	g_embac_hil_report.status =
	    g_embac_hil_report.failed == 0u ? EMBAC_HIL_PASSED : EMBAC_HIL_FAILED;
	if (hil_log) {
		EMBAC_LOG2(hil_log, EMBAC_LOG_INFO, "HIL done passed=%u failed=%u",
		           g_embac_hil_report.passed, g_embac_hil_report.failed);
		hil_log_snapshot_len = embac_log_read(hil_log, hil_log_snapshot,
		                                      sizeof(hil_log_snapshot));
	}
}

const uint8_t* embac_hil_log_bytes(size_t* out_length) {
	if (out_length)
		*out_length = hil_log_snapshot_len;
	return hil_log_snapshot;
}
