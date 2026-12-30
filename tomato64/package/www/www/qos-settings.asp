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
<title>[<% ident(); %>] QoS: Basic Settings</title>
<link rel="stylesheet" type="text/css" href="tomato.css?r=@GIT_HASH@">
<% css(); %>
<script src="isup.jsx?_http_id=<% nv(http_id); %>"></script>
<script src="tomato.js?r=@GIT_HASH@"></script>

<script>

//	<% nvram("qos_classnames,qos_enable,qos_mode,qos_ack,qos_syn,qos_fin,qos_rst,qos_icmp,qos_udp,qos_classify,qos_stats,qos_default,qos_pfifo,qos_cake_prio_mode,qos_cake_wash,wan_qos_obw,wan_qos_ibw,wan_qos_encap,wan_qos_overhead,qos_orates,qos_irates,qos_reset,ne_vegas,ne_valpha,ne_vbeta,ne_vgamma,mwan_num,ctf_disable,bcmnat_disable"); %>

var cprefix = 'qos_settings';

function show() {
	if (E('_f_qos_enable').checked && isup.bwl == 1)
		E('qosnotice').style.display = 'block';
	else
		E('qosnotice').style.display = 'none';
}

/* BCMARM-BEGIN */
function checkQoSMode() {
	if (E('qos_cake_prio_mode').value != '0') {
		E('cakesms').style.display = 'block';
	} else {
		E('cakesms').style.display = 'none';
		E('_f_qos_classify').disabled = true;
	}
}
/* BCMARM-END */

var classNames = nvram.qos_classnames.split(' ');

pctListin = [[0, 'No Limit']];
for (i = 1; i <= 100; ++i)
	pctListin.push([i, i+'%']);

pctListout = [[0, 'No Limit']];
for (i = 1; i <= 100; ++i)
	pctListout.push([i, i+'%']);

function scale(bandwidth, rate, ceil) {
	if (bandwidth <= 0)
		return '';
	if (rate <= 0)
		return '';

	var s = comma(MAX(Math.floor((bandwidth * rate) / 100), 1));
	if (ceil > 0) s += ' - '+MAX(Math.round((bandwidth * ceil) / 100), 1);
	return s+' <small>kbit/s<\/small>';
}

function verifyClassCeilingAndRate(bandwidthString, rateString, ceilingString, resultsFieldName) {
	if (parseInt(ceilingString) >= parseInt(rateString))
		elem.setInnerHTML(resultsFieldName, scale(bandwidthString, rateString, ceilingString));
	else {
		elem.setInnerHTML(resultsFieldName, 'Ceiling must be greater than or equal to rate.');
		return 0;
	}

	return 1;
}

