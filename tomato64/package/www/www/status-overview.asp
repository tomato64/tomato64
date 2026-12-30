<!DOCTYPE html>
<!--
	Tomato GUI
	Copyright (C) 2006-2010 Jonathan Zarate
	http://www.polarcloud.com/tomato/

	Tomato VLAN GUI
	Copyright (C) 2011 Augusto Bott
	http://code.google.com/p/tomato-sdhc-vlan/

	For use with Tomato Firmware only.
	No part of this file may be used without permission.
-->
<html lang="en-GB">
<head>
<meta http-equiv="content-type" content="text/html;charset=utf-8">
<meta name="robots" content="noindex,nofollow">
<title>[<% ident(); %>] Status: Overview</title>
<link rel="stylesheet" type="text/css" href="tomato.css?r=@GIT_HASH@">
<% css(); %>
<script src="tomato.js?r=@GIT_HASH@"></script>
<script src="interfaces.js?r=@GIT_HASH@"></script>
<script src="wireless.jsx?_http_id=<% nv(http_id); %>"></script>
<script src="ethernet-icon.js?r=@GIT_HASH@"></script>
<!-- BCMARM-BEGIN -->
<script>
var lastjiffiestotal = 0, lastjiffiesidle = 0, lastjiffiesusage = null;
</script>
<!-- BCMARM-END -->
<script src="status-data.jsx?_http_id=<% nv(http_id); %>"></script>
<!-- USB-BEGIN -->
<script src="wwan_parser.js?r=@GIT_HASH@"></script>
<!-- USB-END -->

<script>
//	<% jsdefaults(); %>
var wmo = {'ap':'Access Point','sta':'Wireless Client','wet':'Wireless Ethernet Bridge','wds':'WDS'
/* BCMWL6-BEGIN */
	   ,'psta':'Media Bridge'
/* BCMWL6-END */
	   };
var auth = {'disabled':'-','wep':'WEP','wpa_personal':'WPA Personal (PSK)','wpa_enterprise':'WPA Enterprise','wpa2_personal':'WPA2 Personal (PSK)','wpa2_enterprise':'WPA2 Enterprise','wpaX_personal':'WPA / WPA2 Personal','wpaX_enterprise':'WPA / WPA2 Enterprise','radius':'Radius'};
var enc = {'tkip':'TKIP','aes':'AES','tkip+aes':'TKIP / AES'};
var bgmo = {'disabled':'-','mixed':'Auto','b-only':'B Only','g-only':'G Only','bg-mixed':'B/G Mixed','lrs':'LRS','n-only':'N Only'
/* BCMWL6-BEGIN */
	    ,'nac-mixed':'N/AC Mixed','ac-only':'AC Only'
/* BCMWL6-END */
};

var updateWWANTimers = [], customStatusTimers = [], show_dhcpc = [], show_codi = [], show_radio = [];
var cprefix = 'status_overview';
var u;
nphy = features('11n');

function setColor(n) {
	if (n >= 95)
		return '#ff6f59';
	else if (n >= 75)
		return '#f9c05c';
	else
		return '#6fbf3d';
}

