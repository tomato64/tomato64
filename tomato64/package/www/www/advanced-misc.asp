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
<title>[<% ident(); %>] Advanced: Miscellaneous</title>
<link rel="stylesheet" type="text/css" href="tomato.css?r=@GIT_HASH@">
<% css(); %>
<script src="tomato.js?r=@GIT_HASH@"></script>

<script>

/* TOMATO64-REMOVE-BEGIN */
//	<% nvram("t_features,wait_time,wan_speed,jumbo_frame_enable,jumbo_frame_size,ctf_disable,bcmnat_disable,porthealth_cfg"); %>
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
//	<% nvram("t_features,wait_time,wan_speed,jumbo_frame_enable,jumbo_frame_size,ctf_disable,bcmnat_disable,zram_enable,zram_size,zram_priority,zram_comp_algo,cpu_governor,bcm53xx_wifi,t_model_name"); %>
//	<% cpufreq(); %>
/* TOMATO64-END */

et1000 = features('1000et');

/* TOMATO64-REMOVE-BEGIN */
/* BCMARM-BEGIN */
function _phTrim(s) {
	return (s || '').replace(/^\s+|\s+$/g, '');
}

function _phCfg() {
	var cfg = nvram.porthealth_cfg || '';
	var o = { enable: 0, mode: 'monitor', max: 10, hold: 180, cache: 900, ift: 'l' };
	var parts, i, kv, k, v;

	cfg = _phTrim(cfg);
	if (cfg.length == 0) return o;

	parts = cfg.split(',');
	for (i = 0; i < parts.length; ++i) {
		kv = parts[i].split('=');
		if (kv.length < 2) continue;
		k = _phTrim(kv[0]);
		v = _phTrim(kv.slice(1).join('='));
		if (k == 'enable') o.enable = (v == '1') ? 1 : 0;
		else if (k == 'mode') o.mode = v;
		else if (k == 'max') o.max = v * 1;
		else if (k == 'hold') o.hold = v * 1;
		else if (k == 'cache') o.cache = v * 1;
		else if (k == 'if') o.ift = v;
	}

	if ((o.mode != 'monitor') && (o.mode != 'recover') && (o.mode != 'disable')) o.mode = 'monitor';
	if ((o.ift != 'l') && (o.ift != 'w') && (o.ift != 'a')) o.ift = 'l';
	o.max = fixInt(o.max, 1, 100000, 10);
	o.hold = fixInt(o.hold, 1, 86400, 180);
	o.cache = fixInt(o.cache, 0, 86400, 900);

	return o;
}
/* BCMARM-END */
/* TOMATO64-REMOVE-END */

function verifyFields(focused, quiet) {
	E('_jumbo_frame_size').disabled = !E('_f_jumbo_frame_enable').checked;
/* TOMATO64-REMOVE-BEGIN */
/* BCMARM-BEGIN */
	if (!v_range(E('_f_porthealth_max'), quiet, 1, 100000)) return 0;
	if (!v_range(E('_f_porthealth_hold'), quiet, 1, 86400)) return 0;
	if (!v_range(E('_f_porthealth_cache'), quiet, 0, 86400)) return 0;
/* BCMARM-END */
/* TOMATO64-REMOVE-END */

/* TOMATO64-BEGIN */
	var e = E('_f_zram_enable').checked;
	E('_zram_size').disabled = !e;
	E('_zram_priority').disabled = !e;
	E('_zram_comp_algo').disabled = !e;
/* TOMATO64-END */

	return 1;
}

