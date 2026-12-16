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
<title>[<% ident(); %>] Forwarding: UPnP IGD &amp; PCP/NAT-PMP</title>
<link rel="stylesheet" type="text/css" href="tomato.css?r=@GIT_HASH@">
<% css(); %>
<script src="isup.jsx?_http_id=<% nv(http_id); %>"></script>
<script src="upnp.jsx?_http_id=<% nv(http_id); %>"></script>
<script src="tomato.js?r=@GIT_HASH@"></script>

<script>

//	<% nvram("upnp_enable,upnp_secure,upnp_custom,upnp_lan,lan_ifname"); %>

var upnp = new TomatoRefresh('upnp.jsx', '', 30);

nvram.upnp_enable = fixInt(nvram.upnp_enable, 0, 3, 0);

var xob = null;

function _upnpNvramAdd() {
	form.submitHidden('service.cgi', { _service: 'upnp_nvram-start', _sleep: 1 });
}

function upnpNvramAdd() {
	var sb, cb, msg;

	/* short check for upnp nvram var. If OK - nothing to do! */
	if ((nvram.upnp_secure.length > 0) || (nvram.upnp_enable > 0))
		return;

	E('_f_enable_upnp').disabled = 1;
	E('_f_enable_pcp_pmp').disabled = 1;
	if ((sb = E('save-button')) != null) sb.disabled = 1;
	if ((cb = E('cancel-button')) != null) cb.disabled = 1;

	if (!confirm("Add UPnP IGD & PCP/NAT-PMP autonomous port forwarding service to NVRAM?"))
		return;

	if (xob)
		return;

	if ((xob = new XmlHttp()) == null) {
		_upnpNvramAdd();
		return;
	}

	if ((msg = E('footer-msg')) != null) {
		msg.innerHTML = 'adding nvram values...';
		msg.style.display = 'inline';
	}

	xob.onCompleted = function(text, xml) {
		if (msg) {
			msg.innerHTML = 'nvram ready';
		}
		setTimeout(
			function() {
				E('_f_enable_upnp').disabled = 0;
				E('_f_enable_pcp_pmp').disabled = 0;
				if (sb) sb.disabled = 0;
				if (cb) cb.disabled = 0;
				if (msg) msg.style.display = 'none';
				setTimeout(reloadPage, 1000);
		}, 5000);
		xob = null;
	}
	xob.onError = function() {
		_upnpNvramAdd();
	}

	xob.post('service.cgi', '_service=upnp_nvram-start'+'&'+'_sleep=1'+'&'+'_ajax=1');
}

upnp.refresh = function(text) {
	try {
		mupnp_data = decodeData(text, 's:mupnp_data').mupnp_data;
	}
	catch (ex) {
	}
	refresh();
}

function show() {
	if (!isup.miniupnpd) {
		ug.removeAllData();
		ug.rpHide();
		if (upnp.running)
			upnp.stop();
	}
	else {
		refresh();
		if (!upnp.running)
			upnp.start();
	}
	elem.display(E('show_ports'), isup.miniupnpd);
}

function refresh() {
	ug.removeAllData();
	ug.populate();
	ug.recolor();
	ug.resort();
	ug.rpHide();
}

function submitDelete(proto, eport) {
	var fom = E('t_fom');

	fom.remove_proto.value = proto;
	fom.remove_eport.value = eport;
	fom._nofootermsg.value = 1;

	form.submit(fom, 1, 'upnp.cgi');

	upnp.start();
	refresh();
}

function deleteData(data) {
	if (!confirm('Delete port forward for '+data[0]+':'+data[1]+'/'+data[3]+' ('+data[5]+')?'))
		return;

	submitDelete(data[3], data[2]);
}

function deleteAll() {
	if (!confirm('Delete all port forwards?'))
		return;

	submitDelete('*', '0');
}

function padnum(num, length) {
	num = num.toString();
	while (num.length < length) num = "0" + num;
	return num;
}

var ug = new TomatoGrid();

ug.setup = function() {
	this.init('upnp-grid', 'sort delete');
	this.headerSet(['Client Address', 'Client Port', 'Ext Port', 'Protocol', 'Expires', 'Description']);
	ug.populate();
	this.sort(0);
}

ug.populate = function() {
	var i, j, r, row, data;

	if (isup.miniupnpd && typeof(window.mupnp_data) != 'undefined') {
		var data = mupnp_data.split('\n');
		for (i = 0; i < data.length; ++i) {
			r = data[i].match(/^(UDP|TCP)\s+(\d+)\s+(.+?)\s+(\d+)\s+\[(.*)\](.*)$/);
			if (r == null)
				continue;

			var expires_sec, hour, minute, second, expires_str = '';
			expires_sec = (new Date(r[6] * 1000) - new Date().getTime()) / 1000;
			hour = Math.floor(expires_sec / 3600);
			minute = Math.floor(expires_sec % 3600 / 60);
			second = Math.floor(expires_sec % 60);
			if (hour > 0) {
				expires_str += hour + 'h ';
				expires_str += padnum(minute, 2) + 'm ';
				expires_str += padnum(second, 2) + 's';
			} else if (minute > 0) {
				expires_str += minute + 'm ';
				expires_str += padnum(second, 2) + 's';
			} else if (expires_sec > 0) expires_str += second + 's';

			row = this.insertData(-1, [r[3], r[4], r[2], r[1], expires_str, r[5]]);

			if (!r[0]) {
				for (j = 0; j < 6; ++j)
					elem.addClass(row.cells[j], 'disabled');
			}
			for (j = 0; j < 6; ++j)
				row.cells[j].title = 'Delete';
		}
	}
	E('upnp-delete-all').disabled = (ug.getDataCount() == 0);
}