function formatStats(nvram, sysinfo, wlstats, stats) {
	var a, b, i;

	stats.anon_enable = nvram.tomatoanon_enable;
	stats.anon_answer = nvram.tomatoanon_answer;

	stats.lan_desc = nvram.lan_desc;

	if (typeof(last_wan_proto) == 'undefined')
		last_wan_proto = nvram.wan_proto;
	else if (last_wan_proto != nvram.wan_proto)
		reloadPage();

	stats.flashsize = sysinfo.flashsize+' MB';
/* TOMATO64-REMOVE-BEGIN */
/* BCMARM-BEGIN */
	stats.cpumhz = sysinfo.cpuclk+'-core)';
/* BCMARM-END */
/* BCMARM-NO-BEGIN */
	stats.cpumhz = sysinfo.cpuclk+' MHz';
/* BCMARM-NO-END */
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
	stats.cpumhz = sysinfo.cpuclk ? sysinfo.cpuclk+' MHz' : '';
/* TOMATO64-END */
	stats.cputemp = sysinfo.cputemp+'°';
	stats.systemtype = sysinfo.systemtype;
/* TOMATO64-BEGIN */
	stats.cpumodel = sysinfo.cpumodel;
	stats.cpucount = sysinfo.cpucount;
	stats.niccount = sysinfo.niccount;
/* TOMATO64-END */
/* TOMATO64-REMOVE-BEGIN */
	stats.cfeversion = sysinfo.cfeversion;
/* TOMATO64-REMOVE-END */
	stats.cpuload = ((sysinfo.loads[0] / 65536.0).toFixed(2)+'<small> / </small> '+(sysinfo.loads[1] / 65536.0).toFixed(2)+'<small> / </small>'+(sysinfo.loads[2] / 65536.0).toFixed(2));
	stats.uptime = sysinfo.uptime_s;
/* BCMARM-BEGIN */
	stats.freqcpu = nvram.clkfreq;

	var jiffylist = (sysinfo.jiffies || '').match(/\d+/g);
	if (jiffylist && jiffylist.length >= 4) {
		var total_jiffies = 0;
		for (i = 0; i < jiffylist.length; ++i)
			total_jiffies += Number(jiffylist[i]);

		var diff_idle = jiffylist[3] - lastjiffiesidle;
		var diff_total = total_jiffies - lastjiffiestotal;
		if (diff_total > 0 && diff_idle >= 0 && diff_idle <= diff_total)
			lastjiffiesusage = 100 * (diff_total - diff_idle) / diff_total;
		lastjiffiestotal = total_jiffies;
		lastjiffiesidle = Number(jiffylist[3]);
	}

	stats.cpupercent = lastjiffiesusage == null ? '-' : lastjiffiesusage.toFixed(2)+'%<div class="progress-wrapper"><div class="progress-container"><div class="progress-bar" style="background-color:'+setColor(lastjiffiesusage.toFixed(2))+';width:'+lastjiffiesusage.toFixed(2)+'%"></div></div></div>';
/* BCMARM-END */
/* RTNPLUS-BEGIN */
	stats.wlsense = sysinfo.wlsense;
/* RTNPLUS-END */

	a = sysinfo.totalram;
	b = sysinfo.totalfreeram;
	stats.memory = scaleSize(a - b)+' / '+scaleSize(a)+' <small>('+((a - b) / a * 100.0).toFixed(2)+'%)</small><div class="progress-wrapper"><div class="progress-container"><div class="progress-bar" style="background-color:'+setColor(((a - b) / a * 100.0).toFixed(2))+';width:'+((a - b) / a * 100.0).toFixed(2)+'%"></div></div></div>';
/* TOMATO64-BEGIN */
	a = sysinfo.disktotal;
	b = sysinfo.diskfree;
	stats.disk = scaleSize(a - b)+' / '+scaleSize(a)+' <small>('+((a - b) / a * 100.0).toFixed(2)+'%)</small><div class="progress-wrapper"><div class="progress-container"><div class="progress-bar" style="background-color:'+setColor(((a - b) / a * 100.0).toFixed(2))+';width:'+((a - b) / a * 100.0).toFixed(2)+'%"></div></div></div>';
/* TOMATO64-END */
	if (sysinfo.totalswap > 0) {
		a = sysinfo.totalswap;
		b = sysinfo.freeswap;
		stats.swap = scaleSize(a - b)+' / '+scaleSize(a)+' <small>('+((a - b) / a * 100.0).toFixed(2)+'%)</small><div class="progress-wrapper"><div class="progress-container"><div class="progress-bar" style="background-color:'+setColor(((a - b) / a * 100.0).toFixed(2))+';width:'+((a - b) / a * 100.0).toFixed(2)+'%"></div></div></div>';
	} else
		stats.swap = '';

/* ENCRYPTEDDNS-BEGIN */
	var backend = encryptedDnsBackend(nvram);
	if (backend) {
		for (i = 0; i < stats.dns.length; ++i)
			stats.dns[i] = formatEncryptedDns(backend, stats.dns[i]);
	}
/* ENCRYPTEDDNS-END */

	stats.wanip = [];
	stats.wannetmask = [];
	stats.wangateway = [];
	stats.wanweight = [];
	stats.wanck_pause = [];

	for (var uidx = 1; uidx <= nvram.mwan_num; ++uidx) {
		var u = (uidx > 1) ? uidx : '';
		stats.wanip[uidx - 1] = nvram['wan'+u+'_ipaddr'];
		stats.wannetmask[uidx - 1] = nvram['wan'+u+'_netmask'];
		stats.wangateway[uidx - 1] = nvram['wan'+u+'_gateway_get'];
		if (stats.wangateway[uidx - 1] == '0.0.0.0' || stats.wangateway[uidx - 1] == '')
			stats.wangateway[uidx - 1] = nvram['wan'+u+'_gateway'];

		switch (nvram['wan'+u+'_proto']) {
		case 'pptp':
		case 'l2tp':
		case 'pppoe':
			if (stats.wanup[uidx - 1]) {
				stats.wanip[uidx - 1] = nvram['wan'+u+'_ppp_get_ip'];
				if (nvram['wan'+u+'_pptp_dhcp'] == '1') {
					if (nvram['wan'+u+'_ipaddr'] != '' && nvram['wan'+u+'_ipaddr'] != '0.0.0.0' && nvram['wan'+u+'_ipaddr'] != stats.wanip[uidx - 1])
						stats.wanip[uidx - 1] += '&nbsp;&nbsp;<small>(DHCP: '+nvram['wan'+u+'_ipaddr']+')</small>';
					if (nvram['wan'+u+'_gateway'] != '' && nvram['wan'+u+'_gateway']  != '0.0.0.0' && nvram['wan'+u+'_gateway']  != stats.wangateway[uidx - 1])
						stats.wangateway[uidx - 1] += '&nbsp;&nbsp;<small>(DHCP: '+nvram['wan'+u+'_gateway']+')</small>';
				}
				if (stats.wannetmask[uidx - 1] == '0.0.0.0')
					stats.wannetmask[uidx - 1] = '255.255.255.255';
			}
			else if (nvram['wan'+u+'_proto'] == 'pptp')
					stats.wangateway[uidx - 1] = nvram['wan'+u+'_pptp_server_ip'];
			break;
		default:
			if (!stats.wanup[uidx - 1]) {
				stats.wanip[uidx - 1] = '0.0.0.0';
				stats.wannetmask[uidx - 1] = '0.0.0.0';
				stats.wangateway[uidx - 1] = '0.0.0.0';
			}
		}
		stats.wanweight[uidx - 1] = nvram['wan'+u+'_weight'];
		stats.wanck_pause[uidx - 1] = nvram['wan'+u+'_ck_pause'];
	}

/* IPV6-BEGIN */
	stats.ip6_duid = ((typeof(sysinfo.ip6_duid) != 'undefined') ? sysinfo.ip6_duid : '')+'';
	stats.ip6_wan = ((typeof(sysinfo.ip6_wan) != 'undefined') ? sysinfo.ip6_wan : '')+'';
	stats.ip6_wan_dns1 = ((typeof(sysinfo.ip6_wan_dns1) != 'undefined') ? sysinfo.ip6_wan_dns1 : '')+'';
	stats.ip6_wan_dns2 = ((typeof(sysinfo.ip6_wan_dns2) != 'undefined') ? sysinfo.ip6_wan_dns2 : '')+'';
	for (var bridgeId = 0; bridgeId <= MAX_BRIDGE_ID; ++bridgeId) {
		var bridgeSuffix = (bridgeId == 0) ? '' : bridgeId.toString();
		var ip6Lan = 'ip6_lan'+bridgeSuffix;
		stats[ip6Lan] = ((typeof(sysinfo[ip6Lan]) != 'undefined') ? sysinfo[ip6Lan] : '')+'';
		stats[ip6Lan+'_ll'] = ((typeof(sysinfo[ip6Lan+'_ll']) != 'undefined') ? sysinfo[ip6Lan+'_ll'] : '')+'';
	}
/* IPV6-END */

/* WL stats */
	stats.channel = [];
	stats.interference = [];
	stats.qual = [];

	for (var uidx = 0; uidx < wl_ifaces.length; ++uidx) {
		a = i = wlstats[uidx].channel * 1;
		if (i < 0)
			i = -i;

/* BCM53XX-BEGIN */
		if (!mac80211)
		stats.channel.push('<a href="tools-survey.asp">'+((i) ? i+'' : 'Auto')+((wlstats[uidx].mhz) ? ' - '+(wlstats[uidx].mhz / 1000.0).toFixed(3)+' <small>GHz</small>' : '')+'</a>'+((a < 0) ? ' <small>(scanning...)</small>' : ''));
/* BCM53XX-END */
/* TOMATO64-BEGIN */
		if (mac80211)
		stats.channel.push(((i) ? i+'' : 'Auto')+((wlstats[uidx].mhz) ? ' - '+(wlstats[uidx].mhz / 1000.0).toFixed(3)+' <small>GHz</small>' : ''));
/* TOMATO64-END */
		stats.interference.push((wlstats[uidx].intf >= 0) ? ((wlstats[uidx].intf) ? 'Severe' : 'Acceptable') : '');

		a = wlstats[uidx].nbw * 1;
		wlstats[uidx].nbw = (a > 0) ? (a+' <small>MHz</small>') : 'Auto';

		if (wlstats[uidx].radio) {
			a = wlstats[uidx].rate * 1;
			if (a > 0)
				wlstats[uidx].rate = Math.floor(a / 2) + ((a & 1) ? '.5' : '')+' <small>Mbps</small>';
			else
				wlstats[uidx].rate = '-';

			if (wlstats[uidx].client) {
				/* use signal quality instead of SNR (the same like on Device List page */
				b = wlstats[uidx].rssi * 1;
				if (b != -999 && b != 0) {
					if (b >= -50)
						a = 100;
					else if (b >= -80) /* between -50 ~ -80dbm */
						a = Math.round(24 + ((b + 80) * 26) / 10);
					else if (b >= -90) /* between -80 ~ -90dbm */
						a = Math.round(24 + ((b + 90) * 26) / 10);
					else
						a = 0;
				}
				else
					a = -1;

				stats.qual.push(a < 0 ? '' : a+' <img src="bar'+MIN(MAX(Math.floor(a / 12), 1), 6)+'.gif" alt="">');
			}
			else
				stats.qual.push('');

			wlstats[uidx].noise += ' <small>dBm</small>';
			wlstats[uidx].rssi += ' <small>dBm</small>';
		}
		else {
			wlstats[uidx].rate = '';
			wlstats[uidx].noise = '';
			wlstats[uidx].rssi = '';
			stats.qual.push('');
		}

		if (wl_ifaces[uidx][6] != 1)
			wlstats[uidx].ifstatus = '<b>Down</b>';
		else {
			wlstats[uidx].ifstatus = 'Up';
/* TOMATO64-REMOVE-BEGIN */
			for (i = 0; i < xifs[0].length ; ++i) {
				if ((nvram[xifs[0][i]+'_ifnames']).indexOf(wl_ifaces[uidx][0]) >= 0) {
					wlstats[uidx].ifstatus = wlstats[uidx].ifstatus+' ('+xifs[1][i]+')';
					break;
				}
			}
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
			/* a plain client interface is not attached to any bridge */
			if (mac80211 && wl_info[uidx][4])
				wlstats[uidx].ifstatus = wlstats[uidx].ifstatus+' (LAN'+wl_info[uidx][4].charAt(2)+')';
/* BCM53XX-BEGIN */
			if (!mac80211)
			for (i = 0; i < xifs[0].length ; ++i) {
				if ((' '+(nvram[xifs[0][i]+'_ifnames'] || '')+' ').indexOf(' '+wl_ifaces[uidx][0]+' ') >= 0) {
					wlstats[uidx].ifstatus = wlstats[uidx].ifstatus+' ('+xifs[1][i]+')';
					break;
				}
			}
/* BCM53XX-END */
/* TOMATO64-END */
		}
	}
}

formatStats(nvram, sysinfo, wlstats, stats);

var ref = new TomatoRefresh('status-data.jsx', '', 5, cprefix+'_refresh');

