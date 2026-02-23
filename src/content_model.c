/**
 * @file content_model.c
 * @brief Implement POVHEX upload parsing and model storage.
 */

#include "content_model.h"

#include "app_config.h"

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum {
	/** Limit the number of header tokens scanned for W/H/S fields. */
	POVHEX_HEADER_SCAN_LIMIT = 10,
};

/** Store the currently active model (binary RGB data). */
static uint8_t g_model_active[APP_MODEL_TOTAL_BYTES];

/** Indicate whether @ref g_model_active contains valid data. */
static atomic_t g_model_valid;

/** Protect model copy to avoid tearing while a new model becomes active. */
static K_MUTEX_DEFINE(g_model_mutex);

/** Store the current POVHEX upload (ASCII). */
static char   g_upload_buf[APP_POVHEX_UPLOAD_MAX + 1u];
static size_t g_upload_len;
static int    g_upload_err;

/**
 * @brief Parse an RGB token encoded as six hexadecimal digits (RRGGBB).
 *
 * Clamp each channel to @ref APP_COLOR_MAX.
 */
static int parse_rgb_hex6(const char *tok, uint8_t *r, uint8_t *g, uint8_t *b)
{
	if (!tok || !r || !g || !b) {
		return -EINVAL;
	}

	/* Require exactly 6 hexadecimal characters: RRGGBB. */
	if (strlen(tok) != 6u) {
		return -EINVAL;
	}
	for (size_t i = 0; i < 6u; i++) {
		if (!isxdigit((unsigned char)tok[i])) {
			return -EINVAL;
		}
	}

	char *end = NULL;
	unsigned long v = strtoul(tok, &end, 16);
	if (!end || end != (tok + 6u)) {
		return -EINVAL;
	}

	uint8_t rr = (uint8_t)((v >> 16) & 0xFFu);
	uint8_t gg = (uint8_t)((v >> 8) & 0xFFu);
	uint8_t bb = (uint8_t)((v >> 0) & 0xFFu);

	/* Enforce a global brightness limit (current and thermal constraints). */
	if (rr > APP_COLOR_MAX) {
		rr = APP_COLOR_MAX;
	}
	if (gg > APP_COLOR_MAX) {
		gg = APP_COLOR_MAX;
	}
	if (bb > APP_COLOR_MAX) {
		bb = APP_COLOR_MAX;
	}

	*r = rr;
	*g = gg;
	*b = bb;
	return 0;
}

/**
 * @brief Parse POVHEX text in-place.
 *
 * Tokenize @p text and write binary RGB data to @p out.
 */
