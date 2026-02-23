#pragma once
/**
 * @file wifi_ap.h
 * @brief Start Wi-Fi in Access Point (AP) mode and enable DHCP.
 */

#ifdef __cplusplus
extern "C" {
#endif

/** Callback invoked after AP is enabled and IPv4/DHCP are configured. */
typedef void (*wifi_ap_ready_cb_t)(void);

/**
 * @brief Start the Wi-Fi AP.
 *
 * @param on_ready Callback invoked after AP is ready (IPv4 + DHCP).
 * @return 0 on success, negative errno on failure.
 */
int wifi_ap_start(wifi_ap_ready_cb_t on_ready);

#ifdef __cplusplus
}
#endif