ref.refresh = function(text) {
	try {
/* TOMATO64-REMOVE-BEGIN */
		var data = decodeData(text, 'o:nvram o:nvstat o:sysinfo a:wlstats o:stats o:etherstates o:anonupdate', /^etherwans$/);
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
		/* status-data.jsx also sends wl_info, which formatStats() reads by the same index as wlstats */
		var data = decodeData(text, 'o:nvram o:nvstat o:sysinfo a:wlstats o:stats o:etherstates o:anonupdate', /^(etherwans|wl_info)$/);
		if (mac80211 && data.wl_info) {
			if (!Array.isArray(data.wl_info) || data.wl_info.length < wl_ifaces.length) invalidReply();
			wl_info = data.wl_info;
		}
/* TOMATO64-END */
		if (data.wlstats.length < wl_ifaces.length) invalidReply();
		checkWanDns(data.stats.dns);
		checkReplyArray(data.stats.wanstatus, MAXWAN_NUM, 'string');
		checkReplyArray(data.stats.wanlease, MAXWAN_NUM, 'string');
		checkReplyArray(data.stats.wanuptime, MAXWAN_NUM, 'string');
		checkReplyArray(data.stats.wanup, MAXWAN_NUM, 'number');
		for (var i = 0; i < MAXWAN_NUM; ++i)
			if (data.stats.wanup[i] !== 0 && data.stats.wanup[i] !== 1) invalidReply();
		formatStats(data.nvram, data.sysinfo, data.wlstats, data.stats);
		nvram = data.nvram;
		nvstat = data.nvstat;
		sysinfo = data.sysinfo;
		wlstats = data.wlstats;
		stats = data.stats;
		etherstates = data.etherstates;
		etherwans = data.etherwans;
		anonupdate = data.anonupdate;
	}
	catch (ex) {
		return refreshError(this);
	}
	this.invalid = false;
	show();
}

/* USB-BEGIN */
foreach_wwan(function(i) {
	updateWWANTimers[i - 1] = new TomatoRefresh('wwansignal.cgi', 'mwan_num='+i, 30, '', 1);
	updateWWANTimers[i - 1].refresh = function(text) {
		try {
			E('WWANStatus'+i).innerHTML = createWWANStatusSection(i, decodeText(text, 'wwanstatus'));
		}
		catch (ex) {
		}
	}
});
/* USB-END */

for (var uidx = 1; uidx <= nvram.mwan_num; uidx++) {
	u = (uidx > 1) ? uidx : '';

	if (nvram['wan'+u+'_status_script'] == 1) {
		customStatusTimers[uidx - 1] = new TomatoRefresh('/user/cgi-bin/wan'+u+'_status.sh?_http_id='+escapeCGI(nvram.http_id), null, 15, '', 1);
		customStatusTimers[uidx - 1].refresh = (function(u) {
			return function(text) {
				try {
					document.querySelector('#WanCustomStatus'+u+' > td').innerHTML = text;
				}
				catch (ex) {
				}
			};
		})(u);
	}
}

function visibility() {
	for (var uidx = 1; uidx <= nvram.mwan_num; ++uidx) {
		var u, proto;
		u = (uidx > 1) ? uidx : '';
		proto = nvram['wan'+u+'_proto'];

		show_dhcpc[uidx - 1] = ((proto == 'dhcp')
/* USB-BEGIN */
		                        || (proto == 'lte')
/* USB-END */
		                        || (((proto == 'l2tp') || (proto == 'pptp')) && (nvram.pptp_dhcp == '1')));
		show_codi[uidx - 1] = ((proto == 'pppoe') || (proto == 'l2tp') || (proto == 'pptp')
/* USB-BEGIN */
		                        || (proto == 'lte') || (proto == 'ppp3g')
/* USB-END */
		                      );
	}

	show_radio = [];
	for (var uidx = 0; uidx < wl_ifaces.length; ++uidx) {
		if (wl_sunit(uidx) < 0)
			show_radio.push((nvram['wl'+wl_fface(uidx)+'_radio'] == '1'));
	}
/* BCM53XX-BEGIN */
	/* wl.ko's settings are still in nvram, but the Enable/Disable buttons cannot drive b43-next */
	if (mac80211)
		show_radio = [];
/* BCM53XX-END */
}
visibility();

/* TOMATO64-BEGIN */
/* wl_fface() is the bare phy number for every iface on Tomato64, so build a per-iface section id */
function wl_sid(uidx) {
	/* each link of an MLO access point is its own section, named after the link's radio */
	return wl_unit(uidx)+((wl_sunit(uidx) > 0) ? '.'+wl_sunit(uidx) : '')+((wl_radio(uidx) != wl_unit(uidx)) ? 'r'+wl_radio(uidx) : '');
}
/* TOMATO64-END */

function wlenable(uidx, n) {
	E('b_wl'+uidx+'_enable').disabled = 1;
	E('b_wl'+uidx+'_disable').disabled = 1;

	var fom = E('t_fom');
	fom.enable.value = ''+n;
	fom._wl_unit.value = wl_unit(uidx);
	form.submit(fom, 1, 'wlradio.cgi');
}

function dhcpc(what, unit) {
	E('b'+unit+'_renew').disabled = 1;
	E('b'+unit+'_release').disabled = 1;

	var fom = E('t_fom');
	fom.exec.value = what;
	fom.prefix.value = 'wan'+unit;
	form.submit(fom, 1, 'dhcpc.cgi');
}

function serv(service, uidx, sleep) {
	var u = (uidx > 1) ? uidx : '';

	E('b'+u+'_connect').disabled = 1;
	E('b'+u+'_disconnect').disabled = 1;

	var fom = E('t_fom');
	fom._service.value = service;
	fom._sleep.value = sleep;
	form.submit(fom, 1, 'service.cgi');
}

function wan_connect(uidx) {
	serv('wan'+uidx+'-restart', uidx, 5);
}

function wan_disconnect(uidx) {
	serv('wan'+uidx+'-stop', uidx, 2);
}

function watchdog_check(uidx) {
	var e = E('b'+uidx+'_check');
	e.disabled = 1;

	var c = '/usr/sbin/mwwatchdog';
	var cmd = new XmlHttp();
	cmd.post('shell.cgi', 'action=execute&command='+escapeCGI(c.replace(/\r/g, '')));

	setTimeout(
		function() {
			e.disabled = 0;
		}, 15000);
}

function onRefToggle() {
	var u;
	ref.toggle();
	if (!ref.running) {
/* USB-BEGIN */
		for (var i = 0; i < updateWWANTimers.length; i++) {
			if (updateWWANTimers[i].running)
				updateWWANTimers[i].stop();
		}
/* USB-END */
		for (var uidx = 1; uidx <= nvram.mwan_num; uidx++) {
			u = (uidx > 1) ? uidx : '';
			if (nvram['wan'+u+'_status_script'] == 1) {
				if (customStatusTimers[uidx - 1].running)
					customStatusTimers[uidx - 1].stop();
			}
		}
	}
	else {
/* USB-BEGIN */
		for (var i = 0; i < updateWWANTimers.length; i++)
			updateWWANTimers[i].toggle();
/* USB-END */
		for (var uidx = 1; uidx <= nvram.mwan_num; uidx++) {
			u = (uidx > 1) ? uidx : '';
			if (nvram['wan'+u+'_status_script'] == 1)
				customStatusTimers[uidx - 1].toggle();
		}
	}
}

/* USB-BEGIN */
function foreach_wwan(functionToDo) {
	for (var uidx = 1; uidx <= nvram.mwan_num; uidx++) {
		var u = (uidx > 1) ? uidx : '';
		var wan_proto = nvram['wan'+u+'_proto'];
		var wan_hilink_ip = nvram['wan'+u+'_hilink_ip'];

		if (wan_proto == 'lte' || wan_proto == 'ppp3g' || (wan_hilink_ip && wan_hilink_ip != '0.0.0.0'))
			functionToDo(uidx);
	}
}
/* USB-END */

function c(id, htm) {
	E(id).cells[1].innerHTML = htm;
}

/* TOMATO64-REMOVE-BEGIN */
function ethDescKey(ev, e) {
	ev = ev || window.event;
	if (((ev.which || ev.keyCode) == 13 || (ev.keyCode == 27)) && e) {
		e.blur();
		return false;
	}
	return true;
}

