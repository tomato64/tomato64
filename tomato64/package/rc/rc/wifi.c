/*
 *
 * Copyright (C) 2024 Lance Fredrickson
 * lancethepants@gmail.com
 *
*/


#include "rc.h"

void start_wifi(void)
{
	eval("start_wifi.sh");
}

void reload_wifi(void)
{
	/* Regenerate config and reload via ubus, or fall back to full restart if daemons not running */
	eval("start_wifi.sh", "reload");
}

void stop_wifi(void)
{
	killall_tk_period_wait("relayd", 50);
	killall_tk_period_wait("netifd", 50);
	killall_tk_period_wait("hostapd_cli", 50);
	killall_tk_period_wait("hostapd", 50);
	killall_tk_period_wait("wpa_supplicant", 50);
	killall_tk_period_wait("ubusd", 50);

	eval("rm", "-rf", "/etc/config");
}

/* Wireless Ethernet Bridge: relayd routes between the client interface and the LAN,
 * so the client interface needs its own rules. Without them connections started from
 * the main network are dropped, both to the LAN and to the router's web page and SSH.
 */
static void wifi_bridge_rules(void (*rule)(_tf_ipt_write table_writer, const char *ifname, const char *lan), _tf_ipt_write table_writer)
{
	char key[48], ifname[IFNAMSIZ];
	const char *lan;
	int phy, i, ifaces;

	for (phy = 0; phy < 4; phy++) {
		snprintf(key, sizeof(key), "wifi_phy%d_ifaces", phy);
		ifaces = nvram_get_int(key);

		for (i = 0; i < ifaces && i < 16; i++) {
			snprintf(key, sizeof(key), "wifi_phy%diface%d_enable", phy, i);
			if (!nvram_get_int(key))
				continue;

			snprintf(key, sizeof(key), "wifi_phy%diface%d_mode", phy, i);
			if (!nvram_match(key, "bridge"))
				continue;

			snprintf(key, sizeof(key), "wifi_phy%diface%d_network", phy, i);
			lan = nvram_safe_get(key);
			if (strncmp(lan, "br", 2) != 0)
				continue;

			/* same name as get_ifname() in start_wifi.sh */
			snprintf(key, sizeof(key), "wifi_phy%diface%d_ifname", phy, i);
			strlcpy(ifname, nvram_safe_get(key), sizeof(ifname));
			if (!*ifname)
				snprintf(ifname, sizeof(ifname), "phy%d-sta%d", phy, i);

			rule(table_writer, ifname, lan);
		}
	}
}

static void forward_rule(_tf_ipt_write table_writer, const char *ifname, const char *lan)
{
	table_writer("-A FORWARD -i %s -o %s -j ACCEPT\n", ifname, lan);
}

static void input_rule(_tf_ipt_write table_writer, const char *ifname, const char *lan)
{
	if (nvram_get_int("http_enable"))
		table_writer("-A INPUT -i %s -p tcp --dport %s -j ACCEPT\n", ifname, nvram_safe_get("http_lanport"));
	if (nvram_get_int("https_enable"))
		table_writer("-A INPUT -i %s -p tcp --dport %s -j ACCEPT\n", ifname, nvram_safe_get("https_lanport"));

	table_writer("-A INPUT -i %s -p tcp --dport %s -j ACCEPT\n", ifname, nvram_safe_get("sshd_port"));
}

void wifi_bridge_forward(_tf_ipt_write table_writer)
{
	wifi_bridge_rules(forward_rule, table_writer);
}

void wifi_bridge_input(_tf_ipt_write table_writer)
{
	wifi_bridge_rules(input_rule, table_writer);
}
