/**
 * @file app_state.c
 * @brief Implement atomic application state storage.
 */

#include "app_state.h"

#include "app_config.h"

#include <zephyr/sys/atomic.h>

/** Store slice period in microseconds (µs per slice). */
static atomic_t g_slice_period_us = ATOMIC_INIT(APP_SLICE_US_DEFAULT);

/** Store diagnostic marker enable flag (0/1). */
static atomic_t g_marker_enabled = ATOMIC_INIT(APP_MARKER_DEFAULT_ENABLED);

void app_state_init(void)
{
	atomic_set(&g_slice_period_us, (atomic_val_t)APP_SLICE_US_DEFAULT);
	atomic_set(&g_marker_enabled, (atomic_val_t)APP_MARKER_DEFAULT_ENABLED);
}

uint32_t app_state_clamp_slice_period_us(uint32_t us)
{
	if (us < APP_SLICE_US_MIN) {
		return APP_SLICE_US_MIN;
	}
	if (us > APP_SLICE_US_MAX) {
		return APP_SLICE_US_MAX;
	}
	return us;
}

uint32_t app_state_get_slice_period_us(void)
{
	return (uint32_t)atomic_get(&g_slice_period_us);
}

void app_state_set_slice_period_us(uint32_t us)
{
	us = app_state_clamp_slice_period_us(us);
	atomic_set(&g_slice_period_us, (atomic_val_t)us);
}

bool app_state_get_marker_enabled(void)
{
	return atomic_get(&g_marker_enabled) != 0;
}

void app_state_set_marker_enabled(bool enabled)
{
	atomic_set(&g_marker_enabled, enabled ? 1 : 0);
}
