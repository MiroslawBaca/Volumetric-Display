#pragma once
/**
 * @file led_matrix.h
 * @brief Provide a WS2812 matrix abstraction with XY addressing.
 *
 * Hide WS2812/SPI driver details and physical wiring order behind a compact API.
 * Use a consistent coordinate system:
 * - X: 0 .. (APP_MATRIX_W - 1)
 * - Y: 0 .. (APP_MATRIX_H - 1), top-to-bottom
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the LED matrix driver.
 *
 * @return 0 on success, negative errno on failure.
 */
int led_matrix_init(void);

/**
 * @brief Check whether the underlying LED strip device is ready.
 */
bool led_matrix_is_ready(void);

/**
 * @brief Clear the internal pixel buffer.
 */
void led_matrix_clear(void);

/**
 * @brief Set a pixel in the internal buffer using XY coordinates.
 *
 * @param x X coordinate.
 * @param y Y coordinate.
 * @param r Red channel (0..255).
 * @param g Green channel (0..255).
 * @param b Blue channel (0..255).
 */
void led_matrix_set_xy(uint8_t x, uint8_t y, uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief Push the internal pixel buffer to the WS2812 chain.
 *
 * @return 0 on success, negative errno on failure.
 */
int led_matrix_show(void);

#ifdef __cplusplus
}
#endif
