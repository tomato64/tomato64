/*
 * Tomato GUI
 * Copyright (C) 2006-2010 Jonathan Zarate
 * http://www.polarcloud.com/tomato/
 *
 * For use with Tomato Firmware only.
 * No part of this file may be used without permission.
 *
 * Fixes/updates (C) 2018 - 2025 pedro
 * https://freshtomato.org/
 *
 */

/* TOMATO64-REMOVE-BEGIN */
//	<% nvram("router_name,wan_domain,wan_hostname,wan_dns,lan_hwaddr,lan_proto,lan_ipaddr,dhcpd_startip,dhcpd_endip,lan_netmask,wl_security_mode,wl_crypto,wl_mode,wl_wds_enable,wl_hwaddr,wl_net_mode,wl_radio,wl_channel,lan_gateway,wl_ssid,wl_closed,wl_nband,t_model_name,t_features,lan_ifname,lan_ifnames,wan_ifnames,tomatoanon_enable,tomatoanon_answer,lan_desc,wan_ppp_get_ip,wan_pptp_dhcp,wan_pptp_server_ip,wan_ipaddr_buf,wan_gateway,wan_gateway_get,wan_get_domain,wan_hwaddr,wan_ipaddr,wan_netmask,wan_proto,wan_run_mtu,wan_sta,mwan_num,wan_modem_type,wan_hilink_ip,wan_status_script,mwan_cktime,wan_weight,wan_ck_pause,dnscrypt_proxy,dnscrypt_priority,stubby_proxy,stubby_priority,eth_desc,ctrld_proxy,ctrld_priority"); %>
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
//	<% nvram("router_name,bond_list,wan_ifnameX,wan_domain,wan_hostname,wan_dns,lan_hwaddr,lan_proto,lan_ipaddr,dhcpd_startip,dhcpd_endip,lan_netmask,wl_security_mode,wl_crypto,wl_mode,wl_wds_enable,wl_hwaddr,wl_net_mode,wl_radio,wl_channel,lan_gateway,wl_ssid,wl_closed,wl_nband,t_model_name,t_features,lan_ifname,lan_ifnames,wan_ifnames,tomatoanon_enable,tomatoanon_answer,lan_desc,wan_ppp_get_ip,wan_pptp_dhcp,wan_pptp_server_ip,wan_ipaddr_buf,wan_gateway,wan_gateway_get,wan_get_domain,wan_hwaddr,wan_ipaddr,wan_netmask,wan_proto,wan_run_mtu,wan_sta,mwan_num,wan_modem_type,wan_hilink_ip,wan_status_script,mwan_cktime,wan_weight,wan_ck_pause,dnscrypt_proxy,dnscrypt_priority,stubby_proxy,stubby_priority,lan_invert,port0_label,port1_label,port2_label,port3_label,port4_label,port5_label,port6_label,port7_label,port8_label,port9_label,ctrld_proxy,ctrld_priority"); %>
/* TOMATO64-END */
//	<% nvstat(); %>
//	<% etherstates(); %>
//	<% anonupdate(); %>
//	<% sysinfo(); %>
//	<% wlstats(1); %>
/* TOMATO64-BEGIN */
//	<% wlinfo(); %>
/* TOMATO64-END */

stats = { };
stats.time = '<% time(); %>';
stats.wanlease = [<% dhcpc_time(); %>];
stats.wanuptime = [<% link_uptime(); %>];
stats.wanup = [<% wanup(); %>];
stats.dns = [<% dns(); %>];
stats.wanstatus = [<% wanstatus(); %>];