function save() {
	var fom = E('t_fom');
/* TOMATO64-REMOVE-BEGIN */
/* BCMARM-BEGIN */
	var ph;

	if (!verifyFields(null, 0))
		return;
/* BCMARM-END */
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
	if (!verifyFields(null, 0))
		return;
/* TOMATO64-END */
	fom.jumbo_frame_enable.value = E('_f_jumbo_frame_enable').checked ? 1 : 0;
/* CTF-BEGIN */
	fom.ctf_disable.value = E('_f_ctf_disable').checked ? 0 : 1;
/* CTF-END */
/* BCMNAT-BEGIN */
	fom.bcmnat_disable.value = E('_f_bcmnat_disable').checked ? 0 : 1;
/* BCMNAT-END */
/* TOMATO64-BEGIN */
	fom.zram_enable.value = E('_f_zram_enable').checked ? 1 : 0;
/* TOMATO64-END */
/* TOMATO64-REMOVE-BEGIN */
/* BCMARM-BEGIN */
	/* Port Health */
	ph = {
		enable: E('_f_porthealth_enable').checked ? 1 : 0,
		mode: E('_f_porthealth_mode').value,
		max: E('_f_porthealth_max').value,
		hold: E('_f_porthealth_hold').value,
		cache: E('_f_porthealth_cache').value,
		ift: E('_f_porthealth_if').value
	};
	fom.porthealth_cfg.value = 'enable=' + (ph.enable ? 1 : 0) +
		',mode=' + ph.mode +
		',max=' + ph.max +
		',hold=' + ph.hold +
		',cache=' + ph.cache +
		',if=' + ph.ift;
/* BCMARM-END */
/* TOMATO64-REMOVE-END */

	if ((fom.wan_speed.value != nvram.wan_speed) ||
/* CTF-BEGIN */
	    (fom.ctf_disable.value != nvram.ctf_disable) ||
/* CTF-END */
/* BCMNAT-BEGIN */
	    (fom.bcmnat_disable.value != nvram.bcmnat_disable) ||
/* BCMNAT-END */
	    (fom.jumbo_frame_enable.value != nvram.jumbo_frame_enable) ||
/* TOMATO64-REMOVE-BEGIN */
	    (fom.jumbo_frame_size.value != nvram.jumbo_frame_size)) {
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
	    (fom.jumbo_frame_size.value != nvram.jumbo_frame_size) ||
	    (fom.zram_enable.value != nvram.zram_enable) ||
	    (fom.zram_size.value != nvram.zram_size) ||
	    (fom.zram_priority.value != nvram.zram_priority) ||
	    (fom.zram_comp_algo.value != nvram.zram_comp_algo)
/* BCM53XX-BEGIN */
	    || (fom.bcm53xx_wifi && fom.bcm53xx_wifi.value != nvram.bcm53xx_wifi)
/* BCM53XX-END */
	    ) {
/* TOMATO64-END */
		if (confirm("Router must be rebooted to apply changed settings. Reboot now? (and commit changes to NVRAM)")) {
			fom._reboot.value = 1;
			form.submit(fom, 0);
		}
		else { /* countinue without reboot (user wants it that way) */
			form.submit(fom, 1);
		}
	}
	else { /* continue without reboot */
/* TOMATO64-BEGIN */
		if (typeof cpufreq !== 'undefined' && cpufreq.supported && fom.cpu_governor.value != (nvram.cpu_governor || cpufreq.current_governor)) {
			fom._service.value = 'cpufreq-restart';
			/* ajax save — update the "Current: X" label and cached state so
			   subsequent saves compare against the new value and the UI reflects
			   reality without a manual refresh. The cpufreq-restart service writes
			   sysfs immediately, so this optimistic update matches actual state by
			   the time xhr returns. */
			var newGov = fom.cpu_governor.value;
			var cur = E('_cpu_governor_current');
			if (cur) cur.innerHTML = newGov;
			cpufreq.current_governor = newGov;
			nvram.cpu_governor = newGov;
		}
/* TOMATO64-END */
		form.submit(fom, 1);
	}
}
</script>
</head>

<body>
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

<input type="hidden" name="_nextpage" value="advanced-misc.asp">
<input type="hidden" name="_reboot" value="0">
/* TOMATO64-REMOVE-BEGIN */
<!-- BCMARM-BEGIN -->
<input type="hidden" name="_service" value="porthealth-restart">
<!-- BCMARM-END -->
/* TOMATO64-REMOVE-END */
<input type="hidden" name="jumbo_frame_enable">
<!-- CTF-BEGIN -->
<input type="hidden" name="ctf_disable">
<!-- CTF-END -->
<!-- BCMNAT-BEGIN -->
<input type="hidden" name="bcmnat_disable">
<!-- BCMNAT-END -->
<!-- TOMATO64-BEGIN -->
<input type="hidden" name="_service" value="">
<input type="hidden" name="zram_enable">
<!-- TOMATO64-END -->
/* TOMATO64-REMOVE-BEGIN */
<!-- BCMARM-BEGIN -->
<input type="hidden" name="porthealth_cfg">
<!-- BCMARM-END -->
/* TOMATO64-REMOVE-END */