function verifyFields(focused, quiet) {
	var i, e, b, f;
/* BCMARM-BEGIN */
	var a;
/* BCMARM-END */

	for (var uidx = 1; uidx <= nvram.mwan_num; ++uidx) {
		var u = (uidx > 1) ? uidx : '';

		if (!v_range('_wan'+u+'_qos_obw', quiet, 10, 99999999))
			return 0;
		for (i = 0; i < 10; ++i) {
			if (!verifyClassCeilingAndRate(E('_wan'+u+'_qos_obw').value, E('_wan'+u+'_f_orate_'+i).value, E('_wan'+u+'_f_oceil_'+i).value, '_wan'+u+'_okbps_'+i))
				return 0;
		}

		if (!v_range('_wan'+u+'_qos_ibw', quiet, 10, 99999999))
			return 0;
		for (i = 0; i < 10; ++i) {
			if (!verifyClassCeilingAndRate(E('_wan'+u+'_qos_ibw').value, E('_wan'+u+'_f_irate_'+i).value, E('_wan'+u+'_f_iceil_'+i).value, '_wan'+u+'_ikbps_'+i))
				return 0;
		}
	}

	f = E('t_fom').elements;
	b = !E('_f_qos_enable').checked;
	for (i = 0; i < f.length; ++i) {
		if ((f[i].name.substr(0, 1) != '_') && (f[i].type != 'button') && (f[i].name.indexOf('enable') == -1) && (f[i].name.indexOf('ne_v') == -1) && (f[i].name.indexOf('header') == -1))
			f[i].disabled = b;
	}

/* BCMARM-BEGIN */
	E('qos_cake_prio_mode').addEventListener('change', checkQoSMode);
	checkQoSMode();

	if (E('_f_qos_classify').disabled == true ) {
		E('_f_qos_classify').disabled = false;
		E('_f_qos_classify').selected = true;
	}

	const mode = E('_qos_mode').value;
	var modeHtbEnabled = false;
	if (mode == 1)
		modeHtbEnabled = true;
	else
		checkQoSMode();

	for (i = 0; i < f.length; ++i) {
		if (/qos_(ack|syn|fin|rst|icmp|default|pfifo)$|f_qos_[0-9]$/.test(f[i].name))
			f[i].disabled = !modeHtbEnabled || b;
		else if (/qos_cake_/.test(f[i].name))
			f[i].disabled = modeHtbEnabled || b;
	}

	var classifyField = E('_f_qos_classify');
	var classify = !classifyField.disabled && classifyField.checked && modeHtbEnabled;
	for (var uidx = 1; uidx <= nvram.mwan_num; ++uidx) {
		var u = (uidx > 1) ? uidx : '';
		var pattern = new RegExp('wan'+u+'_f_[io](rate|ceil)_');
		for (i = 0; i < f.length; i++) {
			if (pattern.test(f[i].name))
				f[i].disabled = !classify;
		}
	}
/* BCMARM-END */

	var abg = ['alpha', 'beta', 'gamma'];
	b = E('_f_ne_vegas').checked;
	for (i = 0; i < 3; ++i) {
		f = E('_ne_v'+abg[i]);
		f.disabled = !b;
		if (b && !v_range(f, quiet, 0, 65535))
			return 0;
	}

/* BCMARM-BEGIN */
	if (typeof(qos_def) == 'undefined')
		qos_def = E('_qos_default').value;
	if (typeof(qos_pfi) == 'undefined')
		qos_pfi = E('_qos_pfifo').value;

	a = !classifyField.checked;
	if (a) {
		E('_qos_default').value = 0;
		E('_qos_default').disabled = a;
		E('_qos_pfifo').value = 3; /* set to fq_codel needed for SQM */
		E('_qos_pfifo').disabled = a;
	}
	else if (focused && focused.id == '_f_qos_classify') {
		E('_qos_default').value = qos_def;
		E('_qos_pfifo').value = qos_pfi;
	}
	else if (focused && focused.id != '_f_qos_classify') {
		qos_def = E('_qos_default').value;
		qos_pfi = E('_qos_pfifo').value;
	}
/* BCMARM-END */

	return 1;
}

function save() {
	var fom = E('t_fom');
	var i, a, qos, c;

	fom.qos_enable.value = fom._f_qos_enable.checked ? 1 : 0;
	fom.qos_ack.value = fom._f_qos_ack.checked ? 1 : 0;
	fom.qos_syn.value = fom._f_qos_syn.checked ? 1 : 0;
	fom.qos_fin.value = fom._f_qos_fin.checked ? 1 : 0;
	fom.qos_rst.value = fom._f_qos_rst.checked ? 1 : 0;
	fom.qos_icmp.value = fom._f_qos_icmp.checked ? 1 : 0;
	fom.qos_udp.value = fom._f_qos_udp.checked ? 1 : 0;
	fom.qos_reset.value = fom._f_qos_reset.checked ? 1 : 0;
/* BCMARM-BEGIN */
	fom.qos_classify.value = fom._f_qos_classify.checked ? 1 : 0;
	fom.qos_stats.value = fom._f_qos_stats.checked ? 1 : 0;
	fom.qos_cake_wash.value = fom._f_qos_cake_wash.checked ? 1 : 0;
/* BCMARM-END */

	qos = [];
	for (i = 1; i < 11; ++i)
		qos.push(E('_f_qos_'+(i - 1)).value);

	fom = E('t_fom');
	fom.qos_classnames.value = qos.join(' ');

	a = [];
	for (var uidx = 1; uidx <= nvram.mwan_num; ++uidx) {
		var u = (uidx > 1) ? uidx : '';
		for (i = 0; i < 10; ++i)
			a.push(E('_wan'+u+'_f_orate_'+i).value+'-'+E('_wan'+u+'_f_oceil_'+i).value);
	}
	fom.qos_orates.value = a.join(',');

	a = [];
	for (var uidx = 1; uidx <= nvram.mwan_num; ++uidx) {
		var u = (uidx > 1) ? uidx : '';
		for (i = 0; i < 10; ++i)
			a.push(E('_wan'+u+'_f_irate_'+i).value+'-'+E('_wan'+u+'_f_iceil_'+i).value);
	}

	fom.qos_irates.value = a.join(',');

	fom.ne_vegas.value = fom._f_ne_vegas.checked ? 1 : 0;

	if (isup.qos == 1 && fom.qos_enable.value != 1 && isup.bwl == 1) /* also restart BWL */
		fom._service.value += 'qos-restart,bwlimit-restart';
	else
		fom._service.value = 'qos-restart';

	form.submit(fom, 1);
}

