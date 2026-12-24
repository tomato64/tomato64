<!DOCTYPE html>
<!--
	Tomato GUI
	Copyright (C) 2006-2010 Jonathan Zarate
	http://www.polarcloud.com/tomato/

	For use with Tomato Firmware only.
	No part of this file may be used without permission.
-->
<html lang="en-GB">
<head>
<meta http-equiv="content-type" content="text/html;charset=utf-8">
<meta name="robots" content="noindex,nofollow">
<title>[<% ident(); %>] Advanced: DHCP / DNS / TFTP</title>
<link rel="stylesheet" type="text/css" href="tomato.css?r=@GIT_HASH@">
<% css(); %>
<script src="isup.jsx?_http_id=<% nv(http_id); %>"></script>
<script src="tomato.js?r=@GIT_HASH@"></script>

<script>

//	<% nvram("dnsmasq_q,ipv6_service,ipv6_radvd,ipv6_dhcpd,ipv6_lease_time,ipv6_fast_ra,ipv6_dns_lan,dhcpd_dmdns,dhcpd_gwmode,dns_intcpt,dhcpc_minpkt,dnsmasq_custom,dnsmasq_onion_support,dnsmasq_gen_names,dhcpd_lmax,dhcpc_custom,dns_norebind,dns_fwd_local,dns_priv_override,dns_block_dotq,dhcpd_ostatic,dnsmasq_debug,dnsmasq_edns_size,dnssec_enable,dnssec_method,dnscrypt_proxy,dnscrypt_priority,dnscrypt_port,dnscrypt_resolver,dnscrypt_log,dnscrypt_manual,dnscrypt_update,dnscrypt_provider_name,dnscrypt_provider_key,dnscrypt_resolver_address,dnscrypt_ephemeral_keys,stubby_proxy,stubby_priority,stubby_log,stubby_force_tls13,stubby_port,stubby_custom,ctrld_proxy,ctrld_priority,ctrld_port,ctrld_protocol,ctrld_endpoint,ctrld_bootstrap_ip,ctrld_ip_stack,ctrld_log,ctrld_filelog,wan_wins,mdns_enable,mdns_reflector,lan_ifname,dnsmasq_tftp,dnsmasq_tftp_path,dnsmasq_pxelan,dnsmasq_safe,wan_addget,wan_proto"); %>

var cprefix = 'advanced_dhcpdns';
var height = 0;
var waitforme = 0;

/* STUBBY-BEGIN */
var up_servers_arr = [<% stubby_presets("dot"); %>];
var st_resolvers_arr = '<% nv("stubby_resolvers"); %>';
var MAX_UPSTREAM_SERVERS = 8;

function active_resolvers(ip, port, domain, pinset) {
	if (st_resolvers_arr.length) {
		var s = st_resolvers_arr.split('<');
		for (var j = 0; j < s.length; ++j) {
			if (!s[j].length)
				continue;
			var row = s[j].split('>');
			if (row.length == 4 && ip == row[0] && port == row[1] && domain == row[2] && pinset == row[3])
				return 1;
		}
	}
	return 0;
}
/* STUBBY-END */
/* DNSCRYPT-BEGIN */
var up_dnscrypt_arr = [<% dnscrypt_presets("dot"); %>];
var dnscryptPublished = +'<% dnscrypt_presets("published"); %>';
/* DNSCRYPT-END */
/* CTRLD-BEGIN */
/* Preset value: protocol:endpoint. DoT/DoQ endpoints are hostnames, not URLs */
var ctrld_presets = [
	['doh:https://1.1.1.1/dns-query', 'Cloudflare (DoH)'],
	['dot:one.one.one.one', 'Cloudflare (DoT)'],
	['doh:https://dns.google/dns-query', 'Google (DoH)'],
	['dot:dns.google', 'Google (DoT)'],
	['doh:https://dns.quad9.net/dns-query', 'Quad9 (DoH)'],
	['doh3:https://dns.quad9.net/dns-query', 'Quad9 (DoH3)'],
	['dot:dns.quad9.net', 'Quad9 (DoT)'],
	['doq:dns.quad9.net', 'Quad9 (DoQ)'],
	['doh:https://freedns.controld.com/p0', 'Control D Unfiltered (DoH)'],
	['doh3:https://freedns.controld.com/p0', 'Control D Unfiltered (DoH3)'],
	['dot:p0.freedns.controld.com', 'Control D Unfiltered (DoT)'],
	['doq:p0.freedns.controld.com', 'Control D Unfiltered (DoQ)'],
	['doh:https://unfiltered.adguard-dns.com/dns-query', 'AdGuard Unfiltered (DoH)'],
	['dot:unfiltered.adguard-dns.com', 'AdGuard Unfiltered (DoT)'],
	['doq:unfiltered.adguard-dns.com', 'AdGuard Unfiltered (DoQ)'],
	['custom', 'Custom']
];
var ctrld_preset = 'custom';
for (var ci = 0; ci < ctrld_presets.length - 1; ++ci)
	if (nvram.ctrld_protocol+':'+nvram.ctrld_endpoint == ctrld_presets[ci][0]) {
		ctrld_preset = ctrld_presets[ci][0];
		break;
	}
/* CTRLD-END */

if ((isNaN(nvram.dhcpd_lmax)) || ((nvram.dhcpd_lmax *= 1) < 1))
	nvram.dhcpd_lmax = 255;

function resizeTxt() {
	this.style.height = 'auto';
	this.style.height = (this.scrollHeight < height ? height : this.scrollHeight)+'px';
}

function mayClose(event) {
	if (waitforme != 0) {
		event.preventDefault();
		event.returnValue = '';
	}
}