function editEthDesc(i) {
	var e = E('ethdesc_'+i);
	if (!e)
		return false;

	e.focus();
	try {
		e.select();
	}
	catch (ex) {
	}
	return false;
}

function ethstates() {
	var port = etherstates.port0;
	if (port == 'disabled')
		return 0;

	var state = [];
	var ed = (nvram.eth_desc || '').split('%');
	var uidx, displayIndex, code = '';
	var portsDiv = E('ports');

	if (!portsDiv._ether_ports_built) {
		code ='<div class="section-title">Ethernet Ports State<\/div><div class="section"><table class="fields"><tr>';

		for (uidx = 0; uidx <= MAX_PORT_ID; ++uidx) {
			displayIndex = displayPortIndex(uidx);
			code += '<td class="title indent2"><input type="text" id="ethdesc_'+displayIndex+'" maxlength="12" value="'+escapeHTML(ethDescClean(ed[displayIndex]))+'" placeholder="✏️ Edit" title="Click to edit inline" onkeydown="return ethDescKey(event, this)" onblur="saveEthDesc()" style="text-align:center;width:7em;max-width:100%;border:0;background:transparent;cursor:pointer"><\/td>';
		}
		code += '<td class="content"><\/td><\/tr><tr>';

		for (uidx = 0; uidx <= MAX_PORT_ID; ++uidx) {
			displayIndex = displayPortIndex(uidx);
			code += '<td class="title indent2"><b>'+portCaption(displayIndex)+'<\/b><\/td>';
		}

		code += '<td class="content"><\/td><\/tr><tr>';
		for (uidx = 0; uidx <= MAX_PORT_ID; ++uidx) {
			displayIndex = displayPortIndex(uidx);
			code += '<td class="title indent2" onclick="return editEthDesc('+displayIndex+')" title="Click to edit port name" style="cursor:pointer"><span class="eth-icon" id="ethsvg_'+displayIndex+'"><\/span><span id="ethcap_'+displayIndex+'"><\/span><\/td>';
		}

		code += '<td class="content"><\/td><\/tr><tr><td class="title indent1" colspan="'+(MAX_PORT_ID + 2)+'" style="text-align:right">&raquo; <a href="basic-network.asp">Configure ⚙️<\/a><\/td><\/tr><\/table><\/div>';
		portsDiv.innerHTML = code;
		portsDiv._ether_ports_built = 1;
	}

	for (uidx = 0; uidx <= MAX_PORT_ID; ++uidx) {
		displayIndex = displayPortIndex(uidx);
		port = etherstates['port'+displayIndex];
		if (port === undefined) continue;
		state = _ethstates(port);
		var p = (state[0] || '').split('_');
		var sp = p[1] || '';
		var du = p[2] || '';
		var spn = parseInt(sp, 10);
		if (!isFinite(spn) || (spn <= 0)) spn = 0;
		sp = ''+spn;
		du = (du || '').toUpperCase();
		if ((du !== 'FD') && (du !== 'HD')) du = 'HD';
		var capText = portCaption(displayIndex);
		var o = E('ethsvg_'+displayIndex);
		renderEthIcon(o, sp, du, '');
		if (o)
			o.title = state[1] || capText;

		var cap = E('ethcap_'+displayIndex);
		if (cap)
			cap.innerHTML = (stats.lan_desc == '1') ? (state[1] || '') : '';
	}
}

