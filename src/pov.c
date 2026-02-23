/**
 * @file pov.c
 * @brief Implement the POV render loop.
 *
 * Render either:
 * - a diagnostic marker (controlled by /api/marker), or
 * - an uploaded model (POVHEX parsed by content_model.c).
 *
 * Timing is controlled by /api/speed as a slice period in microseconds.
 */

#include "pov.h"

#include "app_config.h"
#include "app_state.h"
#include "content_model.h"
#include "led_matrix.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <stdint.h>

LOG_MODULE_DECLARE(pov_app);

BUILD_ASSERT(APP_SLICES_PER_REV == 12u,
	     "Require APP_SLICES_PER_REV = 12");

/*
 * Diagnostic marker geometry.
 *
 * Use a 2x2 block close to the matrix center.
 * The marker is enabled via /api/marker.
 */
#define MARKER_X0 2u
#define MARKER_Y0 4u
#define MARKER_W  2u
#define MARKER_H  2u

/*
 * Use two slices for the marker to make it easier to lock onto a stable angle
 * while tuning the slice period.
 */
#define MARKER_SLICES 2u

/*
 * Use non-saturated colors to reduce peak current and to increase tolerance to
 * power supply variations.
 */
#define COLOR_MARKER_R 100u
#define COLOR_MARKER_G 0u
#define COLOR_MARKER_B 0u

#define COLOR_MODEL_R_MAX APP_COLOR_MAX
#define COLOR_MODEL_G_MAX APP_COLOR_MAX
#define COLOR_MODEL_B_MAX APP_COLOR_MAX

enum {
	/* Provide time for WS2812 reset/latch after power-up. */
	POV_STARTUP_QUIET_TIME_MS = 50u,

	/*
	 * Reduce slice jitter while yielding CPU time to Wi-Fi/HTTP.
	 * Use a sleep for the bulk of the remaining time and busy-wait at the end.
	 */
	POV_TIMING_GUARD_US = 500u,
	POV_SLEEP_MARGIN_US = 500u,

	/* Yield time used when the render loop misses the target deadline. */
	POV_OVERRUN_YIELD_US = 200u,
};

/**
 * @brief Render a 2x2 marker for two consecutive slices.
 */
static void render_marker_4px(uint32_t slice)
{
	led_matrix_clear();

	/* Illuminate the marker only on the first two slices of the revolution. */
	if (slice < MARKER_SLICES) {
		for (uint8_t y = 0; y < MARKER_H; y++) {
			for (uint8_t x = 0; x < MARKER_W; x++) {
				led_matrix_set_xy((uint8_t)(MARKER_X0 + x), (uint8_t)(MARKER_Y0 + y),
						  COLOR_MARKER_R, COLOR_MARKER_G, COLOR_MARKER_B);
			}
		}
	}
}

/**
 * @brief Render one slice from the uploaded model.
 *
 * Expect the model slice buffer to contain RGB bytes in row-major order
 * (Y-major, then X).
 */
static void render_model_slice(uint32_t slice)
{
	static uint8_t slice_buf[APP_MODEL_BYTES_PER_SLICE];

	if (!content_model_is_valid()) {
		led_matrix_clear();
		return;
	}

	int rc = content_model_copy_slice(slice, slice_buf, sizeof(slice_buf));
	if (rc) {
		led_matrix_clear();
		return;
	}

	led_matrix_clear();

	size_t i = 0;
	for (uint8_t y = 0; y < APP_MATRIX_H; y++) {
		for (uint8_t x = 0; x < APP_MATRIX_W; x++) {
			uint8_t r = slice_buf[i++];
			uint8_t g = slice_buf[i++];
			uint8_t b = slice_buf[i++];

			/* Enforce per-channel maximum for safety. */
			if (r > COLOR_MODEL_R_MAX) {
				r = COLOR_MODEL_R_MAX;
			}
			if (g > COLOR_MODEL_G_MAX) {
				g = COLOR_MODEL_G_MAX;
			}
			if (b > COLOR_MODEL_B_MAX) {
				b = COLOR_MODEL_B_MAX;
			}

			led_matrix_set_xy(x, y, r, g, b);
		}
	}
}

/* =====================================================================
 * POV thread
 * ===================================================================== */

#define POV_THREAD_STACK 4096
#define POV_THREAD_PRIO  10

static K_THREAD_STACK_DEFINE(pov_stack, POV_THREAD_STACK);
static struct k_thread pov_thread_data;
static bool pov_started;

static void pov_thread(void *a, void *b, void *c)
{
	ARG_UNUSED(a);
	ARG_UNUSED(b);
	ARG_UNUSED(c);

	k_msleep(POV_STARTUP_QUIET_TIME_MS);

	if (!led_matrix_is_ready()) {
		LOG_ERR("LED matrix is not ready; stop POV thread");
		return;
	}

	LOG_INF("POV thread started: slice_us=%u slices=%u marker=%u model_valid=%u",
		(unsigned)app_state_get_slice_period_us(),
		(unsigned)APP_SLICES_PER_REV,
		(unsigned)(app_state_get_marker_enabled() ? 1u : 0u),
		(unsigned)(content_model_is_valid() ? 1u : 0u));

	uint32_t slice = 0;

	while (1) {
		uint32_t t0 = k_cycle_get_32();

		if (app_state_get_marker_enabled()) {
			render_marker_4px(slice);
		} else {
			render_model_slice(slice);
		}

		int rc = led_matrix_show();
		if (rc) {
			LOG_ERR("led_matrix_show() failed: %d", rc);
			k_msleep(100);
			continue;
		}

		slice = (slice + 1u) % APP_SLICES_PER_REV;

		uint32_t target_us = app_state_get_slice_period_us();
		uint32_t dt_cycles = k_cycle_get_32() - t0;
		uint32_t used_us = k_cyc_to_us_floor32(dt_cycles);

		if (used_us < target_us) {
			uint32_t rem_us = target_us - used_us;

			if (rem_us > (POV_TIMING_GUARD_US + POV_SLEEP_MARGIN_US)) {
				k_usleep(rem_us - POV_TIMING_GUARD_US);
				k_busy_wait(POV_TIMING_GUARD_US);
			} else {
				k_busy_wait(rem_us);
			}
		} else {
			k_usleep(POV_OVERRUN_YIELD_US);
		}
	}
}

int pov_start(void)
{
	if (pov_started) {
		return 0;
	}

	k_thread_create(&pov_thread_data,
			pov_stack, K_THREAD_STACK_SIZEOF(pov_stack),
			pov_thread,
			NULL, NULL, NULL,
			POV_THREAD_PRIO, 0, K_NO_WAIT);

	(void)k_thread_name_set(&pov_thread_data, "pov");
	pov_started = true;
	return 0;
}
