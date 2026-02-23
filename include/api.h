#pragma once
/**
 * @file api.h
 * @brief Declare HTTP resource descriptors for the REST API.
 *
 * Expose Zephyr HTTP server dynamic resources implemented in api.c.
 *
 * Endpoints:
 * - @c /api/speed  (GET/POST)  Configure the slice period in microseconds.
 * - @c /api/marker (GET/POST)  Enable or disable the diagnostic marker (0/1).
 * - @c /api/model  (GET/POST)  Upload POVHEX model data.
 */

#include <zephyr/net/http/server.h>

#ifdef __cplusplus
extern "C" {
#endif

/** HTTP resource descriptor for @c /api/speed. */
extern struct http_resource_detail_dynamic api_speed_detail;

/** HTTP resource descriptor for @c /api/marker. */
extern struct http_resource_detail_dynamic api_marker_detail;

/** HTTP resource descriptor for @c /api/model. */
extern struct http_resource_detail_dynamic api_model_detail;

#ifdef __cplusplus
}
#endif
