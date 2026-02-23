#pragma once
/**
 * @file app_state.h
 * @brief Provide access to runtime parameters shared across modules.
 *
 * Store parameters that are modified by the HTTP API and consumed by the POV
 * rendering thread.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the application state.
 */
void app_state_init(void);

/**
 * @brief Get the slice period.
 *
 * @return Slice period in microseconds.
 */
uint32_t app_state_get_slice_period_us(void);

/**
 * @brief Set the slice period.
 *
 * Clamp the value to the range defined in app_config.h.
 *
 * @param us Slice period in microseconds.
 */
void app_state_set_slice_period_us(uint32_t us);

/**
 * @brief Clamp a slice period to the allowed range.
 *
 * @param us Input value in microseconds.
 * @return Clamped value in microseconds.
 */
uint32_t app_state_clamp_slice_period_us(uint32_t us);

/**
 * @brief Get the diagnostic marker enable flag.
 *
 * @return True to render the marker, false to render the uploaded model.
 */
bool app_state_get_marker_enabled(void);

/**
 * @brief Set the diagnostic marker enable flag.
 *
 * @param enabled True to render the marker, false to render the uploaded model.
 */
void app_state_set_marker_enabled(bool enabled);

#ifdef __cplusplus
}
#endif
