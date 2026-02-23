/**
 * @file api.c
 * @brief Implement REST endpoints exposed by the embedded HTTP server.
 *
 * To expose a small, text-based control interface:
 * - @c /api/speed  (GET/POST)  To read or set the slice period in microseconds.
 * - @c /api/marker (GET/POST)  To enable or disable a diagnostic marker (0/1).
 * - @c /api/model  (GET/POST)  To upload a POVHEX model and activate it.
 *
 * To use Zephyr's HTTP server "dynamic resource" callback API:
 * - To receive request bodies in multiple chunks.
 * - To defer sending the response until @ref HTTP_SERVER_DATA_FINAL is reported.
 */

#include "api.h"

#include "app_state.h"
#include "content_model.h"

#include <zephyr/logging/log.h>
#include <zephyr/net/http/server.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

LOG_MODULE_DECLARE(pov_app);

enum {
	/** To limit ASCII payload size accepted by @c /api/speed (including NUL). */
	API_SPEED_RX_MAX  = 32,
	/** To limit ASCII payload size accepted by @c /api/marker (including NUL). */
	API_MARKER_RX_MAX = 16,

	/** To size a small numeric response buffer (u32 + newline + NUL). */
	API_U32_TX_MAX = 12,

	/** To size the @c /api/model status response buffer. */
	API_MODEL_STATUS_TX_MAX = 96,
};

/**
 * @brief To set a plain-text HTTP response.
 *
 * @param resp     Response context.
 * @param status   HTTP status code.
 * @param body     Pointer to body data (to remain valid until sent).
 * @param body_len Body length in bytes.
 */
static void http_set_text_response(struct http_response_ctx *resp, uint16_t status,
				  const char *body, size_t body_len)
{
	resp->status = status;
	resp->body = body;
	resp->body_len = body_len;
	resp->final_chunk = true;
}

/**
 * @brief To parse an unsigned 32-bit integer from an ASCII buffer.
 *
 * To accept optional whitespace and an optional trailing newline.
 *
 * @param s   Input buffer.
 * @param out Output value.
 * @return true on success, false on parse error.
 */
static bool parse_u32(const char *s, uint32_t *out)
{
	if ((s == NULL) || (out == NULL)) {
		return false;
	}

	/* To skip leading whitespace. */
	while ((*s != '\0') && isspace((unsigned char)*s)) {
		++s;
	}

	if ((*s == '\0') || (*s == '-')) {
		return false;
	}

	errno = 0;
	char *end = NULL;
	unsigned long v = strtoul(s, &end, 10);

	if ((errno != 0) || (end == s) || (v > (unsigned long)UINT32_MAX)) {
		return false;
	}

	/* To skip trailing whitespace. */
	while ((end != NULL) && (*end != '\0') && isspace((unsigned char)*end)) {
		++end;
	}

	if ((end != NULL) && (*end != '\0')) {
		return false;
	}

	*out = (uint32_t)v;
	return true;
}

/* =======================================================================
 * /api/speed
 * ======================================================================= */

static char speed_rx_buf[API_SPEED_RX_MAX];
static size_t speed_rx_len;
static bool speed_rx_overflow;