static int parse_povhex_inplace(char *text, uint8_t *out, size_t out_len)
{
	if (!text || !out) {
		return -EINVAL;
	}
	if (out_len != APP_MODEL_TOTAL_BYTES) {
		return -EINVAL;
	}

	const char *delim = " \t\r\n";
	char *save = NULL;

	char *tok = strtok_r(text, delim, &save);
	if (!tok) {
		return -EINVAL;
	}

	/* Accept optional UTF-8 BOM (0xEF 0xBB 0xBF). */
	if (strcmp(tok, "POVHEX") != 0) {
		if (strcmp(tok, "\xEF\xBB\xBFPOVHEX") != 0) {
			return -EINVAL;
		}
	}

	/* Header: locate W=..., H=..., S=... in any order. */
	int w = -1;
	int h = -1;
	int s = -1;
	for (int i = 0; i < POVHEX_HEADER_SCAN_LIMIT && (w < 0 || h < 0 || s < 0); i++) {
		tok = strtok_r(NULL, delim, &save);
		if (!tok) {
			return -EMSGSIZE;
		}

		if (tok[0] == 'W' && tok[1] == '=') {
			w = atoi(&tok[2]);
		} else if (tok[0] == 'H' && tok[1] == '=') {
			h = atoi(&tok[2]);
		} else if (tok[0] == 'S' && tok[1] == '=') {
			s = atoi(&tok[2]);
		}
	}

	if (w != (int)APP_MATRIX_W || h != (int)APP_MATRIX_H || s != (int)APP_SLICES_PER_REV) {
		return -EINVAL;
	}

	/* Expect blocks:
	 * S0 + (H*W) tokens, S1 + (H*W) tokens, ... up to S(S-1)
	 */
	size_t out_off = 0;

	tok = strtok_r(NULL, delim, &save);
	for (int slice = 0; slice < s; slice++) {
		if (!tok || tok[0] != 'S') {
			return -EMSGSIZE;
		}

		int idx = atoi(&tok[1]);
		if (idx != slice) {
			return -EINVAL;
		}

		for (int y = 0; y < h; y++) {
			for (int x = 0; x < w; x++) {
				tok = strtok_r(NULL, delim, &save);
				if (!tok) {
					return -EMSGSIZE;
				}

				uint8_t r, g, b;
				int rc = parse_rgb_hex6(tok, &r, &g, &b);
				if (rc) {
					return rc;
				}

				out[out_off++] = r;
				out[out_off++] = g;
				out[out_off++] = b;
			}
		}

		if (slice < (s - 1)) {
			tok = strtok_r(NULL, delim, &save);
		}
	}

	return (out_off == out_len) ? 0 : -EOVERFLOW;
}

void content_model_init(void)
{
	g_upload_len = 0;
	g_upload_err = 0;
	atomic_set(&g_model_valid, 0);
}

void content_model_upload_reset(void)
{
	g_upload_len = 0;
	g_upload_err = 0;
	/* Keep the current active model until a new upload parses successfully. */
}

int content_model_upload_append(const uint8_t *data, size_t len)
{
	if (g_upload_err) {
		return g_upload_err;
	}
	if (!data || len == 0) {
		return 0;
	}

	if (g_upload_len + len > APP_POVHEX_UPLOAD_MAX) {
		g_upload_err = -ENOMEM;
		return g_upload_err;
	}

	memcpy(&g_upload_buf[g_upload_len], data, len);
	g_upload_len += len;
	return 0;
}

int content_model_upload_finalize(void)
{
	if (g_upload_err) {
		return g_upload_err;
	}

	/* Require a NUL terminator for the tokenizer. */
	g_upload_buf[g_upload_len] = '\0';

	/* Parse into a temporary buffer to keep the active model intact on error. */
	static uint8_t tmp[APP_MODEL_TOTAL_BYTES];

	int rc = parse_povhex_inplace(g_upload_buf, tmp, sizeof(tmp));
	if (rc) {
		return rc;
	}

	k_mutex_lock(&g_model_mutex, K_FOREVER);
	memcpy(g_model_active, tmp, sizeof(g_model_active));
	k_mutex_unlock(&g_model_mutex);

	atomic_set(&g_model_valid, 1);
	return 0;
}

bool content_model_is_valid(void)
{
	return atomic_get(&g_model_valid) != 0;
}

int content_model_copy_slice(uint32_t slice_idx, uint8_t *dst_rgb, size_t dst_len)
{
	if (!dst_rgb) {
		return -EINVAL;
	}
	if (dst_len < APP_MODEL_BYTES_PER_SLICE) {
		return -ENOSPC;
	}
	if (slice_idx >= APP_MODEL_SLICES) {
		return -ERANGE;
	}
	if (!content_model_is_valid()) {
		return -ENOENT;
	}

	size_t off = (size_t)slice_idx * (size_t)APP_MODEL_BYTES_PER_SLICE;

	k_mutex_lock(&g_model_mutex, K_FOREVER);
	memcpy(dst_rgb, &g_model_active[off], (size_t)APP_MODEL_BYTES_PER_SLICE);
	k_mutex_unlock(&g_model_mutex);

	return 0;
}

size_t content_model_bytes_received(void)
{
	return g_upload_len;
}
