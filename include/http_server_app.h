#pragma once
/**
 * @file http_server_app.h
 * @brief Start the Zephyr HTTP server and register application resources.
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Start the HTTP server.
 *
 * @return 0 on success, negative errno on failure.
 */
int http_server_app_start(void);

#ifdef __cplusplus
}
#endif
