/**
 * @file main.c
 * @brief Provide the application entry point and module initialization.
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "app_state.h"
#include "content_model.h"
#include "http_server_app.h"
#include "led_matrix.h"
#include "pov.h"
#include "wifi_ap.h"

LOG_MODULE_REGISTER(pov_app, LOG_LEVEL_INF);

/**
 * @brief Start the HTTP server after the access point becomes ready.
 */
static void on_ap_ready_start_http(void)
{
	(void)http_server_app_start();
}

int main(void)
{
	LOG_INF("Boot: POV + Wi-Fi AP + HTTP + REST");

	app_state_init();
	(void)led_matrix_init();
	content_model_init();
	(void)wifi_ap_start(on_ap_ready_start_http);
	(void)pov_start();

	while (1) {
		k_sleep(K_SECONDS(1));
	}

	return 0;
}