ug.rpDel = function(e) {
	deleteData(PR(e).getRowData());
}

ug.onClick = function(cell) {
	deleteData(cell.parentNode.getRowData());
}

function verifyFields(focused, quiet) {
	var enable = (E('_f_enable_upnp').checked || E('_f_enable_pcp_pmp').checked);
	var anyLan = 0;

	E('_f_upnp_allow_third_party').disabled = !enable;
	E('_upnp_custom').disabled = !enable;

	for (var i = 0; i <= MAX_BRIDGE_ID; ++i) {
		var j = (i == 0) ? '' : i.toString();
		var lan = E('_f_upnp_lan'+j);
		lan.disabled = ((nvram['lan'+j+'_ifname'].length < 1) || !enable);
		if (lan.disabled)
			lan.checked = 0;
		else if (lan.checked)
			anyLan = 1;
	}

	if (enable && !anyLan) {
		if ((E('_f_enable_pcp_pmp').checked) || (E('_f_enable_upnp').checked)) {
			var m = 'Must be enabled on at least one LAN interface if no custom configuration is used, otherwise the service will not run';
			ferror.set('_f_enable_pcp_pmp', m, quiet);
			ferror.set('_f_enable_upnp', m, 1);
			for (var i = 0; i <= MAX_BRIDGE_ID; ++i) {
				var j = (i == 0) ? '' : i.toString();
				ferror.set('_f_upnp_lan'+j, m, 1);
			}
		}
		return 1;
	}
	else {
		ferror.clear('_f_enable_pcp_pmp');
		ferror.clear('_f_enable_upnp');
		for (var i = 0; i <= MAX_BRIDGE_ID; ++i) {
			var j = (i == 0) ? '' : i.toString();
			ferror.clear('_f_upnp_lan'+j);
		}
	}

	return 1;
}

function save() {
	if (!verifyFields(null, 0))
		return;

	var fom = E('t_fom');

	fom.upnp_enable.value = 0;
	if (fom.f_enable_upnp.checked)
		fom.upnp_enable.value = 1;
	if (fom.f_enable_pcp_pmp.checked)
		fom.upnp_enable.value |= 2;

	fom.upnp_secure.value = fom._f_upnp_allow_third_party.checked ? 0 : 1;

	for (var i = 0; i <= MAX_BRIDGE_ID; ++i) {
		var j = (i == 0) ? '' : i.toString();
		fom['upnp_lan'+j].value = fom['_f_upnp_lan'+j].checked ? 1 : 0;
	}

	fom._nofootermsg.value = 0;

	form.submit(fom, 1);
}

function earlyInit() {
	ug.setup();
	show();
	verifyFields(null, 1);
	insOvl();
}

function init() {
	upnpNvramAdd();
	ug.recolor();
	up.initPage(250, 5);
	upnp.initPage(250, 30);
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

<input type="hidden" name="_nextpage" value="forward-upnp.asp">
<input type="hidden" name="_service" value="upnp-restart">
<input type="hidden" name="_nofootermsg" value="">
<input type="hidden" name="upnp_enable">
<input type="hidden" name="upnp_secure">
<script>
	for (var i = 0; i <= MAX_BRIDGE_ID; ++i) {
		var j = (i == 0) ? '' : i.toString();
		W('<input type="hidden" name="upnp_lan'+j+'">');
	}
</script>
<input type="hidden" name="remove_proto">
<input type="hidden" name="remove_eport">

<!-- / / / -->

<div id="show_ports">
	<div class="section-title">Active Port Forwards</div>
	<div class="section">
		<div class="tomato-grid" id="upnp-grid"></div>
		<div style="width:100%;text-align:right"><img src="spin.svg" id="refresh-spinner" alt=""> &nbsp;<input type="button" value="Delete All" onclick="deleteAll()" id="upnp-delete-all"></div>
	</div>
</div>

<!-- / / / -->

<div class="section-title">UPnP IGD &amp; PCP/NAT-PMP Service Settings</div>
<div class="section">
	<script>
		var f = [
			{ title: 'Enable UPnP IGD', name: 'f_enable_upnp', type: 'checkbox', suffix: ' <small>This protocol is often used by Microsoft-compatible systems<\/small>', value: (nvram.upnp_enable & 1) },
			{ title: 'Enable PCP/NAT-PMP', name: 'f_enable_pcp_pmp', type: 'checkbox', suffix: ' <small>These protocols are often used by Apple-compatible systems<\/small>', value: (nvram.upnp_enable & 2) },
			{ title: 'Enabled on' }
		];
		for (var i = 0; i <= MAX_BRIDGE_ID; ++i) {
			var j = (i == 0) ? '' : i.toString();
			f.push({ title: 'LAN'+i, indent: 2, name: 'f_upnp_lan'+j, type: 'checkbox', value: (nvram['upnp_lan'+j] == 1) });
		}
		f.push(
			{ title: 'Allow third-party forwarding', name: 'f_upnp_allow_third_party', type: 'checkbox', suffix: ' <small>Allow adding port forwards for non-requesting IP addresses<\/small>', value: (nvram.upnp_secure == 0) },
			{ title: 'Custom Configuration', name: 'upnp_custom', type: 'textarea', value: nvram.upnp_custom }
		);
		createFieldTable('', f);
	</script>
</div>

<div class="section-title">Notes</div>
<div class="section">
	<ul>
		<li><b>NVRAM</b> - If UPnP IGD or PCP/NAT-PMP has been enabled, NVRAM values will be added. These NVRAM values will be removed after a reboot if the service is disabled.</li>
	</ul>
</div>

<!-- / / / -->

<script>writeFooter();</script>

</td></tr>
</table>
</form>
<script>earlyInit();</script>
</body>
</html>