function init() {

	restoreVisibility(cprefix, 'classnames');

/* CTF-BEGIN */
	if (nvram.ctf_disable && nvram.ctf_disable === 0) {
		E('_f_qos_enable').disabled = 1;
		E('ctfnotice').style.display = 'block';
	}
	else
		E('ctfnotice').style.display = 'none';
/* CTF-END */
/* BCMNAT-BEGIN */
	if (nvram.bcmnat_disable == 0 && nvram.qos_enable == 1)
		E('bcmnatnotice').style.display = 'block';
	else
		E('bcmnatnotice').style.display = 'none';
/* BCMNAT-END */

	up.initPage(250, 5);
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

<input type="hidden" name="_nextpage" value="qos-settings.asp">
<input type="hidden" name="_service" value="">
<input type="hidden" name="qos_classnames">
<input type="hidden" name="qos_enable">
<input type="hidden" name="qos_ack">
<input type="hidden" name="qos_syn">
<input type="hidden" name="qos_fin">
<input type="hidden" name="qos_rst">
<input type="hidden" name="qos_icmp">
<input type="hidden" name="qos_udp">
<input type="hidden" name="qos_orates">
<input type="hidden" name="qos_irates">
<input type="hidden" name="qos_reset">
<!-- BCMARM-BEGIN -->
<input type="hidden" name="qos_classify">
<input type="hidden" name="qos_stats">
<input type="hidden" name="qos_cake_wash">
<!-- BCMARM-END -->
<input type="hidden" name="ne_vegas">

<!-- / / / -->

<div class="section-title">Basic Settings</div>
<div class="section">
<!-- CTF-BEGIN -->
	<div class="fields" id="ctfnotice" style="display:none"><div class="about"><p style="color: red;"><b><a href="advanced-misc.asp">CTF</a> is currently enabled, this prevents QoS from functioning.</b></div></div>
<!-- CTF-END -->
<!-- BCMNAT-BEGIN -->
	<div class="fields" id="bcmnatnotice" style="display:none"><div class="about"><p style="color: red;"><b><a href="advanced-misc.asp">FastNAT</a> is currently enabled this prevents QoS from functioning.</b></div></div>
<!-- BCMNAT-END -->
	<div class="fields" id="qosnotice" style="display:none"><div class="about"><b>Upload Limit rules for host IP addresses will not be applied, and Outbound QoS rules will govern upload rates.</b></div></div>
	<script>
		classList = [];
		for (i = 0; i < 10; ++i)
			classList.push([i, classNames[i]]);

		createFieldTable('', [
			{ title: 'Enable QoS', name: 'f_qos_enable', type: 'checkbox', value: nvram.qos_enable == '1' },
/* BCMARM-BEGIN */
			{ title: 'Enable connection statistics', name: 'f_qos_stats', type: 'checkbox', value: nvram.qos_stats == '1', suffix: '&nbsp; <small>Collect per-connection byte counters for QoS Details and Transfer Rates. Uses additional memory. Rules using "KB Transferred" may enable accounting regardless of this setting. A reboot may be required to stop kernel accounting after disabling.<\/small>' },
			{ title: 'QoS mode', name: 'qos_mode', type: 'select', options: [['1','HTB limiter + leaf qdisc scheduler (classic/SQM)'],['2','CAKE AQM']], value: nvram.qos_mode },
/* BCMARM-END */
			{ title: 'Prioritize small packets with these control flags', multi: [
				{ suffix: ' ACK &nbsp;', name: 'f_qos_ack', type: 'checkbox', value: nvram.qos_ack == '1' },
				{ suffix: ' SYN &nbsp;', name: 'f_qos_syn', type: 'checkbox', value: nvram.qos_syn == '1' },
				{ suffix: ' FIN &nbsp;', name: 'f_qos_fin', type: 'checkbox', value: nvram.qos_fin == '1' },
				{ suffix: ' RST &nbsp;', name: 'f_qos_rst', type: 'checkbox', value: nvram.qos_rst == '1' }
			] },
			{ title: 'Prioritize ICMP', name: 'f_qos_icmp', type: 'checkbox', value: nvram.qos_icmp == '1' },
			{ title: 'No Ingress QoS for UDP', name: 'f_qos_udp', type: 'checkbox', value: nvram.qos_udp == '1', suffix: '&nbsp; <small>Usually unwanted, use with caution<\/small>' },
/* BCMARM-BEGIN */
			{ title: 'Classify traffic', name: 'f_qos_classify', type: 'checkbox', value: nvram.qos_classify == '1' },
/* BCMARM-END */
			{ title: 'Reset class when changing settings', name: 'f_qos_reset', type: 'checkbox', value: nvram.qos_reset == '1' },
			{ title: 'Default class', name: 'qos_default', type: 'select', options: classList, value: nvram.qos_default },

/* BCMARM-BEGIN */
			{ title: 'Qdisc Scheduler', name: 'qos_pfifo', type: 'select', options: [['0','sfq'],['1','pfifo'],['2','codel'],['3','fq_codel']], value: nvram.qos_pfifo },
			null,
			{ title: 'CAKE mode', name: 'qos_cake_prio_mode', id: 'qos_cake_prio_mode', type: 'select', options: [
				['0','Single class [besteffort] - no classification is involved'],['1','8 priority classes [diffserv8] - DSCP'],['2','4 priority classes [diffserv4] - DSCP'],['3','3 priority classes [diffserv3] - DSCP'],['4','8 priority classes [precedence] - ToS based - discouraged']
				], value: nvram.qos_cake_prio_mode, suffix: '<div id=cakesms>&nbsp;<small>You might now define the traffic classification.<\/small><\/div>' },
			{ title: 'CAKE wash', name: 'f_qos_cake_wash', type: 'checkbox', value: nvram.qos_cake_wash == '1', suffix: '&nbsp; <small>Forces the clearing of diffserv marking for inbound packets<\/small>' }
/* BCMARM-END */
/* BCMARM-NO-BEGIN */
			{ title: 'Qdisc Scheduler', name: 'qos_pfifo', type: 'select', options: [['0','sfq'],['1','pfifo']], value: nvram.qos_pfifo }
/* BCMARM-NO-END */
		]);
	</script>
</div>

<!-- / / / -->

<div class="section-title">Encapsulation Settings</div>
<div class="section">
	<script>
/* BCMARM-BEGIN */
		const encap_options = [['0','None'],['1','ATM (ADSL)'],['2','PTM (most VDSL2)']];
/* BCMARM-END */

		const overhead_options = [['0','None'],
		                          ['8','8-RFC2684/RFC1483 Routed VC-Mux'],
		                          ['10','10-PPPoA VC-Mux'],
		                          ['14','14-PPPoA LLC/Snap'],
		                          ['16','16-RFC2684/RFC1483 Routed LLC/Snap'],
		                          ['24','24-RFC2684/RFC1483 Bridged VC-Mux'],
/* BCMARM-BEGIN */
		                          ['30','30-PPPoE PTM (VDSL2)'],
/* BCMARM-END */
		                          ['32','32-PPPoE VC-Mux'],
		                          ['32','32-RFC2684/RFC1483 Bridged LLC/Snap'],
/* BCMARM-BEGIN */
		                          ['34','34-PPPoE PTM (VDSL2) + VLAN'],
/* BCMARM-END */
		                          ['40','40-PPPoE LLC/Snap'],
		                          ['48','48-PPPoE LLC/Snap + VLAN']
		                         ];

		const encap_fields = [];
		for (var uidx = 1; uidx <= nvram.mwan_num; ++uidx) {
			var u = (uidx > 1) ? uidx : '';

/* BCMARM-BEGIN */
			encap_fields.push({
				title: 'WAN'+(uidx - 1), multi: [
					{ name: 'wan'+u+'_qos_encap', type: 'select', options: encap_options, value: nvram['wan'+u+'_qos_encap'], suffix: ' ' },
					{ name: 'wan'+u+'_qos_overhead', type: 'select', options: overhead_options, value: nvram['wan'+u+'_qos_overhead'] }
				]
			});
/* BCMARM-END */
/* BCMARM-NO-BEGIN */
			encap_fields.push({
				title: 'Overhead Value - WAN'+(uidx - 1), name: 'wan'+u+'_qos_overhead', type: 'select', options: overhead_options, value: nvram['wan'+u+'_qos_overhead']
			});
			encap_fields.push(null);
/* BCMARM-NO-END */
		}
/* BCMARM-NO-BEGIN */
		encap_fields.pop();
/* BCMARM-NO-END */
		createFieldTable('', encap_fields);
	</script>
</div>

<!-- / / / -->

<div class="section-title">Inbound settings</div>
<div class="section">
	<script>
		allRates = nvram.qos_irates.split(',');
		f = [];

		for (var uidx = 1; uidx <= nvram.mwan_num; ++uidx) {
			var u = (uidx > 1) ? uidx : '';
			f.push({ title: 'WAN'+(uidx - 1)+' Inbound Bandwidth', name: 'wan'+u+'_qos_ibw', type: 'text', maxlen: 8, size: 8, suffix: ' <small>kbit/s - set this to 85% of your actual bandwidth<\/small>', value: nvram['wan'+u+'_qos_ibw'] });

			f.push(null);
			f.push({
				title: '', multi: [
					{ name: 'wan'+u+'_f_iheaderrate_hi', type: 'select', attrib: 'disabled="disabled"', options: [["", '&nbsp;&nbsp;Protect']], suffix: ' ' },
					{ name: 'wan'+u+'_f_iheaderlimit_hi', type: 'select', attrib: 'disabled="disabled"', options: [["", '&nbsp;&nbsp;&nbsp;&nbsp;Limit&nbsp;']] }
				]
			});

			for (i = 0; i < 10; ++i) {
				splitRate = (allRates[(uidx - 1) * 10 + i] || allRates[i]).split('-'); /* 10 per WAN; not saved yet: same as WAN0 */
				incoming_rate = splitRate[0] || 1;
				incoming_ceil = splitRate[1] || 100;
				f.push(
					{ title: classNames[i], multi: [
						{ name: 'wan'+u+'_f_irate_'+i, type: 'select', options: pctListin, value: incoming_rate, suffix: ' ' },
						{ name: 'wan'+u+'_f_iceil_'+i, type: 'select', options: pctListin, value: incoming_ceil },
						{ type: 'custom', custom: '&nbsp; <span id="_wan'+u+'_ikbps_'+i+'"><\/span>' } ]
				});
			}

			if (uidx < nvram.mwan_num) {
				f.push(null);
				f.push(null);
			}
		}

		createFieldTable('', f);
	</script>
</div>

<!-- / / / -->

<div class="section-title">Outbound settings</div>
<div class="section">
	<script>
		cc = nvram.qos_orates.split(/[,-]/);
		f = [];
		j = 0;

		for (var uidx = 1; uidx <= nvram.mwan_num; ++uidx) {
			var u = (uidx >1) ? uidx : '';
			f.push({ title: 'WAN'+(uidx - 1)+' Outbound Bandwidth', name: 'wan'+u+'_qos_obw', type: 'text', maxlen: 8, size: 8, suffix: ' <small>kbit/s - set this to 85% of your actual bandwidth<\/small>', value: nvram['wan'+u+'_qos_obw'] });

			f.push(null);
			f.push({
				title: '', multi: [
					{ name: 'wan'+u+'_f_oheaderrate_hi', type: 'select', attrib: 'disabled="disabled"', options: [["", '&nbsp;&nbsp;Protect']], suffix: ' ' },
					{ name: 'wan'+u+'_f_oheaderlimit_hi', type: 'select', attrib: 'disabled="disabled"', options: [["", '&nbsp;&nbsp;&nbsp;&nbsp;Limit&nbsp;']] }
				]
			});

			for (i = 0; i < 10; ++i) {
				x = cc[j] || cc[j % 20] || 1; /* 10 pairs per WAN; not saved yet: same as WAN0 */
				++j;
				y = cc[j] || cc[j % 20] || 1;
				++j;
				f.push(
					{ title: classNames[i], multi: [
						{ name: 'wan'+u+'_f_orate_'+i, type: 'select', options: pctListout, value: x, suffix: ' ' },
						{ name: 'wan'+u+'_f_oceil_'+i, type: 'select', options: pctListout, value: y },
						{ type: 'custom', custom: '&nbsp; <span id="_wan'+u+'_okbps_'+i+'"><\/span>' } ]
				});
			}

			if (uidx < nvram.mwan_num) {
				f.push(null);
				f.push(null);
			}
		}

		createFieldTable('', f);
	</script>
</div>

<!-- / / / -->

<script>writeToggleSectionTitle('Custom Class Names', 'classnames', 'class-names');</script>
<div class="section" id="sesdiv_classnames" style="display:none">
	<script>
		if ((v = nvram.qos_classnames.match(/^(.+)\s+(.+)\s+(.+)\s+(.+)\s+(.+)\s+(.+)\s+(.+)\s+(.+)\s+(.+)\s+(.+)$/)) == null)
			v = ["-","Highest","High","Medium","Low","Lowest","A","B","C","D","E"];

		titles = ['-','Priority Class 1', 'Priority Class 2', 'Priority Class 3', 'Priority Class 4', 'Priority Class 5', 'Priority Class 6', 'Priority Class 7', 'Priority Class 8', 'Priority Class 9', 'Priority Class 10'];
		f = [{ title: ' ', text: '<small>(Maximum 12 characters, no spaces)<\/small>' }];

		for (i = 1; i < 11; ++i)
			f.push({ title: titles[i], name: ('f_qos_'+(i - 1)), type: 'text', maxlen: 12, size: 15, value: v[i], suffix: '<span id="count'+i+'"><\/span>' });

		createFieldTable('', f);
	</script>
</div>

<!-- / / / -->

<div class="section-title">TCP Vegas</div>
<div class="section">
	<script>
		createFieldTable('', [
			{ title: 'Enable TCP Vegas', name: 'f_ne_vegas', type: 'checkbox', value: nvram.ne_vegas == '1', suffix: '&nbsp;<small> Optimizes Latency over Throughput. Router generated traffic only.<\/small>'},
			{ title: 'Alpha', name: 'ne_valpha', type: 'text', maxlen: 6, size: 8, value: nvram.ne_valpha },
			{ title: 'Beta', name: 'ne_vbeta', type: 'text', maxlen: 6, size: 8, value: nvram.ne_vbeta },
			{ title: 'Gamma', name: 'ne_vgamma', type: 'text', maxlen: 6, size: 8, value: nvram.ne_vgamma }
		]);
	</script>
</div>

<!-- / / / -->

<script>writeFooter();</script>

</td></tr>
</table>
</form>
<script>insOvl();verifyFields(null, 1);</script>
</body>
</html>
