#pragma once
/**
 * @file content_model.h
 * @brief Store and parse a POV model uploaded over HTTP.
 *
 * Accept a text-based format (POVHEX) on @c /api/model and convert it into a
 * binary RGB buffer in RAM.
 *
 * The rendering thread requests individual slices and pushes them to the LED
 * matrix without additional parsing.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the model storage.
 */
void content_model_init(void);

/**
 * @name Upload API
 * @{ */

/**
 * @brief Reset the upload state.
 */
void content_model_upload_reset(void);

/**
 * @brief Append an HTTP request body chunk.
 *
 * @param data Pointer to data.
 * @param len  Number of bytes.
 * @return 0 on success, negative errno on failure.
 */
int content_model_upload_append(const uint8_t *data, size_t len);

/**
 * @brief Finalize upload and activate the parsed model.
 *
 * @return 0 on success, negative errno on failure.
 */
int content_model_upload_finalize(void);
/** @} */

/**
 * @brief Check whether an active model is available.
 */
bool content_model_is_valid(void);

/**
 * @brief Copy one slice into an RGB byte buffer.
 *
 * @param slice_idx Slice index (0 .. APP_MODEL_SLICES-1).
 * @param dst_rgb   Destination buffer.
 * @param dst_len   Destination buffer size.
 * @return 0 on success, negative errno on failure.
 */
int content_model_copy_slice(uint32_t slice_idx, uint8_t *dst_rgb, size_t dst_len);

/**
 * @brief Get the number of bytes received for the current/last upload.
 */
size_t content_model_bytes_received(void);

#ifdef __cplusplus
}
#endif