<!-- / / / -->

<div class="section-title">Miscellaneous</div>
<div class="section">
	<script>
/* TOMATO64-REMOVE-BEGIN */
/* BCMARM-BEGIN */
		ph = _phCfg();
/* BCMARM-END */
/* TOMATO64-REMOVE-END */
		a = [];
		for (i = 3; i <= 20; ++i) a.push([i, i + ' seconds']);
		createFieldTable('', [
			{ title: 'Boot Wait Time *', name: 'wait_time', type: 'select', options: a, value: fixInt(nvram.wait_time, 3, 20, 3) },
			{ title: 'WAN Port Speed *', name: 'wan_speed', type: 'select', options: [[0,'10Mbps Full'],[1,'10Mbps Half'],[2,'100Mbps Full'],[3,'100Mbps Half'],[4,'Autonegotiation']], value: nvram.wan_speed },
			null,
/* CTF-BEGIN */
			{ title: 'CTF (Cut-Through Forwarding)<br>and HW acceleration', name: 'f_ctf_disable', type: 'checkbox', value: nvram.ctf_disable != '1', suffix: ' <small>disables QoS and BW Limiter!<\/small>' },
			null,
/* CTF-END */
/* BCMNAT-BEGIN */
			{ title: 'Broadcom FastNAT (bcm_nat)', name: 'f_bcmnat_disable', type: 'checkbox', value: nvram.bcmnat_disable != '1', suffix: ' <small>disables BW Limiter; using QoS or Access Restriction disables this module!<\/small>' },
/* BCMNAT-END */
			{ title: 'Enable Jumbo Frames *', name: 'f_jumbo_frame_enable', type: 'checkbox', value: nvram.jumbo_frame_enable != '0', hidden: !et1000 },
			{ title: 'Jumbo Frame Size *', name: 'jumbo_frame_size', type: 'text', maxlen: 4, size: 6, value: fixInt(nvram.jumbo_frame_size, 1, 9720, 2000),
				suffix: ' <small>Bytes (range: 1 - 9720; default: 2000)<\/small>', hidden: !et1000 }
/* TOMATO64-REMOVE-BEGIN */
/* BCMARM-BEGIN */
			,null,
			{ title: 'Port Health', text: '<small>Monitors switch ports 0-4; VLAN role comes from robocfg show.<\/small>' },
			{ title: 'Enable', name: 'f_porthealth_enable', type: 'checkbox', value: ph.enable == 1 },
			{ title: 'Mode', name: 'f_porthealth_mode', type: 'select', value: ph.mode, options: [['monitor','Monitor (log only)'],['recover','Recover (step down speed)'],['disable','Disable port']] },
			{ title: 'Ports', name: 'f_porthealth_if', type: 'select', value: ph.ift, options: [['l','LAN only'],['w','WAN only'],['a', 'LAN + WAN']] },
			{ title: 'Max Errors / Minute', name: 'f_porthealth_max', type: 'text', value: ph.max, maxlen: 6, size: 8, suffix: ' <small>(default: 10)<\/small>' },
			{ title: 'Hold Time (seconds)', name: 'f_porthealth_hold', type: 'text', value: ph.hold, maxlen: 6, size: 8, suffix: ' <small>(recover mode only; default: 180)<\/small>' },
			{ title: 'Cache TTL (seconds)', name: 'f_porthealth_cache', type: 'text', value: ph.cache, maxlen: 6, size: 8, suffix: ' <small>(0 disables caching; default: 900)<\/small>' }
/* BCMARM-END */
/* TOMATO64-REMOVE-END */
		]);
	</script>

	<div class="note-spacer"><small>* Some router models might not support this option.</small></div>

</div>

<!-- / / / -->

