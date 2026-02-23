/**
 * @file http_server_app.c
 * @brief Implement HTTP server startup and resource registration.
 */

#include "http_server_app.h"

#include "api.h"
#include "app_config.h"

#include <zephyr/logging/log.h>
#include <zephyr/net/http/server.h>
#include <zephyr/net/http/service.h>
#include <zephyr/sys/util.h>

LOG_MODULE_DECLARE(pov_app);

static uint16_t http_port = APP_HTTP_PORT;
static bool http_started;

/*
 * Define the HTTP service instance.
 * Keep the service identifier aligned with the iterable section name:
 * http_resource_desc_<service_id>
 */
HTTP_SERVICE_DEFINE(pov_service, APP_HTTP_HOST, &http_port, 1, 10, NULL, NULL, NULL);

/* =====================================================================
 * Static page (gzip)
 * ===================================================================== */

static const uint8_t index_html_gz[] = {
#include "index.html.gz.inc"
};

static struct http_resource_detail_static index_html_detail = {
	.common = {
		.type = HTTP_RESOURCE_TYPE_STATIC,
		.bitmask_of_supported_http_methods = BIT(HTTP_GET),
		.content_encoding = "gzip",
	},
	.static_data = index_html_gz,
	.static_data_len = sizeof(index_html_gz),
};

HTTP_RESOURCE_DEFINE(index_html_root, pov_service, APP_HTTP_PATH_ROOT,  &index_html_detail);
HTTP_RESOURCE_DEFINE(index_html_file, pov_service, APP_HTTP_PATH_INDEX, &index_html_detail);

/* =====================================================================
 * REST resources (handlers in api.c)
 * ===================================================================== */

HTTP_RESOURCE_DEFINE(api_speed_res,  pov_service, APP_HTTP_PATH_API_SPEED,  &api_speed_detail);
HTTP_RESOURCE_DEFINE(api_marker_res, pov_service, APP_HTTP_PATH_API_MARKER, &api_marker_detail);
HTTP_RESOURCE_DEFINE(api_model_res,  pov_service, APP_HTTP_PATH_API_MODEL,  &api_model_detail);

int http_server_app_start(void)
{
	if (http_started) {
		return 0;
	}

	int ret = http_server_start();
	if (ret) {
		LOG_ERR("http_server_start() failed: %d", ret);
		return ret;
	}

	http_started = true;
	LOG_INF("HTTP server started on port %u", http_port);
	LOG_INF("Open: http://%s/", APP_AP_IP_STR);

	return 0;
}