static int api_speed_handler(struct http_client_ctx *client,
			     enum http_data_status status,
			     const struct http_request_ctx *request_ctx,
			     struct http_response_ctx *response_ctx,
			     void *user_data)
{
	ARG_UNUSED(user_data);

	if (status == HTTP_SERVER_DATA_ABORTED) {
		speed_rx_len = 0;
		speed_rx_overflow = false;
		return 0;
	}

	if (client->method == HTTP_GET) {
		static char tx[API_U32_TX_MAX];

		uint32_t v = app_state_get_slice_period_us();
		int n = snprintk(tx, sizeof(tx), "%u\n", (unsigned)v);

		http_set_text_response(response_ctx, 200, tx, (size_t)MAX(n, 0));
		return 0;
	}

	if (client->method == HTTP_POST) {
		/* To collect the request body as ASCII. */
		if ((request_ctx != NULL) && (request_ctx->data_len != 0u)) {
			size_t free_space = (API_SPEED_RX_MAX - 1u) - speed_rx_len;
			size_t copy_len = MIN(request_ctx->data_len, free_space);

			memcpy(&speed_rx_buf[speed_rx_len], request_ctx->data, copy_len);
			speed_rx_len += copy_len;
			speed_rx_buf[speed_rx_len] = '\0';

			if (copy_len < request_ctx->data_len) {
				speed_rx_overflow = true;
			}
		}

		/* To wait until the final chunk arrives. */
		if (status != HTTP_SERVER_DATA_FINAL) {
			response_ctx->final_chunk = false;
			return 0;
		}

		if (speed_rx_overflow) {
			static const char msg[] = "Payload Too Large\n";
			speed_rx_len = 0;
			speed_rx_overflow = false;
			http_set_text_response(response_ctx, 413, msg, sizeof(msg) - 1u);
			return 0;
		}

		uint32_t new_us = 0;
		bool ok = parse_u32(speed_rx_buf, &new_us);

		speed_rx_len = 0;
		speed_rx_overflow = false;

		if (!ok) {
			static const char msg[] = "Invalid number\n";
			http_set_text_response(response_ctx, 400, msg, sizeof(msg) - 1u);
			return 0;
		}

		app_state_set_slice_period_us(new_us);
		new_us = app_state_get_slice_period_us();

		static char tx[API_U32_TX_MAX];
		int n = snprintk(tx, sizeof(tx), "%u\n", (unsigned)new_us);

		http_set_text_response(response_ctx, 200, tx, (size_t)MAX(n, 0));
		return 0;
	}

	static const char mna[] = "Method Not Allowed\n";
	http_set_text_response(response_ctx, 405, mna, sizeof(mna) - 1u);
	return 0;
}

struct http_resource_detail_dynamic api_speed_detail = {
	.common = {
		.type = HTTP_RESOURCE_TYPE_DYNAMIC,
		.bitmask_of_supported_http_methods = BIT(HTTP_GET) | BIT(HTTP_POST),
	},
	.cb = api_speed_handler,
	.user_data = NULL,
};

/* =======================================================================
 * /api/marker
 * ======================================================================= */

static char marker_rx_buf[API_MARKER_RX_MAX];
static size_t marker_rx_len;
static bool marker_rx_overflow;

static int api_marker_handler(struct http_client_ctx *client,
			      enum http_data_status status,
			      const struct http_request_ctx *request_ctx,
			      struct http_response_ctx *response_ctx,
			      void *user_data)
{
	ARG_UNUSED(user_data);

	if (status == HTTP_SERVER_DATA_ABORTED) {
		marker_rx_len = 0;
		marker_rx_overflow = false;
		return 0;
	}

	if (client->method == HTTP_GET) {
		static char tx[API_U32_TX_MAX];

		bool enabled = app_state_get_marker_enabled();
		int n = snprintk(tx, sizeof(tx), "%u\n", enabled ? 1u : 0u);

		http_set_text_response(response_ctx, 200, tx, (size_t)MAX(n, 0));
		return 0;
	}

	if (client->method == HTTP_POST) {
		if ((request_ctx != NULL) && (request_ctx->data_len != 0u)) {
			size_t free_space = (API_MARKER_RX_MAX - 1u) - marker_rx_len;
			size_t copy_len = MIN(request_ctx->data_len, free_space);

			memcpy(&marker_rx_buf[marker_rx_len], request_ctx->data, copy_len);
			marker_rx_len += copy_len;
			marker_rx_buf[marker_rx_len] = '\0';

			if (copy_len < request_ctx->data_len) {
				marker_rx_overflow = true;
			}
		}

		if (status != HTTP_SERVER_DATA_FINAL) {
			response_ctx->final_chunk = false;
			return 0;
		}

		if (marker_rx_overflow) {
			static const char msg[] = "Payload Too Large\n";
			marker_rx_len = 0;
			marker_rx_overflow = false;
			http_set_text_response(response_ctx, 413, msg, sizeof(msg) - 1u);
			return 0;
		}

		uint32_t v = 0;
		bool ok = parse_u32(marker_rx_buf, &v);

		marker_rx_len = 0;
		marker_rx_overflow = false;

		if (!ok || (v > 1u)) {
			static const char msg[] = "Expected 0 or 1\n";
			http_set_text_response(response_ctx, 400, msg, sizeof(msg) - 1u);
			return 0;
		}

		app_state_set_marker_enabled(v != 0u);
		bool enabled = app_state_get_marker_enabled();

		static char tx[API_U32_TX_MAX];
		int n = snprintk(tx, sizeof(tx), "%u\n", enabled ? 1u : 0u);

		http_set_text_response(response_ctx, 200, tx, (size_t)MAX(n, 0));
		return 0;
	}

	static const char mna[] = "Method Not Allowed\n";
	http_set_text_response(response_ctx, 405, mna, sizeof(mna) - 1u);
	return 0;
}