<!-- TOMATO64-BEGIN -->
<div class="section-title">ZRAM Compressed Swap</div>
<div class="section">
	<script>
		createFieldTable('', [
			{ title: 'Enable ZRAM', name: 'f_zram_enable', type: 'checkbox', value: nvram.zram_enable == '1' },
			{ title: 'ZRAM Size', name: 'zram_size', type: 'text', maxlen: 5, size: 7, value: fixInt(nvram.zram_size, 0, 32768, 0),
				suffix: ' <small>MB (0 = auto: 50% of RAM; range: 0 - 32768)<\/small>' },
			{ title: 'Swap Priority', name: 'zram_priority', type: 'text', maxlen: 5, size: 7, value: fixInt(nvram.zram_priority, -1, 32767, 100),
				suffix: ' <small>Higher priority is used first (range: -1 to 32767; default: 100)<\/small>' },
			{ title: 'Compression Algorithm', name: 'zram_comp_algo', type: 'select',
				options: [['lz4','LZ4 (fastest)'],['lzo','LZO (fast)'],['lzo-rle','LZO-RLE (balanced)'],['lz4hc','LZ4HC (better compression)'],['zstd','ZSTD (best compression)']],
				value: nvram.zram_comp_algo || 'lz4' }
		]);
	</script>

	<div class="note-spacer">
		<small>
			ZRAM creates a compressed block device in RAM for swap space, effectively increasing available memory.<br>
			Useful for memory-intensive operations like adblock with large lists.<br>
			Typical compression ratios: 2-3x (LZ4/LZO) or 3-4x (ZSTD).
		</small>
	</div>

</div>
<!-- TOMATO64-END -->

<!-- TOMATO64-BEGIN -->
<!-- BCM53XX-BEGIN -->
<script>
/* the R8000/R7900 radios only work with dhd.ko: nothing to choose */
if (!/R8000|R7900/.test(nvram.t_model_name)) {
	W('<div class="section-title">Wireless Driver<\/div>');
	W('<div class="section">');
	createFieldTable('', [
		{ title: 'Built-in Radios', name: 'bcm53xx_wifi', type: 'select',
			options: [['wl','Broadcom wl (default)'],['b43','b43-next (open source, experimental)']],
			value: nvram.bcm53xx_wifi }
	]);
	W('<div class="note-spacer"><small>Takes effect after a reboot. Each driver has its own wireless settings:' +
	  '<br><b>Broadcom wl<\/b> - set up in <a href="basic-network.asp">Basic: Network<\/a> and <a href="advanced-wireless.asp">Advanced: Wireless<\/a>.' +
	  '<br><b>b43-next<\/b> - set up in <a href="basic-wireless.asp">Basic: Wireless<\/a>.' +
	  '<\/small><\/div>');
	W('<\/div>');
}
</script>
<!-- BCM53XX-END -->
<!-- TOMATO64-END -->

<!-- TOMATO64-BEGIN -->
<script>
if (typeof cpufreq !== 'undefined' && cpufreq.supported) {
	W('<div class="section-title">CPU Frequency Governor<\/div>');
	W('<div class="section">');
	var govOpts = [];
	for (var i = 0; i < cpufreq.available_governors.length; i++) {
		var g = cpufreq.available_governors[i];
		govOpts.push([g, g.charAt(0).toUpperCase() + g.slice(1)]);
	}
	createFieldTable('', [
		{ title: 'CPU Governor', name: 'cpu_governor', type: 'select',
			options: govOpts,
			value: nvram.cpu_governor || cpufreq.current_governor,
			suffix: ' <small>Current: <span id="_cpu_governor_current">' + cpufreq.current_governor + '<\/span><\/small>' }
	]);

	/* Descriptions for all possible Linux cpufreq governors — only those in
	   available_governors for this device will be rendered. */
	var govDesc = {
		'performance':  'always run at maximum frequency',
		'powersave':    'always run at minimum frequency',
		'ondemand':     'scale up quickly under load',
		'conservative': 'scale up gradually under load',
		'schedutil':    'frequency chosen by the kernel scheduler',
		'userspace':    'frequency controlled manually from userspace'
	};
	var noteHtml = '<div class="note-spacer"><small>Controls how the CPU adjusts its clock speed.';
	for (var j = 0; j < cpufreq.available_governors.length; j++) {
		var gn = cpufreq.available_governors[j];
		if (govDesc[gn])
			noteHtml += '<br><b>' + gn + '<\/b> - ' + govDesc[gn];
	}
	noteHtml += '<\/small><\/div>';
	W(noteHtml);
	W('<\/div>');
}
</script>
<!-- TOMATO64-END -->

<!-- / / / -->

<script>writeFooter();</script>

</td></tr>
</table>
</form>
<script>insOvl();verifyFields(null, true);</script>
</body>
</html>
