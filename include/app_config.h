#pragma once
/**
 * @file app_config.h
 * @brief Define build-time configuration for the volumetric POV application.
 *
 * Keep compile-time parameters in one header to improve traceability and to
 * avoid hard-coded literals scattered across modules.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @name Wi-Fi access point configuration
 * @{ */
#define APP_AP_SSID        "POV_AP"

/** Enable WPA2-PSK for the AP (0 = open network, 1 = WPA2-PSK). */
#define APP_AP_USE_PSK     0
#if APP_AP_USE_PSK
#define APP_AP_PSK         "12345678"
#endif

/** IPv4 address assigned to the AP interface. */
#define APP_AP_IP_STR      "192.168.1.1"

/** IPv4 netmask assigned to the AP interface. */
#define APP_AP_MASK_STR    "255.255.255.0"

/** IPv4 gateway assigned to the AP interface. */
#define APP_AP_GW_STR      "192.168.1.1"

/** Base address for the DHCP pool (the server assigns consecutive addresses). */
#define APP_DHCP_POOL_STR  "192.168.1.10"

/** Wi-Fi channel for the AP. */
#define APP_AP_CHANNEL     6u
/** @} */

/**
 * @name HTTP server configuration
 * @{ */
#define APP_HTTP_PORT      80
#define APP_HTTP_HOST      "0.0.0.0"

/** HTTP paths served by the firmware. */
#define APP_HTTP_PATH_ROOT        "/"
#define APP_HTTP_PATH_INDEX       "/index.html"
#define APP_HTTP_PATH_API_SPEED   "/api/speed"
#define APP_HTTP_PATH_API_MARKER  "/api/marker"
#define APP_HTTP_PATH_API_MODEL   "/api/model"
/** @} */

/**
 * @name LED matrix geometry
 *
 * Define the physical matrix dimensions.
 * The coordinate system used by the firmware is:
 * - X axis: left-to-right (0 .. W-1)
 * - Y axis: top-to-bottom (0 .. H-1)
 *
 * Hide any serpentine wiring or other indexing quirks inside led_matrix.c.
 * @{ */
#define APP_MATRIX_W       6u
#define APP_MATRIX_H       10u
#define APP_LED_COUNT      (APP_MATRIX_W * APP_MATRIX_H)
/** @} */

/**
 * @name POV timing
 * @{ */

/** Number of slices per full revolution. */
#define APP_SLICES_PER_REV 12u

/** Default slice period in microseconds (µs per slice). */
#define APP_SLICE_US_DEFAULT 3750u

/** Minimum allowed slice period accepted by the API. */
#define APP_SLICE_US_MIN     2000u

/** Maximum allowed slice period accepted by the API. */
#define APP_SLICE_US_MAX     30000u

/** Enable the diagnostic marker by default after boot (0/1). */
#define APP_MARKER_DEFAULT_ENABLED 1u
/** @} */

/**
 * @name Color constraints
 * @{ */

/** Clamp per-channel intensity to this maximum value (0..255). */
#define APP_COLOR_MAX          100u
/** @} */

/**
 * @name Model upload format
 *
 * Use POVHEX format for HTTP upload:
 * - Header: POVHEX W=<W> H=<H> S=<S>
 * - Data: blocks S0..S(S-1), each containing H*W tokens in RRGGBB hex format
 *
 * Parse the uploaded text into a compact binary buffer in RAM:
 * RGB bytes for each LED, ordered as (y-major, then x), for every slice.
 * @{ */
#define APP_MODEL_SLICES           APP_SLICES_PER_REV
#define APP_MODEL_BYTES_PER_LED    3u
#define APP_MODEL_BYTES_PER_SLICE  (APP_LED_COUNT * APP_MODEL_BYTES_PER_LED)
#define APP_MODEL_TOTAL_BYTES      (APP_MODEL_SLICES * APP_MODEL_BYTES_PER_SLICE)

/* 
 * Upper bound for POVHEX upload size (16 KiB).
 * Large enough for the full model including formatting overhead,
 * but small enough to keep RAM usage bounded and predictable.
 */
#define APP_POVHEX_UPLOAD_MAX      16384u
/** @} */

#ifdef __cplusplus
}
#endif
