/**
 * @file led_matrix.c
 * @brief Implement WS2812 matrix buffering and XY-to-strip mapping.
 */

#include "led_matrix.h"

#include "app_config.h"

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <errno.h>
#include <string.h>

LOG_MODULE_DECLARE(pov_app);

/* Devicetree chosen node: zephyr,led-strip */
#define STRIP_NODE DT_CHOSEN(zephyr_led_strip)
BUILD_ASSERT(DT_NODE_HAS_STATUS(STRIP_NODE, okay),
	     "Require devicetree chosen node: zephyr,led-strip");

#define STRIP_LEN DT_PROP(STRIP_NODE, chain_length)
BUILD_ASSERT(APP_LED_COUNT == STRIP_LEN, "Require APP_LED_COUNT to match chain-length");

static const struct device *const strip = DEVICE_DT_GET(STRIP_NODE);
static struct led_rgb pixels[STRIP_LEN];

/*
 * Map XY coordinates to WS2812 strip index.
 *
 * Current wiring configuration:
 * - no serpentine routing
 * - no axis flips
 * - row-major order (Y-major, then X)
 */
static inline size_t xy_to_index(uint8_t x, uint8_t y)
{
	return ((size_t)y * APP_MATRIX_W) + (size_t)x;
}

int led_matrix_init(void)
{
	if (!device_is_ready(strip)) {
		LOG_ERR("LED strip device is not ready");
		return -ENODEV;
	}

	led_matrix_clear();
	(void)led_matrix_show();
	return 0;
}

bool led_matrix_is_ready(void)
{
	return device_is_ready(strip);
}

void led_matrix_clear(void)
{
	memset(pixels, 0, sizeof(pixels));
}

void led_matrix_set_xy(uint8_t x, uint8_t y, uint8_t r, uint8_t g, uint8_t b)
{
	if (x >= APP_MATRIX_W || y >= APP_MATRIX_H) {
		/* Validate coordinates and drop out-of-range writes to protect the buffer. */
		LOG_WRN("set_xy out of range: x=%u y=%u (W=%u H=%u)",
			(unsigned)x, (unsigned)y,
			(unsigned)APP_MATRIX_W, (unsigned)APP_MATRIX_H);
		return;
	}

	size_t i = xy_to_index(x, y);
	pixels[i].r = r;
	pixels[i].g = g;
	pixels[i].b = b;
}

int led_matrix_show(void)
{
	if (!device_is_ready(strip)) {
		return -ENODEV;
	}

	/*
	 * Keep the WS2812 waveform continuous during transmission.
	 *
	 * When networking is enabled, preemption during SPI output can create gaps
	 * that WS2812 interprets as a reset or as malformed symbols. Locking the
	 * scheduler for the duration of the transfer prevents visible artifacts.
	 */
	k_sched_lock();
	int rc = led_strip_update_rgb(strip, pixels, STRIP_LEN);
	k_sched_unlock();

	return rc;
}