function saveEthDesc() {
	var i, e, v, d = [];
	for (i = 0; i <= MAX_PORT_ID; ++i) {
		e = E('ethdesc_'+i);
		if (!e) continue;
		v = ethDescClean(e.value);
		if (e.value != v) e.value = v;
		d.push(v);
	}
	d = d.join('%');
	if ((nvram.eth_desc || '') == d)
		return;

	nvram.eth_desc = d;
	var cmd = new XmlHttp();
	cmd.post('shell.cgi', 'action=execute&command='+escapeCGI(('nvram set eth_desc="'+d.replace(/["\\$`]/g, '\\$&')+'"\nnvram commit').replace(/\r/g, '')));
}
/* TOMATO64-REMOVE-END */

/* TOMATO64-BEGIN */

function get_wan(port) {
	var i, j, vlan, wan='';

	for (i = 1; i <= nvram.mwan_num; i++) {
		vlan='';
		j = (i > 1) ? i : '';

		/* the WAN's ports; older versions of the VLAN page wrote them without spaces */
		var ifaces = (nvram['wan'+j+'_ifnameX'] || '').replace(/(\d)(?=eth\d)/g, '$1 ');
/* TOMATO64-BONDING-BEGIN */
		ifaces = Bonds.expand(ifaces, Bonds.parse(nvram.bond_list));
/* TOMATO64-BONDING-END */
		ifaces = ifaces.split(' ');

		for (var k = 0; k < ifaces.length; ++k) {
			var m = ifaces[k].match(/^eth(\d+)(?:\.(\d+))?$/);
			if (m && m[1] == port) {
				if (m[2])
					vlan = '&nbsp;v'+m[2];
				wan += 'wan'+(i-1)+vlan+'<br>';
			}
		}
	}
	return wan;
}

function get_lan(port) {
	var i, j, vlan, ifaces, index, lan='';
/* TOMATO64-BONDING-BEGIN */
	var bonds = Bonds.parse(nvram.bond_list);

	if (Bonds.portBond(bonds, port) >= 0)
		lan = 'bond'+Bonds.portBond(bonds, port)+'<br>';
/* TOMATO64-BONDING-END */

	for (i = 0; i <= MAX_BRIDGE_ID; i++) {
		vlan='';
		j = (i > 0) ? i: '';

		ifaces = nvram['lan'+j+'_ifnames'].split(" ");
/* TOMATO64-BONDING-BEGIN */
		/* a bond stands in for its ports there */
		ifaces = Bonds.expand(nvram['lan'+j+'_ifnames'], bonds).split(' ');
/* TOMATO64-BONDING-END */

		for (index = 0; index < ifaces.length; ++index) {
			if(ifaces[index].includes('eth'+port)) {
				if(ifaces[index].includes('.')) {
					vlan = '&nbsp;v'+ifaces[index].split('.')[1];
				}
				lan += nvram['lan'+j+'_ifname']+vlan+'<br>';
			}
		}
	}
	return lan;
}

function ethstates() {
	var port = etherstates.port0;
	if (port == 'disabled')
		return 0;

	var state = [];
	var p;
	/* Devices with a lot of ports tag the table so the stylesheet can pack
	   the columns tight enough to keep the row on the page. Give every port
	   an equal share of the width so they spread evenly across it rather than
	   bunching up around the longest label; it only has to be set on the
	   first row, since the whole column follows it. */
	var compact = PortNames.usesCompactPorts();
	var colwidth = compact ? 'width:'+(100 / parseInt(stats.niccount, 10)).toFixed(2)+'%;' : '';
	var code ='<div class="section-title">Ethernet Ports State<\/div><div class="section"><table class="fields'+(compact ? ' ports-compact' : '')+'"><tr>';
	var code2 = '';

	for ((nvram.lan_invert==0) ? p = 0 : p = stats.niccount - 1; (nvram.lan_invert==0) ? p <= stats.niccount - 1 : p >= 0; (nvram.lan_invert==0) ? p++ : p--) {
		var labels = PortNames.getBothLabels(p);
		var portLabel = '';
		if (labels.custom) {
			portLabel = '<small class="port-label-custom">'+escapeHTML(labels.custom)+'<\/small><br>';
		}
		/* Show the internal ethX port name on non-x86_64 devices */
		var internal = 'eth'+p;
		if (labels.hardware != internal) {
			portLabel += '<small class="port-label-internal">'+internal+'<\/small><br>';
		}
		portLabel += '<b>'+labels.hardware+'<\/b>';
		code += '<td class="title indent2" style="'+colwidth+'vertical-align:bottom">'+portLabel+'<\/td>';
		var wan = get_wan(p);
		var lan = get_lan(p);
		code2 += '<td class="title indent2" style="vertical-align:top"><small class="port-wan-lan">'+wan+lan+'<\/small><\/td>';
	}

	code += '<td class="content"><\/td><\/tr><tr>';
	for ((nvram.lan_invert==0) ? p = 0 : p = stats.niccount - 1; (nvram.lan_invert==0) ? p <= stats.niccount - 1 : p >= 0; (nvram.lan_invert==0) ? p++ : p--) {
		port = eval('etherstates.port'+p);

		state = _ethstates(port);

		/* The speed text ("10000Mbps Full") is the widest thing in a column,
		   so let it wrap when packed tight instead of setting the width */
		code += '<td class="title indent2'+(compact ? ' port-icon' : '')+'"><img id="'+state[0]+'_'+p+'" src="'+state[0]+'.gif" alt=""><br>'+(stats.lan_desc == '1' ? (compact ? '<span class="port-speed">' : '<span style="white-space: nowrap;">')+state[1]+'</span>' : '')+'<\/td>';
	}

	code += '<\/tr><tr>'+code2;
	code += '<td class="content"><\/td><\/tr><tr><td class="title indent1" colspan="'+(parseInt(stats.niccount, 10) + 1)+'" style="text-align:right">&raquo; <a href="admin-port-labels.asp">Port Labels<\/a> | <a href="basic-network.asp">Configure ⚙️<\/a><\/td><\/tr><\/table><\/div>';
	E('ports').innerHTML = code;
}
/* TOMATO64-END */

function anon_enable() {
	if ((stats.anon_enable == '-1') || (stats.anon_answer == '0'))
		E('status-anonwarn').style.display = 'block';
	else
		E('status-anonwarn').style.display = 'none';
}

function show() {
	var uidx, u;

	visibility();
	ethstates();
	anon_enable();
	anon_update();

	c('cpu', stats.cpuload);
/* BCMARM-BEGIN */
	c('cpupercent', stats.cpupercent);
/* BCMARM-END */
/* RTNPLUS-BEGIN */
/* TOMATO64-WLTEMP-BEGIN */
	c('wlsense', stats.wlsense);
/* TOMATO64-WLTEMP-END */
/* RTNPLUS-END */
/* TOMATO64-BEGIN */
	c('cpumhz', stats.cpumhz);
	c('disk', stats.disk);
/* TOMATO64-END */
/* BCMARM-BEGIN */
	c('temps', stats.cputemp + 'C / ' + Math.round(stats.cputemp.slice(0, -1) * 1.8 + 32) + '°F');
/* BCMARM-END */
	c('uptime', stats.uptime);
	c('time', stats.time);
	c('memory', stats.memory);
	c('swap', stats.swap);
	elem.display('swap', stats.swap != '');
/* TOMATO64-REMOVE-BEGIN */
	c('nvram_stat', scaleSize(nvstat.size - nvstat.free)+' / '+scaleSize(nvstat.size)+' <small>('+((nvstat.size - nvstat.free) / nvstat.size * 100.0).toFixed(2)+'%)<\/small><div class="progress-wrapper"><div class="progress-container"><div class="progress-bar" style="background-color:'+setColor(((nvstat.size - nvstat.free) / nvstat.size * 100.0).toFixed(2))+';width:'+((nvstat.size - nvstat.free) / nvstat.size * 100.0).toFixed(2)+'%"><\/div><\/div><\/div>');
/* TOMATO64-REMOVE-END */
/* IPV6-BEGIN */
	c('ip6_duid', stats.ip6_duid);
	elem.display('ip6_duid', stats.ip6_duid != '');
	c('ip6_wan', stats.ip6_wan);
	elem.display('ip6_wan', stats.ip6_wan != '');
	c('ip6_wan_dns1', stats.ip6_wan_dns1);
	elem.display('ip6_wan_dns1', stats.ip6_wan_dns1 != '');
	c('ip6_wan_dns2', stats.ip6_wan_dns2);
	elem.display('ip6_wan_dns2', stats.ip6_wan_dns2 != '');
	for (var bridgeId = 0; bridgeId <= MAX_BRIDGE_ID; ++bridgeId) {
		var bridgeSuffix = (bridgeId == 0) ? '' : bridgeId.toString();
		var ip6Lan = 'ip6_lan'+bridgeSuffix;
		c(ip6Lan, stats[ip6Lan]);
		elem.display(ip6Lan, stats[ip6Lan] != '');
		c(ip6Lan+'_ll', stats[ip6Lan+'_ll']);
		elem.display(ip6Lan+'_ll', stats[ip6Lan+'_ll'] != '');
	}
/* IPV6-END */

	for (uidx = 1; uidx <= nvram.mwan_num; ++uidx) {
		u = (uidx > 1) ? uidx : '';

		if (nvram['wan'+u+'_proto'] == 'disabled') /* disabled? */
			elem.display('wan'+u+'-title', 'sesdiv_wan'+u, (nvram['wan'+u+'_proto'] != 'disabled'));

		c('wan'+u+'ip', stats.wanip[uidx - 1]);
		c('wan'+u+'netmask', stats.wannetmask[uidx - 1]);
		c('wan'+u+'gateway', stats.wangateway[uidx - 1]);
		c('wan'+u+'dns', stats.dns[uidx - 1]);
		c('wan'+u+'status', stats.wanstatus[uidx - 1]);
		c('wan'+u+'uptime', stats.wanuptime[uidx - 1]);

		elem.display('b'+u+'_dhcpc', show_dhcpc[uidx - 1]);
		E('b'+u+'_renew').disabled = 0;
		E('b'+u+'_release').disabled = 0;
		if (show_dhcpc[uidx - 1])
			c('wan'+u+'lease', stats.wanlease[uidx - 1]);

		elem.display('b'+u+'_codi', show_codi[uidx - 1]);
		if (show_codi[uidx - 1]) {
			E('b'+u+'_connect').disabled = (stats.wanup[uidx - 1] || (!stats.wanup[uidx - 1] && stats.wanstatus[uidx - 1].substring(3, 13) == 'Connecting'));
			E('b'+u+'_disconnect').disabled = (!stats.wanup[uidx - 1] && stats.wanstatus[uidx - 1].substring(3, 13) != 'Connecting');
		}

		elem.display('b'+u+'_multiwan', (nvram.mwan_num > 1 && nvram.mwan_cktime > 0 && stats.wanck_pause[uidx - 1] != 1));
		elem.display('wan'+u+'multiwan', (nvram.mwan_num > 1));
		c('wan'+u+'multiwan', '<div class="stats_mwan1">Weight '+stats.wanweight[uidx - 1]+'<\/div><div class="stats_mwan2">Watchdog '+((nvram.mwan_cktime > 0 && stats.wanck_pause[uidx - 1] != 1) ? 'enabled, check time: '+(nvram.mwan_cktime / 60)+' minute(s)' : '<b>disabled<\/b>')+'<\/div>');
	}

	for (var uidx = 0; uidx < wl_ifaces.length; ++uidx) {
		if (wl_sunit(uidx) < 0) {
			/* warn against unsecured wifi */
			if (nvram['wl'+wl_fface(uidx)+'_radio'] == '1' && wlstats[uidx].radio && nvram['wl'+wl_fface(uidx)+'_net_mode'] != 'disabled' && nvram['wl'+wl_fface(uidx)+'_security_mode'] == 'disabled' && nvram['wl'+wl_fface(uidx)+'_mode'] == 'ap')
				E('status-wifiwarn').style.display = 'block';
			else
				E('status-wifiwarn').style.display = 'none';

/* BCM53XX-BEGIN */
			/* that was about wl.ko's own, unused, settings */
			if (mac80211)
				E('status-wifiwarn').style.display = 'none';
/* BCM53XX-END */
			c('radio'+uidx, (wlstats[uidx].radio ? 'Enabled' : '<b>Disabled<\/b>'));

			elem.display('b_wl'+uidx+'_enable', 'b_wl'+uidx+'_disable', show_radio[uidx]);
			if (show_radio[uidx]) {
				E('b_wl'+uidx+'_enable').disabled = wlstats[uidx].radio;
				E('b_wl'+uidx+'_disable').disabled = !wlstats[uidx].radio;
			}
			c('channel'+uidx, stats.channel[uidx]);
			if (nphy)
				c('nbw'+uidx, wlstats[uidx].nbw);

/* BCM53XX-BEGIN */
			if (!mac80211) {
			c('rate'+uidx, wlstats[uidx].rate);
			elem.display('rate'+uidx, (show_radio[uidx] && wlstats[uidx].rate));

			c('interference'+uidx, stats.interference[uidx]);
			elem.display('interference'+uidx, (wlstats[uidx].radio && stats.interference[uidx] != ''));
			}
/* BCM53XX-END */

			if (wlstats[uidx].client) {
				c('rssi'+uidx, wlstats[uidx].rssi || '');
				c('noise'+uidx, wlstats[uidx].noise || '');
				c('qual'+uidx, stats.qual[uidx] || '');
			}
		}
		else {
				/* do not display any virtual interface linked to the chip/frequency that is disabled */
				if (!wlstats[uidx].radio) /* disabled? */
/* TOMATO64-REMOVE-BEGIN */
					elem.display('wl'+wl_fface(uidx)+'-title', 'sesdiv_wl_'+wl_fface(uidx), wlstats[uidx].radio);
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
					elem.display('wl'+wl_sid(uidx)+'-title', 'sesdiv_wl_'+wl_sid(uidx), wlstats[uidx].radio);
/* TOMATO64-END */
		}
		c('ifstatus'+uidx, wlstats[uidx].ifstatus || '');
	}
}

function earlyInit() {
	insOvl();
}

function init() {
	var c, u;
	if (((c = cookie.get(cprefix+'_system_vis')) != null) && (c != '1'))
		toggleVisibility(cprefix, 'system');

	for (var uidx = 1; uidx <= nvram.mwan_num; ++uidx) {
		u = (uidx > 1) ? uidx : '';
		if (((c = cookie.get(cprefix+'_wan'+u+'_vis')) != null) && (c != '1'))
			toggleVisibility(cprefix, 'wan'+u);
	}

	if (((c = cookie.get(cprefix+'_lan_vis')) != null) && (c != '1'))
		toggleVisibility(cprefix, 'lan');

	for (var uidx = 0; uidx < wl_ifaces.length; ++uidx) {
/* TOMATO64-REMOVE-BEGIN */
		u = wl_fface(uidx);
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
		u = wl_sid(uidx);
/* TOMATO64-END */
		if (((c = cookie.get(cprefix+'_wl_'+u+'_vis')) != null) && (c != '1'))
			toggleVisibility(cprefix, 'wl_'+u);
	}
/* USB-BEGIN */
	foreach_wwan(function(i) {
		if (((c = cookie.get(cprefix+'_wwan'+i+'_vis')) != null) && (c != '1'))
			toggleVisibility(cprefix, 'wwan'+i);

		E('WWANStatus'+i+'_overall').style.display = 'block';
		updateWWANTimers[i - 1].initPage(3000, 30);
	});
/* USB-END */
	for (var uidx = 1; uidx <= nvram.mwan_num; uidx++) {
		if (!customStatusTimers[uidx - 1])
			continue;

		customStatusTimers[uidx - 1].initPage(1000, 15);
	}

	ref.initPage(1000, 5);

	eventHandler();
	show();
}
</script>
</head>

<body onload="init()">
<form id="t_fom" method="post" action="tomato.cgi">
<table id="container">
<tr><td colspan="2" id="header">
	<div class="title"><a href="/">Tomato64</a></div>
	<div class="version">Version <% version(); %> on <% nv("t_model_name"); %></div>
</td></tr>
<tr id="body"><td id="navi"><script>navi()</script></td>
<td id="content">
<div id="ident"><% ident(); %> | <script>wikiLink();</script></div>

<!-- / / / -->

<input type="hidden" name="_nextpage" value="status-overview.asp">
<input type="hidden" name="_service" value="">
<input type="hidden" name="_nextwait" value="5">
<input type="hidden" name="_sleep" value="5">
<input type="hidden" name="exec" value="">
<input type="hidden" name="prefix" value="">
<input type="hidden" name="enable" value="">
<input type="hidden" name="_wl_unit" value="">

<!-- / / / -->

<div style="display:none" id="status-wifiwarn">
	<div class="section-title">!! Warning: Wifi Security Disabled !!</div>
	<div class="section-centered"> The Wifi Radios are <b>Enabled</b> without having a <b>Wifi Password</b> set.
	<br><b>Please make sure to <a href="basic-network.asp">Set a Wifi Password</a></b></div>
</div>

<div style="display:none" id="status-nversion"></div>

<div style="display:none" id="status-anonwarn">
	<div class="section-title">!! Attention !!</div>
	<div class="section-centered">You did not configure <b>TomatoAnon project</b> setting.
	<br>Please go to <a href="admin-tomatoanon.asp">TomatoAnon configuration page</a> and make a choice.</div>
</div>

<!-- / / / -->

<div class="section-title" id="sesdiv_system-title">System <small><i><a href="javascript:toggleVisibility(cprefix,'system');" id="toggleLink-system" class="hide"><span id="sesdiv_system_showhide">(Hide)</span></a></i></small></div>
<div class="section" id="sesdiv_system">
<script>
	createFieldTable('', [
		{ title: 'Name', text: nvram.router_name },
		{ title: 'Model', text: nvram.t_model_name },
/* TOMATO64-REMOVE-BEGIN */
		{ title: 'Bootloader (CFE)', text: stats.cfeversion },
/* TOMATO64-REMOVE-END */
		{ title: 'Chipset', text: stats.systemtype },
/* TOMATO64-BEGIN */
		{ title: 'CPU', text: stats.cpumodel },
		{ title: 'CPU Cores', text: stats.cpucount },
		{ title: 'CPU Frequency', rid: 'cpumhz', text: stats.cpumhz, hidden: (stats.cpumhz == '') },
/* TOMATO64-END */
/* TOMATO64-REMOVE-BEGIN */
/* BCMARM-BEGIN */
		{ title: 'CPU Frequency', text: stats.cpumhz, suffix: ' <small>(dual-core)<\/small>' },
/* BCMARM-END */
/* BCMARM-NO-BEGIN */
		{ title: 'CPU Frequency', text: stats.cpumhz },
/* BCMARM-NO-END */
		{ title: 'Flash Size', text: stats.flashsize },
/* TOMATO64-REMOVE-END */
		null,
		{ title: 'Time', rid: 'time', text: stats.time },
		{ title: 'Uptime', rid: 'uptime', text: stats.uptime },
		{ title: 'CPU Load <small>(1 / 5 / 15 mins)<\/small>', rid: 'cpu', text: stats.cpuload },
/* BCMARM-BEGIN */
		{ title: 'CPU Usage', rid: 'cpupercent', text: stats.cpupercent },
/* BCMARM-END */
		{ title: 'Used / Total RAM', rid: 'memory', text: stats.memory },
		{ title: 'Used / Total Swap', rid: 'swap', text: stats.swap, hidden: (stats.swap == '') },
/* TOMATO64-BEGIN */
		{ title: 'Used / Total Disk', rid: 'disk', text: stats.disk },
/* TOMATO64-END */
/* TOMATO64-REMOVE-BEGIN */
		{ title: 'Used / Total NVRAM', rid: 'nvram_stat', text: scaleSize(nvstat.size - nvstat.free)+' / '+scaleSize(nvstat.size)+' <small>('+((nvstat.size - nvstat.free) / nvstat.size * 100.0).toFixed(2)+'%)<\/small><div class="progress-wrapper"><div class="progress-container"><div class="progress-bar" style="background-color:'+setColor(((nvstat.size - nvstat.free) / nvstat.size * 100.0).toFixed(2))+';width:'+((nvstat.size - nvstat.free) / nvstat.size * 100.0).toFixed(2)+'%"><\/div><\/div><\/div>' }
/* TOMATO64-REMOVE-END */
/* BCMARM-BEGIN */
/* TOMATO64-REMOVE-BEGIN */
		,null,
		{ title: 'CPU Temperature', rid: 'temps', text: stats.cputemp + 'C / ' + Math.round(stats.cputemp.slice(0, -1) * 1.8 + 32) + '°F' }
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
		null,
		{ title: 'CPU Temperature', rid: 'temps', text: stats.cputemp + 'C / ' + Math.round(stats.cputemp.slice(0, -1) * 1.8 + 32) + '°F', hidden: (stats.cputemp == '' || stats.cputemp == '°') }
/* TOMATO64-END */
/* BCMARM-END */
/* RTNPLUS-BEGIN */
/* BCMARM-NO-BEGIN */
		,null
/* BCMARM-NO-END */
/* TOMATO64-WLTEMP-BEGIN */
		,{ title: 'Wireless Temperature', rid: 'wlsense', text: stats.wlsense }
/* TOMATO64-WLTEMP-END */
/* RTNPLUS-END */
	]);
</script>
</div>

<!-- / / / -->

<div id="ports"></div>

<!-- / / / -->

<script>
/* USB-BEGIN */
	foreach_wwan(function(i) {
		W('<div id="WWANStatus'+i+'_overall" style="display:none;">');
		W('<div class="section-title" id="wwan'+i+'-title">WWAN'+(updateWWANTimers > 1 ? i : '')+' Modem Status <small><i><a href="javascript:toggleVisibility(cprefix,\'wwan'+i+'\');" id="toggleLink-wwan'+i+'" class="hide"><span id="sesdiv_wwan'+i+'_showhide">(Hide)<\/span><\/a><\/i><\/small><\/div>');
		W('<div class="section" id="sesdiv_wwan'+i+'">');
		W('<div id="WWANStatus'+i+'">');
		W('<div class="fields">Please wait... Initial refresh... &nbsp; <img src="spin.svg" alt="" style="vertical-align:middle"><\/div>');
		W('<\/div><\/div><\/div>');
	});
/* USB-END */
	for (var uidx = 1; uidx <= nvram.mwan_num; ++uidx) {
		u = (uidx > 1) ? uidx : '';
		W('<div class="section-title" id="wan'+u+'-title">WAN'+(uidx - 1)+' <small><i><a href="javascript:toggleVisibility(cprefix,\'wan'+u+'\');" id="toggleLink-wan'+u+'" class="hide"><span id="sesdiv_wan'+u+'_showhide">(Hide)<\/span><\/a><\/i><\/small><\/div>');
		W('<div class="section" id="sesdiv_wan'+u+'">');
		createFieldTable('', [
			{ title: 'MAC Address', text: nvram['wan'+u+'_hwaddr'] },
			{ title: 'Connection Type', text: { 'dhcp':'DHCP','static':'Static IP','pppoe':'PPPoE','pptp':'PPTP','l2tp':'L2TP'
/* USB-BEGIN */
			                                    ,'ppp3g':'3G Modem','lte':'4G/LTE'
/* USB-END */
			} [nvram['wan'+u+'_proto']] || '-' },
			{ title: 'IP Address', rid: 'wan'+u+'ip', text: stats.wanip[uidx - 1] },
			{ title: 'Subnet Mask', rid: 'wan'+u+'netmask', text: stats.wannetmask[uidx - 1] },
			{ title: 'Gateway', rid: 'wan'+u+'gateway', text: stats.wangateway[uidx - 1] },
/* IPV6-BEGIN */
			{ title: 'IPv6 DUID', rid: 'ip6_duid', text: stats.ip6_duid, hidden: (stats.ip6_duid == '') },
			{ title: 'IPv6 Address', rid: 'ip6_wan', text: stats.ip6_wan, hidden: (stats.ip6_wan == '') },
			{ title: 'IPv6 DNS1', rid: 'ip6_wan_dns1', text: stats.ip6_wan_dns1, hidden: (stats.ip6_wan_dns1 == '') },
			{ title: 'IPv6 DNS2', rid: 'ip6_wan_dns2', text: stats.ip6_wan_dns2, hidden: (stats.ip6_wan_dns2 == '') },
/* IPV6-END */
			{ title: 'DNS', rid: 'wan'+u+'dns', text: stats.dns[uidx - 1] },
			{ title: 'MTU', text: nvram['wan'+u+'_run_mtu'] },
			null,
			{ title: 'Status', rid: 'wan'+u+'status', text: stats.wanstatus[uidx - 1] },
			{ title: 'MultiWAN Status', rid: 'wan'+u+'multiwan', text: stats.wanweight[uidx - 1] },
			{ title: 'Connection Uptime', rid: 'wan'+u+'uptime', text: stats.wanuptime[uidx - 1] },
			{ title: 'Remaining Lease Time', rid: 'wan'+u+'lease', text: stats.wanlease[uidx - 1], ignore: !show_dhcpc[uidx - 1] }
/* USB-BEGIN */
			, { text: 'Please wait... Initial refresh... &nbsp; <img src="spin.svg" alt="" style="vertical-align:middle">', rid: "WanCustomStatus"+u, ignore: !customStatusTimers[uidx - 1] }
/* USB-END */
		]);
		W('<span id="b'+u+'_dhcpc" style="display:none">');
		W('<input type="button" class="status-controls" onclick="dhcpc(\'renew\',\''+u+'\')" value="Renew" id="b'+u+'_renew"> &nbsp;');
		W('<input type="button" class="status-controls" onclick="dhcpc(\'release\',\''+u+'\')" value="Release" id="b'+u+'_release"> &nbsp;');
		W('<\/span>');
		W('<span id="b'+u+'_codi" style="display:none">');
		W('<input type="button" class="status-controls" onclick="wan_connect('+uidx+')" value="Connect" id="b'+u+'_connect"> &nbsp;');
		W('<input type="button" class="status-controls" onclick="wan_disconnect('+uidx+')" value="Disconnect" id="b'+u+'_disconnect"> &nbsp;');
		W('<\/span>');
		W('<span id="b'+u+'_multiwan" style="display:none">');
		W('<input type="button" class="status-controls" onclick="watchdog_check(\''+u+'\')" value="Force Check" id="b'+u+'_check" title="Force MultiWAN availability check">');
		W('<\/span>');
		W('<\/div>');
	}
</script>

<!-- / / / -->

<div class="section-title" id="sesdiv_lan-title">LAN <small><i><a href="javascript:toggleVisibility(cprefix,'lan');" id="toggleLink-lan" class="hide"><span id="sesdiv_lan_showhide">(Hide)</span></a></i></small></div>
<div class="section" id="sesdiv_lan">
<script>
	var s = '';
	var t = '';
	for (var i = 0 ; i <= MAX_BRIDGE_ID ; i++) {
		var j = (i == 0) ? '' : i.toString();
		if (nvram['lan'+j+'_ifname'].length > 0) {
			var l2Only = (nvram['lan'+j+'_ipaddr'] == '0.0.0.0');
			if (!l2Only && (nvram['lan'+j+'_proto'] == 'dhcp')) {
				var dhcpStart = fixIP(nvram['dhcpd'+j+'_startip']);
				var dhcpEnd = fixIP(nvram['dhcpd'+j+'_endip']);
				if (!dhcpStart || !dhcpEnd) {
					var x = nvram['lan'+j+'_ipaddr'].split('.').splice(0, 3).join('.')+'.';
					dhcpStart = x + 2;
					dhcpEnd = x + 50;
				}
				s += ((s.length > 0) && (s.charAt(s.length - 1) != ' ')) ? '<br>' : '';
				s += '<b>br'+i+'<\/b> (LAN'+i+') - '+dhcpStart+' - '+dhcpEnd;
			}
			else {
				s += ((s.length > 0) && (s.charAt(s.length - 1) != ' ')) ? '<br>' : '';
				s += '<b>br'+i+'<\/b> (LAN'+i+') - '+(l2Only ? 'Disabled (L2 only)' : 'Disabled');
			}
			t += ((t.length > 0) && (t.charAt(t.length - 1) != ' ')) ? '<br>' : '';
			t += '<b>br'+i+'<\/b> (LAN'+i+') - ';
			if (l2Only)
				t += 'L2 only';
			else {
				t += nvram['lan'+j+'_ipaddr'];
				if (fixIP(nvram['lan'+j+'_netmask']))
					t += '/'+numberOfBitsOnNetMask(nvram['lan'+j+'_netmask']);
			}
		}
	}

	var lanFields = [
		{ title: 'Router MAC Address', text: nvram.lan_hwaddr },
		{ title: 'Router IP Addresses', text: t },
		{ title: 'Gateway', text: nvram.lan_gateway, ignore: nvram.wan_proto != 'disabled' }
	];
/* IPV6-BEGIN */
	for (var i = 0 ; i <= MAX_BRIDGE_ID; i++) {
		var j = (i == 0) ? '' : i.toString();
		var ip6Rid = 'ip6_lan'+j;
		var ip6LlRid = ip6Rid+'_ll';
		var ip6Address = stats[ip6Rid] || '';
		var ip6LlAddress = stats[ip6LlRid] || '';
		var l2Only = (nvram['lan'+j+'_ipaddr'] == '0.0.0.0');
		var title = 'LAN'+j+' (br'+i+') IPv6';

		lanFields.push({ title: title+' Address', rid: ip6Rid, text: ip6Address, hidden: (ip6Address == '') || l2Only });
		lanFields.push({ title: title+' LL Address', rid: ip6LlRid, text: ip6LlAddress, hidden: (ip6LlAddress == '') || l2Only });
	}
/* IPV6-END */
	lanFields.push(
		{ title: 'DNS', rid: 'dns', text: nvram.wan_dns, ignore: nvram.wan_proto != 'disabled' },
		{ title: 'DHCP', text: s }
	);
	createFieldTable('', lanFields);
</script>
</div>

<!-- / / / -->

<script>
	for (var uidx = 0; uidx < wl_ifaces.length; ++uidx) {
		u = wl_fface(uidx);
/* TOMATO64-REMOVE-BEGIN */
		W('<div class="section-title" id="wl'+u+'-title">Wireless');
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
		var sid = wl_sid(uidx);
		W('<div class="section-title" id="wl'+sid+'-title">Wireless');
/* TOMATO64-END */
		if (wl_ifaces.length > 0)
			W(' '+wl_display_ifname(uidx));

/* TOMATO64-REMOVE-BEGIN */
		W(' <small><i><a href="javascript:toggleVisibility(cprefix,\'wl_'+u+'\');" id="toggleLink-wl_'+u+'" class="hide"><span id="sesdiv_wl_'+u+'_showhide">(Hide)<\/span><\/a><\/i><\/small>');
		W('<\/div>');
		W('<div class="section" id="sesdiv_wl_'+u+'">');
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
		W(' <small><i><a href="javascript:toggleVisibility(cprefix,\'wl_'+sid+'\');" id="toggleLink-wl_'+sid+'" class="hide"><span id="sesdiv_wl_'+sid+'_showhide">(Hide)<\/span><\/a><\/i><\/small>');
		W('<\/div>');
		W('<div class="section" id="sesdiv_wl_'+sid+'">');
/* TOMATO64-END */
		var sec = auth[nvram['wl'+u+'_security_mode']]+'';
		if (sec.indexOf('WPA') != -1)
			sec += ' + '+enc[nvram['wl'+u+'_crypto']];

		var wmode = wmo[nvram['wl'+u+'_mode']]+'';
		if ((nvram['wl'+u+'_mode'] == 'ap') && (nvram['wl'+u+'_wds_enable'] * 1))
			wmode += ' + WDS';

		createFieldTable('', [
/* BCM53XX-BEGIN */
			...(mac80211 ? [
/* BCM53XX-END */
			{ title: 'MAC Address', text: wl_ifaces[uidx][5] },
			{ title: 'Wireless Mode', text: wl_info[uidx][0] },
			{ title: 'Wireless Network Mode', text: wl_info[uidx][2], ignore: (wl_sunit(uidx) >= 0) },
/* BCM53XX-BEGIN */
			] : [
			{ title: 'MAC Address', text: nvram['wl'+u+'_hwaddr'] },
			{ title: 'Wireless Mode', text: wmode },
			{ title: 'Wireless Network Mode', text: bgmo[nvram['wl'+u+'_net_mode']], ignore: (wl_sunit(uidx) >= 0) },
			]),
/* BCM53XX-END */
			{ title: 'Interface Status', rid: 'ifstatus'+uidx, text: wlstats[uidx].ifstatus },
			{ title: 'Radio', rid: 'radio'+uidx, text: (wlstats[uidx].radio == 0) ? '<b>Disabled<\/b>' : 'Enabled', ignore: (wl_sunit(uidx) >= 0) },
/* BCM53XX-BEGIN */
			...(mac80211 ? [
/* BCM53XX-END */
			{ title: 'SSID', text: wl_ifaces[uidx][4] },
			{ title: 'Broadcast', text: (wl_info[uidx][5] == 1) ? 'Enabled' : '<b>Disabled<\/b>', ignore: (wl_info[uidx][0] != 'Access Point') },
			{ title: 'Security', text: wl_info[uidx][1] },
/* BCM53XX-BEGIN */
			] : [
			{ title: 'SSID', text: nvram['wl'+u+'_ssid'] },
			{ title: 'Broadcast', text: (nvram['wl'+u+'_closed'] == 0) ? 'Enabled' : '<b>Disabled<\/b>', ignore: (nvram['wl'+u+'_mode'] != 'ap') },
			{ title: 'Security', text: sec },
			]),
/* BCM53XX-END */
			{ title: 'Control Channel', rid: 'channel'+uidx, text: stats.channel[uidx], ignore: (wl_sunit(uidx) >= 0) },
/* RTNPLUS-BEGIN */
/* BCM53XX-BEGIN */
			/* b43-next does not report it */
			...(mac80211 ? [] : [
/* BCM53XX-END */
			{ title: 'Control Sideband', rid: 'ctrlsb'+uidx, text: wlstats[uidx].ctrlsb, ignore: ((!nphy) || (wl_sunit(uidx) >= 0)) },
/* BCM53XX-BEGIN */
			]),
/* BCM53XX-END */
/* RTNPLUS-END */
/* BCM53XX-BEGIN */
			...(mac80211 ? [
/* BCM53XX-END */
			{ title: 'Channel Width', rid: 'nbw'+uidx, text: wl_info[uidx][3], ignore: (wl_sunit(uidx) >= 0) },
			{ title: 'QR code', rid: 'qr-code'+uidx, text: '<a href="tools-qr.asp?wl='+wl_ifaces[uidx][0]+'"><span class="qriconsvg">&nbsp;<\/span><\/a>', ignore: (wl_ifaces[uidx][8] != 'ap') },
/* BCM53XX-BEGIN */
			] : [
			{ title: 'Channel Width', rid: 'nbw'+uidx, text: wlstats[uidx].nbw, ignore: ((!nphy) || (wl_sunit(uidx) >= 0)) },
			{ title: 'Interference Level', rid: 'interference'+uidx, text: stats.interference[uidx], ignore: (wl_sunit(uidx) >= 0) },
			{ title: 'Rate', rid: 'rate'+uidx, text: wlstats[uidx].rate, ignore: (wl_sunit(uidx) >= 0) },
/* QRCODE-BEGIN */
			{ title: 'QR code', rid: 'qr-code'+uidx, text: '<a href="tools-qr.asp?wl='+wl_unit(uidx)+(wl_sunit(uidx) >= 0 ? '.'+wl_sunit(uidx) : '')+'"><span class="qriconsvg">&nbsp;<\/span><\/a>' },
/* QRCODE-END */
			]),
/* BCM53XX-END */
			{ title: 'RSSI', rid: 'rssi'+uidx, text: wlstats[uidx].rssi || '', ignore: ((!wlstats[uidx].client) || (wl_sunit(uidx) >= 0)) },
			{ title: 'Noise', rid: 'noise'+uidx, text: wlstats[uidx].noise || '', ignore: ((!wlstats[uidx].client) || (wl_sunit(uidx) >= 0)) },
			{ title: 'Signal Quality', rid: 'qual'+uidx, text: stats.qual[uidx] || '', ignore: ((!wlstats[uidx].client) || (wl_sunit(uidx) >= 0)) }
		]);

		W('<input type="button" class="status-controls" onclick="wlenable('+uidx+', 1)" id="b_wl'+uidx+'_enable" title="Enable temporary this WL (up to the router\'s reboot)" value="Enable" style="display:none">');
		W('<input type="button" class="status-controls" onclick="wlenable('+uidx+', 0)" id="b_wl'+uidx+'_disable" title="Disable temporary this WL (up to the router\'s reboot)" value="Disable" style="display:none">');
		W('<\/div>');
	}
</script>

<!-- / / / -->

<div id="footer">
	<script>genStdRefresh(1,0,'onRefToggle()');</script>
</div>

</td></tr>
</table>
<script>earlyInit();</script>
</form>
</body>
</html>