function verifyFields(focused, quiet) {
	var vis = { }, v, a, b, c, i;

	var activePriority = -1;
/* DNSCRYPT-BEGIN */
	var dnscrypt_on = E('_f_dnscrypt_proxy').checked;
	if (activePriority < 0 && dnscrypt_on)
		activePriority = +E('_dnscrypt_priority').value;
/* DNSCRYPT-END */
/* STUBBY-BEGIN */
	var stubby_on = E('_f_stubby_proxy').checked;
	if (activePriority < 0 && stubby_on)
		activePriority = +E('_stubby_priority').value;
/* STUBBY-END */
/* CTRLD-BEGIN */
	var ctrld_on = E('_f_ctrld_proxy').checked;
	if (activePriority < 0 && ctrld_on)
		activePriority = +E('_ctrld_priority').value;
/* CTRLD-END */
/* DNSCRYPT-BEGIN */
	E('_f_dnscrypt_proxy').disabled = activePriority >= 0 && !dnscrypt_on;
/* DNSCRYPT-END */
/* STUBBY-BEGIN */
	E('_f_stubby_proxy').disabled = activePriority >= 0 && !stubby_on;
/* STUBBY-END */
/* CTRLD-BEGIN */
	E('_f_ctrld_proxy').disabled = activePriority >= 0 && !ctrld_on;
/* CTRLD-END */
/* DNSCRYPT-BEGIN */
	v = E('_f_dnscrypt_proxy').checked;
	vis._dnscrypt_priority = v;
	vis._dnscrypt_port = v;
	vis._dnscrypt_log = v;
	vis._f_dnscrypt_manual = v;
	vis._f_dnscrypt_ephemeral_keys = v;
	v = E('_f_dnscrypt_proxy').checked && E('_f_dnscrypt_manual').checked;
	vis._dnscrypt_provider_name = v;
	vis._dnscrypt_provider_key = v;
	vis._dnscrypt_resolver_address = v;
	vis._f_dnscrypt_update = vis._dnscrypt_resolver = (E('_f_dnscrypt_proxy').checked && !E('_f_dnscrypt_manual').checked);
	E('dnscrypt-date').style.display = (vis._f_dnscrypt_update && E('_f_dnscrypt_update').checked && dnscryptPublished) ? 'inline' : 'none';
/* DNSCRYPT-END */
/* STUBBY-BEGIN */
	v = E('_f_stubby_proxy').checked;
	vis._stubby_priority = v;
	vis._stubby_log = v;
	vis._stubby_port = v;
	vis._stubby_servers = v && E('_f_stubby_show_hide').checked;
	vis._f_stubby_force_tls13 = v;
	vis._dnssec_enable = v;
	vis._dnssec_method_1 = (v && E('_dnssec_enable').checked);
	vis._dnssec_method_2 = (v && E('_dnssec_enable').checked);
	if (E('_dnssec_method_0') != null)
		if (!E('_dnssec_method_0').checked)
			E('_dnssec_method_0').checked = !v;

	PR(E('_f_stubby_show_hide')).style.display = (v ? 'table-row' : 'none');;
	E('_stubby_custom').disabled = !v;
/* STUBBY-END */
/* CTRLD-BEGIN */
	v = ctrld_on;
	vis._ctrld_preset = v;
	vis._f_ctrld_protocol = v && E('_ctrld_preset').value == 'custom';
	vis._f_ctrld_endpoint = v && E('_ctrld_preset').value == 'custom';
	vis._ctrld_bootstrap_ip = v;
	vis._ctrld_priority = v;
	vis._ctrld_port = v;
	vis._ctrld_ip_stack = v;
	vis._f_ctrld_filelog = v;
	vis._ctrld_log = v && E('_f_ctrld_filelog').checked;
/* CTRLD-END */
/* DNSSEC-BEGIN */
	vis._dnssec_enable = 1;
	vis._dnssec_method_0 = E('_dnssec_enable').checked;
/* DNSSEC-END */
/* MDNS-BEGIN */
	E('_f_mdns_reflector').disabled = !E('_f_mdns_enable').checked;
/* MDNS-END */
/* TFTP-BEGIN */
	v = E('_f_dnsmasq_tftp').checked;
	vis._dnsmasq_tftp_path = v;
	for (i = 0; i <= MAX_BRIDGE_ID; ++i) {
		a = (i == 0 ? '' : i.toString());
		vis['_f_dnsmasq_pxelan'+a] = v;
	}

	if (v && !v_length('_dnsmasq_tftp_path', quiet, 0, 128))
		return 0;
/* TFTP-END */
/* IPV6-BEGIN */
	v = !nvram.ipv6_service == '';
	vis._f_ipv6_dhcpd = v;
	vis._f_ipv6_radvd = v;
	vis._f_ipv6_lease_time = v;
	vis._f_ipv6_fast_ra = v;
	vis._f_dnsmasq_qr = v;
	vis._f_dnsmasq_q6 = v;

	if (nvram.ipv6_service == 'native-pd') /* for case DHCPv6 PD use IPv6 preferred lifetime provided by your ISP/Server and hide lease time option */
		vis._f_ipv6_lease_time = 0;
/* IPV6-END */

	for (i in vis) {
		b = E(i);
		c = vis[i];
		b.disabled = (c != 1);
		PR(b).style.display = (c ? 'table-row' : 'none');
	}

/* TOR-BEGIN */
	a = !E('_f_dhcpd_dmdns').checked;
	if (E('_f_dnsmasq_onion_support').checked) { /* disable/uncheck 'DNS Rebind protection' when onion support is enabled */
		E('_f_dns_norebind').disabled = 1;
		E('_f_dns_norebind').checked = 0;
	}
	else
		E('_f_dns_norebind').disabled = a;

	E('_f_dnsmasq_onion_support').disabled = a;
/* TOR-END */

	for (i = 1; i <= MAXWAN_NUM; i++) {
		v = (i > 1) ? i : '';
		if (nvram['wan'+v+'_proto'] == 'disabled' || activePriority == 2) {
			E('_f_wan'+v+'_addget').disabled = 1;
			E('_f_wan'+v+'_addget').checked = 0;
		}
		else
			E('_f_wan'+v+'_addget').disabled = 0;
	}

/* CTRLD-BEGIN */
	if (ctrld_on) {
		if (!v_port('_ctrld_port', quiet))
			return 0;
		if (E('_ctrld_preset').value == 'custom') {
			var endpoint = E('_f_ctrld_endpoint').value.trim();
			var protocol = E('_f_ctrld_protocol').value;
			if (!endpoint || endpoint.length > 255 || /[\s"\\]/.test(endpoint) || ((protocol == 'doh' || protocol == 'doh3') && endpoint.indexOf('https://') != 0)) {
				if (!quiet) alert('Invalid Control D endpoint');
				return 0;
			}
		}
	}
/* CTRLD-END */
	if (!v_range('_f_dnsmasq_edns_size', quiet, 512, 4096))
		return 0;
	if (!v_length('_dnsmasq_custom', quiet, 0, 4096))
		return 0;
	if (!v_range('_dhcpd_lmax', quiet, 1, 0xFFFF))
		return 0;
/* IPV6-BEGIN */
	if (!v_range('_f_ipv6_lease_time', quiet, 1, 720))
		return 0;

	var enable_ipv6_dns_lan = (E('_f_ipv6_radvd').checked || E('_f_ipv6_dhcpd').checked) ? 1 : 0;

	a = ['_f_ipv6_dns1_lan', '_f_ipv6_dns2_lan']; /* optional IPv6 DNS Server address */
	for (i = a.length - 1; i >= 0; --i) {
		E(a[i]).disabled = !enable_ipv6_dns_lan;
		PR(E(a[i])).style.display = ((enable_ipv6_dns_lan && (!nvram.ipv6_service == '')) ? 'table-row' : 'none');

		if (enable_ipv6_dns_lan && (E(a[i]).value.length > 0) && (!v_ipv6_addr(a[i], quiet)))
			return 0;
	}
/* IPV6-END */
	if (!v_length('_dhcpc_custom', quiet, 0, 256))
		return 0;
/* STUBBY-BEGIN */
	if (!v_length('_stubby_custom', quiet, 0, 4096))
		return 0;

	if (!v_port('_stubby_port', quiet))
		return 0;

	var count = 0, e, s;
	var reg = /^_upstream_active_/;
	var els = document.getElementsByTagName('input');
	var suff = ' in imported upstream servers file';
	for (i = els.length; i--;) {
		if (reg.test(els[i].id) && !els[i].disabled) {
			var id = els[i].id.replace(reg, '');

			if (els[i].checked) /* count checked */
				count++;

			s = E('_upstream_server_'+id).value;
			e = '_upstream_ip_'+id;
			if (!v_ip(e, 1)
/* IPV6-BEGIN */
			                && !v_ipv6_addr(e, 1)
/* IPV6-END */
			) {
				if (!quiet)
					alert('Invalid IP ('+E(e).value+') for '+s+suff);
				return 0;
			}

			e = '_upstream_port_'+id;
			if (E(e).value && !v_port(e, 1)) {
				if (!quiet)
					alert('Invalid port ('+E(e).value+') for '+s+suff);
				return 0;
			}

			e = '_upstream_domain_'+id;
			if (!v_domain(e, 1)) {
				if (!quiet)
					alert('Invalid domain ('+E(e).value+') for '+s+suff);
				return 0;
			}
		}

	}
	if (count > MAX_UPSTREAM_SERVERS) {
		if (focused) {
			if (!quiet)
				alert('Maximum of '+MAX_UPSTREAM_SERVERS+' upstream servers can be used at the same time');

			focused.checked = false;
		}

		return 0;
	}
/* STUBBY-END */
/* TFTP-BEGIN */
	v = E('_f_dnsmasq_tftp').checked;
	if (v) {
		for (i = 0; i <= MAX_BRIDGE_ID; ++i) {
			a = (i == 0 ? '' : i.toString());
			E('_f_dnsmasq_pxelan'+a).disabled = (nvram['lan'+a+'_ifname'].length < 1);
			if (nvram['lan'+a+'_ifname'].length < 1)
				E('_f_dnsmasq_pxelan'+a).checked = 0;
		}
	}
/* TFTP-END */
	for (i = 0; i <= MAX_BRIDGE_ID; ++i) {
		a = (i == 0 ? '' : i.toString());
		E('_f_dhcpd'+a+'_ostatic').disabled = (nvram['lan'+a+'_ifname'].length < 1);
		if (nvram['lan'+a+'_ifname'].length < 1)
			E('_f_dhcpd'+a+'_ostatic').checked = 0;
	}

	/* IP address, blank -> 0.0.0.0 */
	if (!v_dns('_wan_wins', quiet))
		return 0;

	return 1;
}


function addService(fom, service) {
	if (fom._service.value == '*')
		return;

	if (fom._service.value.length)
		fom._service.value += ',';

	fom._service.value += service;
}

function finishSave(fom, retries) {
	/* Wait for the first asynchronous submit to complete. */
	if (form.xhttp) {
		setTimeout(() => finishSave(fom, retries), 500);
		return;
	}

	/* Allow slower routers a little more time to restart dnsmasq. */
	if (!isup.dnsmasq && retries > 0) {
		setTimeout(() => finishSave(fom, retries - 1), 1000);
		return;
	}

	fom.dnsmasq_safe.value = isup.dnsmasq ? 0 : 1;

	/*
	 * dnsmasq has already been restarted successfully by the first submit.
	 * Start a fresh service list so it is not restarted a second time.
	 */
	fom._service.value = '';

	if ((fom.dhcpc_minpkt.value != nvram.dhcpc_minpkt) || (fom.dhcpc_custom.value != nvram.dhcpc_custom)) {
		nvram.dhcpc_minpkt = fom.dhcpc_minpkt.value;
		nvram.dhcpc_custom = fom.dhcpc_custom.value;
		fom._service.value = '*'; /* special case: restart all */
	}
	else if (fom.dnsmasq_safe.value == 1) {
		addService(fom, 'dnsmasq-restart'); /* start dnsmasq if safe mode is set */
	}

	if ((fom.dns_intcpt.value != nvram.dns_intcpt) || (fom.dns_block_dotq.value != nvram.dns_block_dotq)) {
		nvram.dns_intcpt = fom.dns_intcpt.value;
		nvram.dns_block_dotq = fom.dns_block_dotq.value;
		addService(fom, 'firewall-restart'); /* special case: restart FW */
	}

	if (fom.wan_wins.value != nvram.wan_wins) { /* special case: restart vpnservers/pptpd if up */
		nvram.wan_wins = fom.wan_wins.value;
/* OPENVPN-BEGIN */
		for (var i = 1; i <= OVPN_SERVER_COUNT; ++i) {
			if (isup['vpnserver'+i])
				addService(fom, 'vpnserver'+i+'-restart');
		}
/* OPENVPN-END */
/* PPTPD-BEGIN */
		if (isup.pptpd)
			addService(fom, 'pptpd-restart');
/* PPTPD-END */
	}
/* MDNS-BEGIN */
	if ((fom.mdns_enable.value != nvram.mdns_enable) || (fom.mdns_reflector.value != nvram.mdns_reflector)) {
		nvram.mdns_enable = fom.mdns_enable.value;
		nvram.mdns_reflector = fom.mdns_reflector.value;
		if (fom.mdns_enable.value == 1)
			addService(fom, 'mdns-restart'); /* special case: re/start avahi */
		else
			addService(fom, 'mdns-stop'); /* special case: stop avahi */
	}
/* MDNS-END */
	fom.dnsmasq_norestart.value = 0;
	form.submit(fom, 1);

	if (fom.dnsmasq_safe.value == 1)
		alert('Warning! Dnsmasq Custom configuration contains a disruptive syntax error.\nThe Custom configuration is now excluded to allow dnsmasq to operate');

	waitforme = 0; /* now you can leave the page... */
}

function save() {
	if (!verifyFields(null, 0))
		return;

	var fom = E('t_fom');

	fom.dhcpd_dmdns.value = fom._f_dhcpd_dmdns.checked ? 1 : 0;
	fom.dhcpd_gwmode.value = fom._f_dhcpd_gwmode.checked ? 1 : 0;
	fom.dhcpc_minpkt.value = fom._f_dhcpc_minpkt.checked ? 1 : 0;
	for (var i = 0; i <= MAX_BRIDGE_ID; ++i) {
		var p = i ? i : '';
		fom['dhcpd'+p+'_ostatic'].value = fom['_f_dhcpd'+p+'_ostatic'].checked ? 1 : 0;
	}
	fom.dnsmasq_gen_names.value = fom._f_dnsmasq_gen_names.checked ? 1 : 0;
	for (var uidx = 1; uidx <= MAXWAN_NUM; ++uidx) {
		var u = (uidx > 1) ? uidx : '';
		fom['wan'+u+'_addget'].value = fom['_f_wan'+u+'_addget'].checked ? 1 : 0;
	}
	fom.dns_norebind.value = fom._f_dns_norebind.checked ? 1 : 0;
	fom.dns_fwd_local.value = fom._f_dns_fwd_local.checked ? 1 : 0;
	fom.dns_intcpt.value = fom._f_dns_intcpt.checked ? 1 : 0;
	fom.dns_priv_override.value = fom._f_dns_priv_override.checked ? 1 : 0;
	fom.dns_block_dotq.value = fom._f_dns_block_dotq.checked ? 1 : 0;
	fom.dnsmasq_debug.value = fom._f_dnsmasq_debug.checked ? 1 : 0;
	fom.dnsmasq_edns_size.value = fom._f_dnsmasq_edns_size.value;
/* TOR-BEGIN */
	fom.dnsmasq_onion_support.value = fom._f_dnsmasq_onion_support.checked ? 1 : 0;
/* TOR-END */
/* IPV6-BEGIN */
	fom.ipv6_radvd.value = fom._f_ipv6_radvd.checked ? 1 : 0;
	fom.ipv6_dhcpd.value = fom._f_ipv6_dhcpd.checked ? 1 : 0;
	fom.ipv6_fast_ra.value = fom._f_ipv6_fast_ra.checked ? 1 : 0;
	fom.ipv6_lease_time.value = fom._f_ipv6_lease_time.value;
	fom.ipv6_dns_lan.value = (fom._f_ipv6_radvd.checked || fom._f_ipv6_dhcpd.checked) ? joinIPv6Addr([fom._f_ipv6_dns1_lan.value, fom._f_ipv6_dns2_lan.value]) : '';
/* IPV6-END */
	fom.dnsmasq_q.value = 0;
	if (fom.f_dnsmasq_q4.checked)
		fom.dnsmasq_q.value |= 1;
/* IPV6-BEGIN */
	if (fom.f_dnsmasq_q6.checked)
		fom.dnsmasq_q.value |= 2;
	if (fom.f_dnsmasq_qr.checked)
		fom.dnsmasq_q.value |= 4;
/* IPV6-END */
/* STORSEC-BEGIN */
	fom.dnssec_enable.value = fom.f_dnssec_enable.checked ? 1 : 0;
	fom.dnssec_method.value = (
/* STUBBY-BEGIN */
	                           fom._dnssec_method_1.checked ? 1 : 
/* STUBBY-END */
	                           (
/* DNSSEC-BEGIN */
	                           fom._dnssec_method_0.checked ? 0 :
/* DNSSEC-END */
	                           2));
/* STORSEC-END */
/* DNSCRYPT-BEGIN */
	fom.dnscrypt_proxy.value = fom.f_dnscrypt_proxy.checked ? 1 : 0;
	fom.dnscrypt_update.value = fom.f_dnscrypt_update.checked ? 1 : 0;
	fom.dnscrypt_manual.value = fom.f_dnscrypt_manual.checked ? 1 : 0;
	fom.dnscrypt_ephemeral_keys.value = fom.f_dnscrypt_ephemeral_keys.checked ? 1 : 0;
/* DNSCRYPT-END */
/* CTRLD-BEGIN */
	fom.ctrld_proxy.value = fom.f_ctrld_proxy.checked ? 1 : 0;
	fom.ctrld_filelog.value = fom.f_ctrld_filelog.checked ? 1 : 0;
	var selected = fom._ctrld_preset.value;
	if (selected == 'custom') {
		fom.ctrld_protocol.value = fom._f_ctrld_protocol.value;
		fom.ctrld_endpoint.value = fom._f_ctrld_endpoint.value.trim();
	}
	else {
		var sep = selected.indexOf(':');
		fom.ctrld_protocol.value = selected.substring(0, sep);
		fom.ctrld_endpoint.value = selected.substring(sep + 1);
	}
/* CTRLD-END */
/* MDNS-BEGIN */
	fom.mdns_enable.value = fom._f_mdns_enable.checked ? 1 : 0;
	fom.mdns_reflector.value = fom._f_mdns_reflector.checked ? 1 : 0;
/* MDNS-END */
/* STUBBY-BEGIN */
	fom.stubby_proxy.value = fom.f_stubby_proxy.checked ? 1 : 0;
	fom.stubby_force_tls13.value = fom._f_stubby_force_tls13.checked ? 1 : 0;

	var count = 0, stubby_list = '', e;
	var reg = /^_upstream_active_/;
	var els = document.getElementsByTagName('input');

	for (var i = els.length; i--;) {
		if (reg.test(els[i].id) && !els[i].disabled) {
			var id = els[i].id.replace(reg, '');

			if (els[i].checked) {
				if (count > 8) /* max 8 allowed */
					break;

				stubby_list +='<'+E('_upstream_ip_'+id).value+'>';
				e = E('_upstream_port_'+id).value;
				if (e != '853')
					stubby_list += e;

				stubby_list +='>'+E('_upstream_domain_'+id).value+'>'+E('_upstream_pinset_'+id).value;

				count++;
			}
		}
	}
	if (stubby_list.length)
		fom.stubby_resolvers.value = stubby_list;

	fom.stubby_custom.value = fom.stubby_custom.value.trim();
/* STUBBY-END */
/* TFTP-BEGIN */
	fom.dnsmasq_tftp.value = fom._f_dnsmasq_tftp.checked ? 1 : 0;
	for (var i = 0; i <= MAX_BRIDGE_ID; ++i) {
		var p = i ? i : '';
		fom['dnsmasq_pxelan'+p].value = fom['_f_dnsmasq_pxelan'+p].checked ? 1 : 0;
	}
/* TFTP-END */

	/* check configuration of dnsmasq first */
	waitforme = 1; /* prevent user to leave the page */
	fom.dnsmasq_safe.value = 0;
	fom.dnsmasq_norestart.value = 1;
	fom._service.value = 'dnsmasq-restart';
	form.submit(fom, 1);

	/* Check the result after five seconds and retry briefly on slower routers. */
	setTimeout(() => finishSave(fom, 5), 5000);
}

function init() {
	restoreVisibility(cprefix, 'notes');

	var e = E('_dnsmasq_custom');
	height = getComputedStyle(e).height.slice(0, -2);
	e.setAttribute('style', 'height:'+(e.scrollHeight)+'px');
	addEvent(e, 'input', resizeTxt);
	addEvent(window, 'beforeunload', mayClose);

	up.initPage(250, 1);
	eventHandler();
}
</script>
</head>

<body onload="init()">
<form id="t_fom" method="post" action="tomato.cgi">
<table id="container">
<tr><td colspan="2" id="header">
	<div class="title"><a href="/">Tomato64</a></div>
	<div class="version">Version <% version(); %> on <% nv("t_model_name"); %><span class="blinking bl2"><script><% anonupdate(); %> anon_update()</script>&nbsp;</span></div>
</td></tr>
<tr id="body"><td id="navi"><script>navi()</script></td>
<td id="content">
<div id="ident"><% ident(); %> | <script>wikiLink();</script></div>

<!-- / / / -->

<input type="hidden" name="_nextpage" value="advanced-dhcpdns.asp">
<input type="hidden" name="_service">
<input type="hidden" name="dhcpd_dmdns">
<input type="hidden" name="dhcpc_minpkt">
<input type="hidden" name="dhcpd_gwmode">
<script>
	for (var i = 0; i <= MAX_BRIDGE_ID; ++i) {
		var p = i ? i : '';
		W('<input type="hidden" name="dhcpd'+p+'_ostatic">');
	}
	for (var uidx = 1; uidx <= MAXWAN_NUM; ++uidx) {
		var u = (uidx > 1) ? uidx : '';
		W('<input type="hidden" name="wan'+u+'_addget">');
	}
</script>
<input type="hidden" name="dns_norebind">
<input type="hidden" name="dns_fwd_local">
<input type="hidden" name="dns_intcpt">
<input type="hidden" name="dns_priv_override">
<input type="hidden" name="dns_block_dotq">
<!-- IPV6-BEGIN -->
<input type="hidden" name="ipv6_radvd">
<input type="hidden" name="ipv6_dhcpd">
<input type="hidden" name="ipv6_fast_ra">
<input type="hidden" name="ipv6_lease_time">
<input type="hidden" name="ipv6_dns_lan">
<!-- IPV6-END -->
<input type="hidden" name="dnsmasq_q">
<input type="hidden" name="dnsmasq_debug">
<input type="hidden" name="dnsmasq_edns_size">
<input type="hidden" name="dnsmasq_gen_names">
<!-- TOR-BEGIN -->
<input type="hidden" name="dnsmasq_onion_support">
<!-- TOR-END -->
<!-- STORSEC-BEGIN -->
<input type="hidden" name="dnssec_enable">
<input type="hidden" name="dnssec_method">
<!-- STORSEC-END -->
<!-- DNSCRYPT-BEGIN -->
<input type="hidden" name="dnscrypt_proxy">
<input type="hidden" name="dnscrypt_manual">
<input type="hidden" name="dnscrypt_update">
<input type="hidden" name="dnscrypt_ephemeral_keys">
<!-- DNSCRYPT-END -->
<!-- STUBBY-BEGIN -->
<input type="hidden" name="stubby_proxy">
<input type="hidden" name="stubby_resolvers">
<input type="hidden" name="stubby_force_tls13">
<!-- STUBBY-END -->
<!-- CTRLD-BEGIN -->
<input type="hidden" name="ctrld_proxy">
<input type="hidden" name="ctrld_filelog">
<input type="hidden" name="ctrld_protocol">
<input type="hidden" name="ctrld_endpoint">
<!-- CTRLD-END -->
<!-- MDNS-BEGIN -->
<input type="hidden" name="mdns_enable">
<input type="hidden" name="mdns_reflector">
<!-- MDNS-END -->
<!-- TFTP-BEGIN -->
<input type="hidden" name="dnsmasq_tftp">
<script>
	for (var i = 0; i <= MAX_BRIDGE_ID; ++i) {
		var p = i ? i : '';
		W('<input type="hidden" name="dnsmasq_pxelan'+p+'">');
	}
</script>
<!-- TFTP-END -->
<input type="hidden" name="dnsmasq_safe">
<input type="hidden" name="dnsmasq_norestart">

<!-- / / / -->

<div class="section-title">DHCP / DNS Client (WAN)</div>
<div class="section">
	<script>
		createFieldTable('noclose', [
/* STORSEC-BEGIN */
			{ title: 'Enable DNSSEC support', name: 'f_dnssec_enable', id: '_dnssec_enable', type: 'checkbox', suffix: '&nbsp; <small>DNS servers must support DNSSEC<\/small>', value: (nvram.dnssec_enable == 1) },
			{ title: 'DNSSEC validation method', multi: [
/* DNSSEC-BEGIN */
				{ suffix: '&nbsp; Dnsmasq&nbsp;&nbsp;&nbsp;', name: 'f_dnssec_method', id: '_dnssec_method_0', type: 'radio', value: nvram.dnssec_method == 0 }
/* DNSSEC-END */
/* DNSSEC-BEGIN */
/* STUBBY-BEGIN */
				,
/* STUBBY-END */
/* DNSSEC-END */
/* STUBBY-BEGIN */
				{ suffix: '&nbsp; Stubby&nbsp;&nbsp;&nbsp;', name: 'f_dnssec_method', id: '_dnssec_method_1', type: 'radio', value: nvram.dnssec_method == 1 },
				{ suffix: '&nbsp; Server Only', name: 'f_dnssec_method', id: '_dnssec_method_2', type: 'radio', value: nvram.dnssec_method == 2 }
/* STUBBY-END */
			] },
			null
/* DNSCRYPT-BEGIN */
			,
/* DNSCRYPT-END */
/* STORSEC-END */
/* DNSCRYPT-BEGIN */
			{ title: 'Use dnscrypt-proxy', name: 'f_dnscrypt_proxy', type: 'checkbox', value: nvram.dnscrypt_proxy == 1 },
				{ title: 'Ephemeral Keys', indent: 2, name: 'f_dnscrypt_ephemeral_keys', type: 'checkbox', suffix: '&nbsp; <small>warning: this option requires extra CPU cycles!<\/small>', value: nvram.dnscrypt_ephemeral_keys == 1 },
				{ title: 'Manual Entry', indent: 2, name: 'f_dnscrypt_manual', type: 'checkbox', value: nvram.dnscrypt_manual == 1 },
				{ title: '<a href="https://dnscrypt.info/public-servers" title="Resolver details" class="new_window">Resolver<\/a>', indent: 2, name: 'dnscrypt_resolver', type: 'select', options: up_dnscrypt_arr, value: nvram.dnscrypt_resolver },
				{ title: 'Update Resolver List', indent: 2, name: 'f_dnscrypt_update', type: 'checkbox', suffix: '&nbsp; <small><span id="dnscrypt-date" style="display:none">'+(dnscryptPublished ? 'Published '+new Date(dnscryptPublished * 1000).toISOString().slice(0, 10)+' UTC. ' : '')+'<\/span>Check daily. Resolver changes commit NVRAM.<\/small>', value: nvram.dnscrypt_update == 1 },
				{ title: 'Resolver Address', indent: 2, name: 'dnscrypt_resolver_address', type: 'text', maxlen: 50, size: 25, value: nvram.dnscrypt_resolver_address },
				{ title: 'Provider Name', indent: 2, name: 'dnscrypt_provider_name', type: 'text', maxlen: 60, size: 25, value: nvram.dnscrypt_provider_name },
				{ title: 'Provider Public Key', indent: 2, name: 'dnscrypt_provider_key', type: 'text', maxlen: 80, size: 25, value: nvram.dnscrypt_provider_key },
				{ title: 'Priority', indent: 2, name: 'dnscrypt_priority', type: 'select', options: [['2','No-Resolv*'],['1','Strict-Order'],['0','None']], suffix: '&nbsp; <small>warning: set to No-Resolv to only use dnscrypt-proxy resolvers!<\/small>', value: nvram.dnscrypt_priority },
				{ title: 'Local Port', indent: 2, name: 'dnscrypt_port', type: 'text', maxlen: 5, size: 7, value: nvram.dnscrypt_port },
				{ title: 'Log Level', indent: 2, name: 'dnscrypt_log', type: 'text', maxlen: 2, size: 5, value: nvram.dnscrypt_log }
/* DNSCRYPT-END */
		]);
/* STUBBY-BEGIN */
		createFieldTable('noopen,noclose', [
			{ title: 'Use Stubby', name: 'f_stubby_proxy', type: 'checkbox', value: nvram.stubby_proxy == 1 },
			{ title: 'Show/Hide Servers', indent: 2, name: 'f_stubby_show_hide', type: 'checkbox', value: 0 }
		]);

		W('<tr><td class="title indent2">Upstream resolvers<br> (max. 8)<\/td><td class="content" id="_stubby_servers"><table class="tomato-grid" id="stubby-grid">');
		W('<tr class="header"><td class="co1">On<\/td><td class="co2">Server<\/td><\/tr>');

		var ip, port, server, domain, pinset, active, type, t;
		for (var i = 0; i < up_servers_arr.length; ++i) {
			type = up_servers_arr[i][5];

			if ((type.indexOf('IPv6') != -1) && (nvram.ipv6_service == ''))
				continue;

			server = '['+type+'] '+up_servers_arr[i][0];
			ip = up_servers_arr[i][1];
			port = up_servers_arr[i][2];
			domain = up_servers_arr[i][3];
			pinset = up_servers_arr[i][4];
			active = active_resolvers(ip, port, domain, pinset);
			tclass = (i & 1) ? 'even' : 'odd';
			t = server+'\n'+(ip ? 'Auth Domain: '+domain+'\nIP Addr: '+ip+'\n' : '')+'Port: '+(port ? port : '853');

			W('<tr class="'+tclass+'">\n'+
			   '<td class="co1">'+
			    '<input type="checkbox" name="upstream_active_'+i+'" id="_upstream_active_'+i+'" '+(active ? ' checked="checked"' : '')+' onclick="verifyFields(this, 0)">'+
			    '<input type="hidden" name="upstream_server_'+i+'" id="_upstream_server_'+i+'" value="'+server+'">'+
			    '<input type="hidden" name="upstream_ip_'+i+'" id="_upstream_ip_'+i+'" value="'+ip+'">'+
			    '<input type="hidden" name="upstream_port_'+i+'" id="_upstream_port_'+i+'" value="'+port+'">'+
			    '<input type="hidden" name="upstream_domain_'+i+'" id="_upstream_domain_'+i+'" value="'+domain+'">'+
			    '<input type="hidden" name="upstream_pinsetv_'+i+'" id="_upstream_pinset_'+i+'" value="'+pinset+'">'+
			   '<\/td>\n'+
			   '<td class="co2"'+(ip ? ' title="'+t+'" style="cursor:help"' : '')+'>'+server+'<\/td>\n'+
			  '<\/tr>\n');
		}

		W('<\/table><\/td><\/tr>');

		createFieldTable('noopen,noclose', [
				{ title: 'Priority', indent: 2, name: 'stubby_priority', type: 'select', options: [['2','No-Resolv*'],['1','Strict-Order'],['0','None']], suffix: '&nbsp; <small>warning: set to No-Resolv to only use Stubby resolvers!<\/small>', value: nvram.stubby_priority },
				{ title: 'Local Port', indent: 2, name: 'stubby_port', type: 'text', maxlen: 5, size: 7, value: nvram.stubby_port },
				{ title: 'Log Level', indent: 2, name: 'stubby_log', type: 'select',  options: [['0','Emergency'],['1','Alert'],['2','Critical'],['3','Error'],['4','Warning'],['5','Notice*'],['6','Info'],['7','Debug']],
					value: nvram.stubby_log, suffix: '&nbsp; <small>*default<\/small>' },
				{ title: 'Force TLS1.3', indent: 2, name: 'f_stubby_force_tls13', type: 'checkbox', suffix: '&nbsp; <small>note: works with OpenSSL >= 1.1.1 only<\/small>', value: nvram.stubby_force_tls13 == 1 }
		]);
/* STUBBY-END */
/* CTRLD-BEGIN */
		createFieldTable('noopen,noclose', [
			{ title: 'Use Control D (ctrld)', name: 'f_ctrld_proxy', type: 'checkbox', value: nvram.ctrld_proxy == 1 },
			{ title: 'Resolver', indent: 2, name: 'ctrld_preset', type: 'select', options: ctrld_presets, value: ctrld_preset },
			{ title: 'Protocol', indent: 2, name: 'f_ctrld_protocol', type: 'select', options: [['doh','DoH'],['dot','DoT'],['doh3','DoH3'],['doq','DoQ']], value: nvram.ctrld_protocol },
			{ title: 'Custom Endpoint', indent: 2, name: 'f_ctrld_endpoint', type: 'text', maxlen: 255, size: 50, value: nvram.ctrld_endpoint },
			{ title: 'Bootstrap IP', indent: 2, name: 'ctrld_bootstrap_ip', type: 'text', maxlen: 45, size: 45, value: nvram.ctrld_bootstrap_ip },
			{ title: 'Priority', indent: 2, name: 'ctrld_priority', type: 'select', options: [['2','No-Resolv*'],['1','Strict-Order'],['0','None']], value: nvram.ctrld_priority },
			{ title: 'Local Port', indent: 2, name: 'ctrld_port', type: 'text', maxlen: 5, size: 7, value: nvram.ctrld_port },
			{ title: 'IP Stack', indent: 2, name: 'ctrld_ip_stack', type: 'select', options: [['v4','IPv4'],['v6','IPv6'],['both','Both'],['split','Split']], value: nvram.ctrld_ip_stack },
			{ title: 'Write Log File', indent: 2, name: 'f_ctrld_filelog', type: 'checkbox', value: nvram.ctrld_filelog == 1, suffix: '&nbsp; <small>/var/log/ctrld/ctrld.log<\/small>' },
			{ title: 'Log Level', indent: 3, name: 'ctrld_log', type: 'select', options: [['debug','Debug'],['info','Info'],['warn','Warning'],['error','Error']], value: nvram.ctrld_log }
		]);
/* CTRLD-END */
		var dns_backend_built = false;
/* DNSCRYPT-BEGIN */
		dns_backend_built = true;
/* DNSCRYPT-END */
/* STUBBY-BEGIN */
		dns_backend_built = true;
/* STUBBY-END */
/* CTRLD-BEGIN */
		dns_backend_built = true;
/* CTRLD-END */
		if (dns_backend_built)
			createFieldTable('noopen,noclose', [null]);

		createFieldTable('noopen', [
			{ title: 'WINS <small>(for DHCP)<\/small>', name: 'wan_wins', type: 'text', maxlen: 15, size: 17, value: nvram.wan_wins },
			{ title: '<a href="https://wiki.freshtomato.org/doku.php/dns_flag_day_2020" class="new_window">EDNS packet size<\/a>', name: 'f_dnsmasq_edns_size', type: 'text', maxlen: 4, size: 8, suffix: ' <small>(default: 1232)<\/small>', value: nvram.dnsmasq_edns_size },
			null,
			{ title: 'DHCPC Options', name: 'dhcpc_custom', type: 'text', maxlen: 256, size: 70, value: nvram.dhcpc_custom },
			{ title: 'Reduce packet size', name: 'f_dhcpc_minpkt', type: 'checkbox', value: nvram.dhcpc_minpkt == 1 }
		]);
	</script>
</div>

<!-- / / / -->

<div class="section-title">DHCP / DNS Server (LAN)</div>
<div class="section">
	<script>
		dns_ip6 = nvram.ipv6_dns_lan.split(/\s+/);

		var wanDnsFields = [];
		for (var uidx = 1; uidx <= MAXWAN_NUM; ++uidx) {
			var u = (uidx > 1) ? uidx : '';
			wanDnsFields.push({
				title: 'WAN'+(uidx - 1), indent: 2,
				name: 'f_wan'+u+'_addget', type: 'checkbox',
				value: nvram['wan'+u+'_addget'] == 1
			});
		}

		var staticLeaseFields = [];
		for (var i = 0; i <= MAX_BRIDGE_ID; ++i) {
			var p = i ? i : '';
			staticLeaseFields.push({
				title: 'LAN'+i+' (br'+i+')', indent: 2,
				name: 'f_dhcpd'+p+'_ostatic', type: 'checkbox',
				value: nvram['dhcpd'+p+'_ostatic'] == 1
			});
		}

		var serverFields = [
			{ title: 'Use internal DNS', name: 'f_dhcpd_dmdns', type: 'checkbox', value: nvram.dhcpd_dmdns == 1 },
				{ title: 'Debug Mode', indent: 2, name: 'f_dnsmasq_debug', type: 'checkbox', value: nvram.dnsmasq_debug == 1 },
			{ title: 'Use received DNS with user-entered DNS'
/* ENCRYPTEDDNS-BEGIN */
			 , suffix: '<small>inactive when encrypted DNS uses No-Resolv<\/small>'
/* ENCRYPTEDDNS-END */
			}
		].concat(wanDnsFields, [
			{ title: 'Intercept DNS port', name: 'f_dns_intcpt', type: 'checkbox', value: nvram.dns_intcpt == 1 },
			{ title: 'Use user-entered gateway if WAN is disabled', name: 'f_dhcpd_gwmode', type: 'checkbox', value: nvram.dhcpd_gwmode == 1 },
			{ title: 'Ignore DHCP requests from unknown devices' }
		]).concat(staticLeaseFields, [
			{ title: 'Generate a name for DHCP clients which do not otherwise have one', name: 'f_dnsmasq_gen_names', type: 'checkbox', value: nvram.dnsmasq_gen_names == 1 },
/* TOR-BEGIN */
			{ title: 'Resolve .onion using Tor<br>(<a href="advanced-tor.asp" class="new_window">enable/start Tor first<\/a>)', name: 'f_dnsmasq_onion_support', type: 'checkbox', suffix: ' <small>note: disables \'DNS Rebind protection\'<\/small>', value: nvram.dnsmasq_onion_support == 1 },
/* TOR-END */
			{ title: 'Maximum active DHCP leases', name: 'dhcpd_lmax', type: 'text', maxlen: 5, size: 8, value: nvram.dhcpd_lmax },
/* IPV6-BEGIN */
			{ title: 'Announce IPv6 on LAN (SLAAC)', name: 'f_ipv6_radvd', type: 'checkbox', value: nvram.ipv6_radvd == 1 },
			{ title: 'Announce IPv6 on LAN (DHCP)', name: 'f_ipv6_dhcpd', type: 'checkbox', value: nvram.ipv6_dhcpd == 1 },
			{ title: 'Fast RA mode', name: 'f_ipv6_fast_ra', type: 'checkbox', value: nvram.ipv6_fast_ra == 1 },
			{ title: 'DHCP IPv6 lease time', name: 'f_ipv6_lease_time', type: 'text', maxlen: 3, size: 8, suffix: ' <small>(in hours)<\/small>', value: nvram.ipv6_lease_time || 12 },
			{ title: 'IPv6 DNS Server', name: 'f_ipv6_dns1_lan', type: 'text', maxlen: 40, size: 42, value: dns_ip6[0] || '', suffix: ' <small>(optional; usually empty)<\/small>' },
			{ title: '',                name: 'f_ipv6_dns2_lan', type: 'text', maxlen: 40, size: 42, value: dns_ip6[1] || '', suffix: ' <small>(optional; usually empty)<\/small>' },
/* IPV6-END */
			{ title: 'Mute dhcpv4 logging', name: 'f_dnsmasq_q4', type: 'checkbox', value: (nvram.dnsmasq_q & 1) },
/* IPV6-BEGIN */
			{ title: 'Mute dhcpv6 logging', name: 'f_dnsmasq_q6', type: 'checkbox', value: (nvram.dnsmasq_q & 2) },
			{ title: 'Mute RA logging', name: 'f_dnsmasq_qr', type: 'checkbox', value: (nvram.dnsmasq_q & 4) },
/* IPV6-END */
			{ title: 'Prevent client auto DoH', name: 'f_dns_priv_override', type: 'checkbox', value: nvram.dns_priv_override == 1 },
			{ title: 'Block DoT/DoQ (FW)', name: 'f_dns_block_dotq', type: 'checkbox', value: nvram.dns_block_dotq == 1 },
			{ title: 'Enable DNS Rebind protection', name: 'f_dns_norebind', type: 'checkbox', suffix: ' <small>note: disabled when \'Resolve .onion using Tor\' is checked<\/small>', value: nvram.dns_norebind == 1 },
			{ title: 'Forward local domain queries to upstream DNS', name: 'f_dns_fwd_local', type: 'checkbox', value: nvram.dns_fwd_local == 1 }
/* MDNS-BEGIN */
			,
			{ title: 'Enable multicast DNS<br>(Avahi mDNS)', name: 'f_mdns_enable', type: 'checkbox', value: nvram.mdns_enable == 1 },
				{ title: 'Enable reflector', indent: 2, name: 'f_mdns_reflector', type: 'checkbox', value: nvram.mdns_reflector == 1 }
/* MDNS-END */
		]);

		createFieldTable('', serverFields);
	</script>
</div>

<!-- / / / -->

<!-- TFTP-BEGIN -->
<div class="section-title">TFTP Server</div>
<div class="section">
	<script>
		var tftpFields = [
			{ title: 'Enable TFTP', name: 'f_dnsmasq_tftp', type: 'checkbox', value: nvram.dnsmasq_tftp == 1 },
				{ title: 'TFTP root path', indent: 2, name: 'dnsmasq_tftp_path', type: 'text', maxlen: 128, size: 70, placeholder: '/mnt/sda1', value: nvram.dnsmasq_tftp_path }
		];

		for (var i = 0; i <= MAX_BRIDGE_ID; ++i) {
			var p = i ? i : '';
			tftpFields.push({
				title: 'PXE on LAN'+i+' (br'+i+')', indent: 2,
				name: 'f_dnsmasq_pxelan'+p, type: 'checkbox',
				value: nvram['dnsmasq_pxelan'+p] == 1
			});
		}

		createFieldTable('', tftpFields);
	</script>
</div>
<!-- TFTP-END -->

<!-- / / / -->

<div class="section-title">Custom Configuration</div>
<div class="section">
	<script>
		createFieldTable('', [
			{ title: '<a href="https://thekelleys.org.uk/dnsmasq/docs/dnsmasq-man.html" class="new_window">Dnsmasq<\/a><br>Custom configuration', name: 'dnsmasq_custom', type: 'textarea', value: nvram.dnsmasq_custom }
		]);
/* STUBBY-BEGIN */
		createFieldTable('', [
			{ title: '<a href="https://dnsprivacy.org/dns_privacy_daemon_-_stubby/configuring_stubby/" class="new_window">Stubby<\/a><br>Custom configuration', name: 'stubby_custom', type: 'textarea', value: nvram.stubby_custom }
		]);
/* STUBBY-END */
	</script>
</div>

<!-- / / / -->

<script>writeToggleSectionTitle('Notes', 'notes');</script>
<div class="section" id="sesdiv_notes" style="display:none">
	<i>DHCP / DNS Client (WAN):</i><br>
	<ul>
<!-- STORSEC-BEGIN -->
		<li><b>Enable DNSSEC support</b> - Ensures that DNS lookups haven't been hijacked by a malicious third party when querying a DNSSEC-enabled domain. Make sure your upstream DNS servers support DNSSEC, otherwise DNS lookups will always fail.</li>
<!-- STORSEC-END -->
<!-- DNSCRYPT-BEGIN -->
		<li><b>Use dnscrypt-proxy</b> - Wraps unmodified DNS traffic between a client and a DNS resolver in a cryptographic construction in order to detect forgery. Uses the DNSCrypt (v1/v2) protocol. You can use your own custom config file (/etc/dnscrypt-resolvers-alt.csv)</li>
		<li><b>Update Resolver List</b> - Check the signature within 30 minutes of startup and daily thereafter. Download the list to RAM only if the signature differs or no verified signature is available. Save stores the selected resolver for use after reboot. A verified change to its address, provider or key commits all pending NVRAM changes. A custom CSV takes precedence and disables downloads.</li>
<!-- DNSCRYPT-END -->
<!-- STUBBY-BEGIN -->
		<li><b>Use Stubby</b> - Acts as a local DNS Privacy stub resolver (using DNS-over-TLS). Stubby encrypts DNS queries sent to a DNS Privacy resolver increasing end user privacy. You can use your own custom config file (/etc/stubby/stubby_alt.yml)</li>
<!-- STUBBY-END -->
		<li><b>WINS <small>(for DHCP)</small></b> - The Windows Internet Naming Service manages interaction of each PC with the Internet. If you use a WINS server, enter IP Address of server here.</li>
		<li><b>DHCPC Options</b> - Extra options for the DHCP client.</li>
		<li><b>Reduce packet size</b> - Self-explanatory.</li>
	</ul>
	<br>
	<i>DHCP / DNS Server (LAN):</i><br>
	<ul>
		<li><b>Use internal DNS</b> - Allow dnsmasq to be your DNS server on LAN.</li>
		<li><b>Use received DNS with user-entered DNS</b> - Add DNS servers received from your WAN connection to the static DNS server list (see <a href="basic-network.asp">Network</a> configuration).</li>
		<li><b>Intercept DNS port</b> - Any DNS requests/packets sent out to UDP/TCP port 53 are redirected to the internal DNS server. Currently only IPv4 DNS is intercepted.</li>
		<li><b>Use user-entered gateway if WAN is disabled</b> - DHCP will use the IP address of the router as the default gateway on each LAN.</li>
		<li><b>Ignore DHCP requests (...)</b> - Dnsmasq will ignore DHCP requests to only MAC addresses listed on the <a href="basic-static.asp">Static DHCP/ARP</a> page won't be able to obtain an IP address through DHCP.</li>
		<li><b>Static lease time</b> - Absolute maximum amount of time allowed for any DHCP lease to be valid.</li>
<!-- IPV6-BEGIN -->
		<li><b>Fast RA mode</b> - Forces dnsmasq to be always in frequent RA mode. (Recommendation: enable also "Mute RA logging" option)</li>
		<li><b>IPv6 DNS Server</b> - Send DHCPv6 option6 dns-server (RDNSS). (Default (empty) will use the global address of the router if SLAAC and/or DHCPv6 is enabled!)</li>
<!-- IPV6-END -->
		<li><b>Prevent client auto DoH</b> - Some clients like Firefox or Windows' Discovery of Designated Resolver support can automatically switch to DNS over HTTPS, bypassing your preferred DNS servers. This option may prevent that.</li>
		<li><b>Block DoT/DoQ (FW)</b> - Reject forwarded DNS over TLS (TCP/853) and DNS over QUIC (UDP/853) traffic from LAN clients, for IPv4 and IPv6, using firewall rules. This may prevent Android Private DNS from working.</li>
		<li><b>Enable DNS Rebind protection</b> - Enabling this will protect your LAN against DNS rebind attacks, however it will prevent upstream DNS servers from resolving queries to any non-routable IP (for example, 192.168.1.1).</li>
<!-- MDNS-BEGIN -->
		<li><b>Enable multicast DNS (Avahi mDNS)</b> - You will probably also want to add some <a href="advanced-access.asp">LAN access rules</a> (by default all communication between bridges is blocked) and/or use <a href="admin-scripts.asp">Firewall script</a> to add your own rules, ie. (br0 = private network, br1 = IOT): <i>iptables -I FORWARD -i br0 -o br+ -j ACCEPT</i> and <i>iptables -I INPUT -i br1 -p udp --dport 5353 -j ACCEPT</i>. Alternative config file is available (/etc/avahi/avahi-daemon_alt.conf).</li>
<!-- MDNS-END -->
		<li><b>Dnsmasq Custom configuration</b> - Extra options to be added to the Dnsmasq configuration file.</li>
<!-- STUBBY-BEGIN -->
		<li><b>Stubby Custom configuration</b> - If non-empty, it will be used as the configuration for stubby - in this case all GUI options are skipped. You have been warned that the correct format for this field is required!</li>
<!-- STUBBY-END -->
	</ul>
	<br>
	<i>Other relevant notes/hints:</i><br>
	<ul>
		<li>The contents of file /etc/dnsmasq.custom are also added to the end of Dnsmasq's configuration file (if it exists). Parameters names need to be defined without leading dashes e.g. cache-size=4096</li>
	</ul>
</div>

<!-- / / / -->

<div id="footer">
	<span id="footer-msg"></span>
	<input type="button" value="Save" id="save-button" onclick="save()">
	<input type="button" value="Cancel" id="cancel-button" onclick="reloadPage()">
</div>

</td></tr>
</table>
</form>
<script>insOvl();verifyFields(null, 1);</script>
</body>
</html>
