/**
 * @file wifi_ap.c
 * @brief Implement Wi-Fi AP start-up, IPv4 configuration, and DHCP server.
 */

#include "wifi_ap.h"

#include "app_config.h"

#include <zephyr/logging/log.h>
#include <zephyr/net/dhcpv4_server.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/wifi_mgmt.h>

#include <errno.h>
#include <string.h>

LOG_MODULE_DECLARE(pov_app);

static struct net_if *ap_iface;
static bool ipv4_configured;
static bool dhcp_started;

static struct net_mgmt_event_callback wifi_cb;

static wifi_ap_ready_cb_t ready_cb;
static bool ready_called;

/**
 * @brief Configure a static IPv4 address on the AP interface.
 */
static int setup_ipv4_on_iface(struct net_if *iface)
{
	if (!iface || ipv4_configured) {
		return 0;
	}

	struct in_addr ap_addr, ap_mask, ap_gw;

	if (net_addr_pton(AF_INET, APP_AP_IP_STR, &ap_addr) < 0) {
		LOG_ERR("Invalid AP IP: %s", APP_AP_IP_STR);
		return -EINVAL;
	}
	if (net_addr_pton(AF_INET, APP_AP_MASK_STR, &ap_mask) < 0) {
		LOG_ERR("Invalid netmask: %s", APP_AP_MASK_STR);
		return -EINVAL;
	}
	if (net_addr_pton(AF_INET, APP_AP_GW_STR, &ap_gw) < 0) {
		LOG_ERR("Invalid gateway: %s", APP_AP_GW_STR);
		return -EINVAL;
	}

	struct net_if_addr *ifaddr = net_if_ipv4_addr_add(iface, &ap_addr, NET_ADDR_MANUAL, 0);
	if (!ifaddr) {
		LOG_WRN("IPv4 address add returned NULL (address may already exist)");
	}

	net_if_ipv4_set_netmask_by_addr(iface, &ap_addr, &ap_mask);
	net_if_ipv4_set_gw(iface, &ap_gw);

	ipv4_configured = true;
	LOG_INF("AP IPv4: %s / %s (gw=%s)", APP_AP_IP_STR, APP_AP_MASK_STR, APP_AP_GW_STR);
	return 0;
}

/**
 * @brief Start DHCPv4 server once on the AP interface.
 */
static int start_dhcp_server_once(struct net_if *iface)
{
	if (!iface || dhcp_started) {
		return 0;
	}

	struct net_in_addr pool;
	if (net_addr_pton(AF_INET, APP_DHCP_POOL_STR, &pool) < 0) {
		LOG_ERR("Invalid DHCP pool base: %s", APP_DHCP_POOL_STR);
		return -EINVAL;
	}

	int ret = net_dhcpv4_server_start(iface, &pool);
	if (ret) {
		LOG_ERR("DHCP server start failed: %d", ret);
		return ret;
	}

	dhcp_started = true;
	LOG_INF("DHCP server started (pool base=%s)", APP_DHCP_POOL_STR);
	return 0;
}

/**
 * @brief Handle Wi-Fi management events.
 */
static void wifi_event_handler(struct net_mgmt_event_callback *cb, uint64_t mgmt_event,
			       struct net_if *iface)
{
	ARG_UNUSED(cb);

	struct net_if *i = iface ? iface : ap_iface;

	if (mgmt_event == NET_EVENT_WIFI_AP_ENABLE_RESULT) {
		LOG_INF("AP enabled");

		if (i) {
			(void)net_if_up(i);
			(void)setup_ipv4_on_iface(i);
			(void)start_dhcp_server_once(i);

			/* Invoke the ready callback once (e.g., start the HTTP server). */
			if (ready_cb && !ready_called) {
				ready_called = true;
				ready_cb();
			}
		}
		return;
	}

	/* Ignore STA connect/disconnect events; they do not affect AP operation. */
}

/**
 * @brief Enable AP mode on the given interface.
 */
static int wifi_ap_enable(struct net_if *iface)
{
	if (!iface) {
		return -EINVAL;
	}

	struct wifi_connect_req_params ap_cfg;
	memset(&ap_cfg, 0, sizeof(ap_cfg));

	ap_cfg.ssid = (const uint8_t *)APP_AP_SSID;
	ap_cfg.ssid_length = strlen(APP_AP_SSID);
	ap_cfg.channel = APP_AP_CHANNEL;

#if APP_AP_USE_PSK
	ap_cfg.security = WIFI_SECURITY_TYPE_PSK;
	ap_cfg.psk = (const uint8_t *)APP_AP_PSK;
	ap_cfg.psk_length = strlen(APP_AP_PSK);
#else
	ap_cfg.security = WIFI_SECURITY_TYPE_NONE;
	ap_cfg.psk = NULL;
	ap_cfg.psk_length = 0;
#endif

	int ret = net_mgmt(NET_REQUEST_WIFI_AP_ENABLE, iface, &ap_cfg, sizeof(ap_cfg));
	if (ret) {
		LOG_ERR("NET_REQUEST_WIFI_AP_ENABLE failed: %d", ret);
		return ret;
	}

	LOG_INF("AP start requested. SSID: %s", APP_AP_SSID);
	return 0;
}

int wifi_ap_start(wifi_ap_ready_cb_t on_ready)
{
	ready_cb = on_ready;

	ap_iface = net_if_get_wifi_sap();
	if (!ap_iface) {
		LOG_ERR("net_if_get_wifi_sap() returned NULL");
		return -ENODEV;
	}

	(void)net_if_up(ap_iface);

	uint64_t events = NET_EVENT_WIFI_AP_ENABLE_RESULT;

	net_mgmt_init_event_callback(&wifi_cb, wifi_event_handler, events);
	net_mgmt_add_event_callback(&wifi_cb);

	return wifi_ap_enable(ap_iface);
}