struct http_resource_detail_dynamic api_marker_detail = {
	.common = {
		.type = HTTP_RESOURCE_TYPE_DYNAMIC,
		.bitmask_of_supported_http_methods = BIT(HTTP_GET) | BIT(HTTP_POST),
	},
	.cb = api_marker_handler,
	.user_data = NULL,
};

/* =======================================================================
 * /api/model
 * ======================================================================= */

static bool model_upload_active;
static int model_upload_err;

static int api_model_handler(struct http_client_ctx *client,
			     enum http_data_status status,
			     const struct http_request_ctx *request_ctx,
			     struct http_response_ctx *response_ctx,
			     void *user_data)
{
	ARG_UNUSED(user_data);

	if (status == HTTP_SERVER_DATA_ABORTED) {
		model_upload_active = false;
		model_upload_err = 0;
		content_model_upload_reset();
		return 0;
	}

	if (client->method == HTTP_GET) {
		static char tx[API_MODEL_STATUS_TX_MAX];

		const bool valid = content_model_is_valid();
		const size_t bytes = content_model_bytes_received();

		int n = snprintk(tx, sizeof(tx), "valid=%u bytes=%u\n",
				valid ? 1u : 0u, (unsigned)bytes);

		http_set_text_response(response_ctx, 200, tx, (size_t)MAX(n, 0));
		return 0;
	}

	if (client->method == HTTP_POST) {
		/* To reset upload state on the first received chunk. */
		if (!model_upload_active) {
			content_model_upload_reset();
			model_upload_active = true;
			model_upload_err = 0;
		}

		if ((request_ctx != NULL) && (request_ctx->data_len != 0u) && (model_upload_err == 0)) {
			int rc = content_model_upload_append((const uint8_t *)request_ctx->data,
							     (size_t)request_ctx->data_len);
			if (rc) {
				model_upload_err = rc;
			}
		}

		if (status != HTTP_SERVER_DATA_FINAL) {
			response_ctx->final_chunk = false;
			return 0;
		}

		/* To finalize after receiving the final chunk. */
		int rc = model_upload_err;
		model_upload_active = false;
		model_upload_err = 0;

		if (rc == 0) {
			if (content_model_bytes_received() == 0u) {
				static const char msg[] = "Missing body\n";
				http_set_text_response(response_ctx, 400, msg, sizeof(msg) - 1u);
				return 0;
			}
			rc = content_model_upload_finalize();
		}

		if (rc) {
			LOG_ERR("model upload failed: %d", rc);

			if (rc == -ENOMEM) {
				static const char msg[] = "Payload Too Large\n";
				http_set_text_response(response_ctx, 413, msg, sizeof(msg) - 1u);
				return 0;
			}

			static const char msg[] = "Parse failed\n";
			http_set_text_response(response_ctx, 400, msg, sizeof(msg) - 1u);
			return 0;
		}

		/* To switch to model rendering after a successful upload. */
		app_state_set_marker_enabled(false);

		static const char ok[] = "OK\n";
		http_set_text_response(response_ctx, 200, ok, sizeof(ok) - 1u);
		return 0;
	}

	static const char mna[] = "Method Not Allowed\n";
	http_set_text_response(response_ctx, 405, mna, sizeof(mna) - 1u);
	return 0;
}

struct http_resource_detail_dynamic api_model_detail = {
	.common = {
		.type = HTTP_RESOURCE_TYPE_DYNAMIC,
		.bitmask_of_supported_http_methods = BIT(HTTP_GET) | BIT(HTTP_POST),
	},
	.cb = api_model_handler,
	.user_data = NULL,
};