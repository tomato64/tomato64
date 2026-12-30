<!DOCTYPE html>
<!--
	Tomato64 GUI
	Advanced: Bonding (link aggregation)

	For use with Tomato64 Firmware only.
-->
<html lang="en-GB">
<head>
<meta http-equiv="content-type" content="text/html;charset=utf-8">
<meta name="robots" content="noindex,nofollow">
<title>[<% ident(); %>] Advanced: Bonding</title>
<link rel="stylesheet" type="text/css" href="tomato.css?r=@GIT_HASH@">
<% css(); %>
<script src="tomato.js?r=@GIT_HASH@"></script>
<style>
/* keep the title level with the first line of the text, also when a note follows */
#t_fom tr[id$="_fwd_row"] td { vertical-align: baseline; }

/* port icons, always one row: every port gets an equal share of the width.
 * Ports stay in the device's order. Bonds show as boxes or as lines */
#bond-ports-section .bond0 { --bond-colour: #2a7de1; }
#bond-ports-section .bond1 { --bond-colour: #d9730d; }
#bond-ports-section .bond2 { --bond-colour: #1f9d6b; }
#bond-ports-section .bond3 { --bond-colour: #b455c9; }
#bond-ports { display: flex; flex-wrap: nowrap; text-align: center; }
/* boxes: one in the bond's colour around each run of its ports; loose ports
 * get the same box without the outline, so every icon sits on one line */
#bond-ports .port-group { min-width: 0; margin: 0 1px; padding: 2px 0; border: 2px solid var(--bond-colour, transparent); border-radius: 6px; }
#bond-ports .port-group-name { height: 16px; line-height: 16px; white-space: nowrap; font-weight: bold; }
#bond-ports .port-group-row { display: flex; height: calc(100% - 16px); }
/* lines: one above the ports for each bond, with a drop to each member */
#bond-lines { position: relative; }
#bond-lines svg { display: block; width: 100%; height: 100%; }
#bond-lines path { stroke: var(--bond-colour); stroke-width: 2; fill: none; }
#bond-lines span { position: absolute; font-size: 11px; line-height: 13px; font-weight: bold; white-space: nowrap; padding-left: 4px; }
#bond-ports .port-drop { flex: 1 1 4px; min-height: 4px; width: 0; margin: 0 auto 2px; border-left: 2px solid var(--bond-colour, transparent); }
#bond-ports .port { flex: 1 1 0; min-width: 0; padding: 0 1px; display: flex; flex-direction: column; justify-content: flex-end; overflow-wrap: anywhere; }
#bond-ports img { display: block; margin: 3px auto; max-width: 100%; }
#bond-ports .port-speed { height: 2.4em; line-height: 1.2; }
#bond-ports .port-hw { height: 16px; line-height: 16px; font-weight: bold; cursor: help; }

/* a bond's Ports row: one line, boxes equally far apart, each centred over
 * its port's name (see alignPorts) */
.bond-port-row { display: grid; grid-auto-flow: column; grid-auto-columns: minmax(0, 1fr); text-align: center; }
.bond-port-row label { min-width: 0; overflow-wrap: anywhere; cursor: pointer; }
.bond-port-row input { display: block; margin: 2px auto; }
.bond-port-row small { display: inline-block; }

/* hardware capable ports; a colour none of the bonds use. Mixed with the
 * theme's text colour: darker on light themes, lighter on dark ones */
.hw-capable { color: #086169; color: color-mix(in srgb, #0b8a96 70%, currentColor); font-weight: bold; }
</style>

<script>

//	<% nvram("t_model_name,nics,bond_list,bond_steering,bond_portgroups,bond_hwxor,packet_steering,lan_invert,port0_label,port1_label,port2_label,port3_label,port4_label,port5_label,port6_label,port7_label,port8_label,port9_label,lan_ifnames,wan_ifnameX,vlan0ports,vlan1ports,vlan2ports,vlan3ports,vlan4ports,vlan5ports,vlan6ports,vlan7ports,vlan8ports,vlan9ports,vlan10ports,vlan11ports,vlan12ports,vlan13ports,vlan14ports,vlan15ports,vlan0hwname,vlan1hwname,vlan2hwname,vlan3hwname,vlan4hwname,vlan5hwname,vlan6hwname,vlan7hwname,vlan8hwname,vlan9hwname,vlan10hwname,vlan11hwname,vlan12hwname,vlan13hwname,vlan14hwname,vlan15hwname"); %>

//	<% bondstatus(); %>

//	<% etherstates(); %>

var cprefix = 'advanced_bonding';

var oldBonds = Bonds.parse(nvram.bond_list);
var groups = Bonds.groups();

var ref = new TomatoRefresh('update.cgi', 'exec=bondstatus', 3, 'advanced_bonding_refresh');

ref.refresh = function(text) {
	try {
		eval(text);
	}
	catch (ex) {
		bondstatus = [];
	}
	showStatus();
	portReq.post('update.cgi', 'exec=etherstates');
}

/* link state for the port icons, fetched along with each status refresh */
var portReq = new XmlHttp();
portReq.onCompleted = function(text) {
	try {
		eval(text);
	}
	catch (ex) {
		return;
	}
	showPorts();
}

/* sorts ports the way the Overview page shows them */
function portOrder(a, b) {
	return (nvram.lan_invert == '1') ? b - a : a - b;
}

function portLabel(p) {
	return PortNames.getHardwareLabel(p);
}

function ifLabel(ifname) {
	var m = ifname.match(/^eth(\d+)$/);
	return m ? portLabel(parseInt(m[1], 10))+' ('+ifname+')' : ifname;
}

/* the bond described by the editor for bond k, or null if not enabled */
function readBond(k) {
	if (!E('_f_b'+k+'_on').checked)
		return null;

	var b = { ports: [], mode: E('_f_b'+k+'_mode').value, hash: E('_f_b'+k+'_hash').value,
	          lacp: E('_f_b'+k+'_lacp').value, miimon: E('_f_b'+k+'_miimon').value,
	          minlinks: E('_f_b'+k+'_minlinks').value, primary: E('_f_b'+k+'_primary').value };

	for (var g = 0; g < groups.length; ++g)
		for (var j = 0; j < groups[g].length; ++j)
			if (E('_f_b'+k+'_p'+groups[g][j]).checked)
				b.ports.push(groups[g][j]);
	b.ports.sort(function(a, c) { return a - c; });

	if (b.mode != 'active-backup' || b.ports.indexOf(parseInt(b.primary, 10)) < 0)
		b.primary = '';

	return b;
}

/* every bond by its number; one that is off has no ports */
function readBonds() {
	var out = [];
	for (var k = 0; k < Bonds.MAX; ++k)
		out.push(readBond(k) || { ports: [] });
	return Bonds.trim(out);
}

/* the saved bond k, or null if there is none */
function savedBond(k) {
	return (oldBonds[k] && oldBonds[k].ports.length) ? oldBonds[k] : null;
}

var HW_TITLE = 'Can be bonded in hardware (Static mode)';

/* the switch can forward a static bond of this port in hardware */
function hwPort(p) {
	return Bonds.hwOffload({ mode: 'balance-xor', ports: [p] });
}

function portCell(p, showHw) {
	var labels = PortNames.getBothLabels(p), state = _ethstates(etherstates['port'+p]), h = '';

	if (labels.custom)
		h += '<small>'+escapeHTML(labels.custom)+'<\/small>';
	return h+'<b>'+labels.hardware+'<\/b><img src="'+state[0]+'.gif" title="'+state[1]+'" alt=""><small class="port-speed">'+state[1].replace('Mbps ', 'Mbps<br>')+'<\/small>'+
	       (showHw ? (hwPort(p) ? '<small class="port-hw hw-capable" title="'+HW_TITLE+'">HW<\/small>' : '<small class="port-hw" style="cursor:auto">&nbsp;<\/small>') : '');
}

/* bondOf maps a port to its bond; ports without one are missing from it */
function drawBoxes(ports, bondOf, showHw) {
	var t = [], i, j, k, n;

	for (i = 0; i < ports.length; i = j) {
		k = bondOf[ports[i]];
		for (j = i + 1; k != null && j < ports.length && bondOf[ports[j]] == k; ++j)
			;
		t.push('<div class="port-group'+((k == null) ? '' : ' bond'+k)+'" style="flex:'+(j - i)+' 1 0;max-width:'+((j - i) * 110)+'px"><div class="port-group-name">'+((k == null) ? '' : 'bond'+k)+'<\/div><div class="port-group-row">');
		for (n = i; n < j; ++n)
			t.push('<div class="port">'+portCell(ports[n], showHw)+'<\/div>');
		t.push('<\/div><\/div>');
	}
	elem.setInnerHTML('bond-lines', '');
	E('bond-lines').style.height = E('bond-lines').style.maxWidth = E('bond-ports').style.maxWidth = '';
	elem.setInnerHTML('bond-ports', t.join(''));
}

/* Each bond has a lane of its own. Drops run down through the lanes below;
 * a name starts just right of a drop, so no drop crosses it. */
function drawLines(ports, bondOf, showHw) {
	var LANE = 18, n = ports.length, lanes = [], paths = [], names = [], t = [], i, k, l;

	for (k = 0; k < Bonds.MAX; ++k)
		if (ports.some(function(p) { return bondOf[p] == k; }))
			lanes.push(k);

	var height = lanes.length * LANE;
	for (l = 0; l < lanes.length; ++l) {
		var y = l * LANE + 15, d = '', first = -1, last = -1;
		for (i = 0; i < n; ++i)
			if (bondOf[ports[i]] == lanes[l]) {
				if (first < 0)
					first = i;
				last = i;
				d += 'M'+(i + 0.5)+' '+(y - 1)+'V'+height;
			}
		d += 'M'+(first + 0.5)+' '+y+'H'+(last + 0.5);
		paths.push('<path class="bond'+lanes[l]+'" d="'+d+'" vector-effect="non-scaling-stroke"><\/path>');
		names.push('<span style="left:'+((first + 0.5) * 100 / n)+'%;top:'+(l * LANE)+'px">bond'+lanes[l]+'<\/span>');
	}

	for (i = 0; i < n; ++i) {
		k = bondOf[ports[i]];
		t.push('<div class="port"><div class="port-drop'+((k == null) ? '' : ' bond'+k)+'"><\/div>'+portCell(ports[i], showHw)+'<\/div>');
	}

	elem.setInnerHTML('bond-lines', height ? '<svg viewBox="0 0 '+n+' '+height+'" preserveAspectRatio="none">'+paths.join('')+'<\/svg>'+names.join('') : '');
	E('bond-lines').style.height = height+'px';
	E('bond-lines').style.maxWidth = E('bond-ports').style.maxWidth = (n * 110)+'px';
	elem.setInnerHTML('bond-ports', t.join(''));
}

/* Every port of the router with its link state, in the device's order, and
 * the bonds drawn the way the visitor picked. Follows the settings below as
 * they are edited, not what is saved. */
function showPorts() {
	var ports = [], bondOf = {}, p, k, i, b;

	/* absent when the port state display is turned off (Basic: Network) */
	var on = (typeof etherstates != 'undefined') && (etherstates.port0 != 'disabled');
	elem.display('bond-ports-title', 'bond-ports-section', on);
	if (!on)
		return;

	for (p in etherstates)
		ports.push(parseInt(p.replace('port', ''), 10));
	ports.sort(portOrder);

	for (k = 0; k < Bonds.MAX; ++k)
		if ((b = readBond(k)))
			for (i = 0; i < b.ports.length; ++i)
				if (bondOf[b.ports[i]] == null)
					bondOf[b.ports[i]] = k;

	/* a board without such a switch gets no markers, but is told so */
	var showHw = ports.some(hwPort);
	elem.display('bond-ports-hw-note', showHw);
	elem.display('bond-ports-sw-note', !showHw);

	if (E('bond-view').value == 'lines')
		drawLines(ports, bondOf, showHw);
	else
		drawBoxes(ports, bondOf, showHw);
}

/* kept in this browser only */
function setView(view) {
	cookie.set(cprefix+'_view', view);
	showPorts();
}

function fillPrimary(k, ports) {
	var sel = E('_f_b'+k+'_primary'), cur = sel.value;
	if (cur == '' && savedBond(k))
		cur = savedBond(k).primary;
	sel.options.length = 0;
	sel.options[0] = new Option('None', '');
	for (var i = 0; i < ports.length; ++i)
		sel.options[sel.options.length] = new Option(portLabel(ports[i]), ports[i].toString());
	sel.value = (ports.indexOf(parseInt(cur, 10)) >= 0) ? cur : '';
}

/* the names are centred in equal columns; pull the row left by the space
 * before the first one, so that it starts at the edge like the other settings */
function alignPorts(k) {
	var row = E('b'+k+'_ports');
	if (!row)
		return;
	var cell = row.firstElementChild, name = cell.querySelector('small');
	if (cell.offsetWidth) /* 0 while the bond is off */
		row.style.marginLeft = -Math.max(0, Math.round((cell.offsetWidth - name.offsetWidth) / 2))+'px';
}

/* the saved VLAN layout, with the members' names in place of the bonds' */
function savedLayout() {
	var layout = { ifs: {}, ports: [] }, vars = Bonds.ifnameVars();
	for (var i = 0; i < vars.length; ++i)
		layout.ifs[vars[i]] = Bonds.expand((nvram[vars[i]] || '').replace(/(\d)(?=eth\d)/g, '$1 '), oldBonds);
	for (var i = 0; i <= MAX_VLAN_ID; ++i)
		layout.ports.push(nvram['vlan'+i+'ports'] || '');
	return layout;
}

function verifyFields(focused, quiet) {
	var ok = 1, used = {}, hwHash = null;
	var layout = savedLayout();
	Bonds.arrangeWan(layout, oldBonds, readBonds());

	for (var k = 0; k < Bonds.MAX; ++k) {
		var on = E('_f_b'+k+'_on').checked;
		var mode = E('_f_b'+k+'_mode').value;
		var ports = [], grp = -1, mixed = 0, msg = '';

		for (var g = 0; g < groups.length; ++g)
			for (var j = 0; j < groups[g].length; ++j) {
				var p = groups[g][j], c = E('_f_b'+k+'_p'+p);
				c.disabled = !on;
				if (on && c.checked) {
					ports.push(p);
					if (grp < 0)
						grp = g;
					else if (grp != g)
						mixed = 1;
					if (used[p] != null)
						msg = portLabel(p)+' is already in bond'+used[p]+'.';
					used[p] = k;
				}
			}

		/* show only what applies: nothing but Enable while off, then the
		 * settings the selected mode uses */
		var rows = {
			mode: on,
			hash: on && (mode != 'active-backup'),
			lacp: on && (mode == '802.3ad'),
			minlinks: on && (mode == '802.3ad'),
			primary: on && (mode == 'active-backup'),
			miimon: on
		};
		for (var r in rows) {
			E('_f_b'+k+'_'+r).disabled = !rows[r];
			elem.display(PR(E('_f_b'+k+'_'+r)), rows[r]);
		}
		elem.display(PR(E('_f_b'+k+'_p'+groups[0][0])), on);
		elem.display(PR(E('b'+k+'_fwd')), on);
		alignPorts(k);
		fillPrimary(k, ports);

		if (on && !msg && ports.length < 2)
			msg = 'Select at least two ports.';
		if (on && !msg && !v_range('_f_b'+k+'_miimon', quiet, 10, 10000))
			ok = 0;
		if (on && !msg && (mode == '802.3ad') && !v_range('_f_b'+k+'_minlinks', quiet, 0, ports.length))
			ok = 0;

		var fwd = '';
		if (on && !msg) {
			var b = readBond(k);
			if (Bonds.carriesWan(layout, ports[0]))
				fwd = 'Software (CPU) &ndash; carries the WAN; hardware NAT does not work over a bond, so internet traffic uses the CPU';
			else if (Bonds.hwOffload(b)) {
				if (hwHash != null && hwHash != b.hash) {
					fwd = 'Software (CPU) &ndash; the switch has one hash setting, shared by all its static bonds; this one differs';
				}
				else {
					hwHash = b.hash;
					fwd = 'Hardware (switch), unless this bond carries tagged VLANs';
				}
			}
			else if (mixed)
				fwd = 'Software (CPU) &ndash; the ports are on different switches';
			else
				fwd = 'Software (CPU)';
			if (mixed && (mode == '802.3ad'))
				fwd += '<br><small>LACP only aggregates links running at the same speed; links at a different speed stand by.<\/small>';
		}
		if (msg) {
			fwd = '<span style="color:red">'+msg+'<\/span>';
			ok = 0;
		}
		elem.setInnerHTML('b'+k+'_fwd', fwd || '&nbsp;'); /* never empty: the row would change height */
	}

	var steer = E('_f_bond_steering').checked;
	elem.display('steering_off_note', steer && nvram.packet_steering == '0');

	showPorts();

	return ok;
}

function save() {
	if (!verifyFields(null, 0))
		return;

	var fom = E('t_fom');
	var newBonds = readBonds();
	var layout = savedLayout();
	var moved = Bonds.arrangeWan(layout, oldBonds, newBonds);

	var err = Bonds.checkLayout(newBonds, function(i) { return layout.ports[i]; });
	if (err) {
		alert(err);
		return;
	}

	var lanPorts = 0;
	for (var v in layout.ifs) {
		fom[v].value = Bonds.collapse(layout.ifs[v], newBonds);
		if (v.match(/^lan/) && layout.ifs[v].match(/(^| )eth\d/))
			lanPorts = 1;
	}
	for (var i = 0; i <= MAX_VLAN_ID; ++i)
		fom['vlan'+i+'ports'].value = layout.ports[i];

	fom.bond_list.value = Bonds.format(newBonds);
	fom.bond_steering.value = E('_f_bond_steering').checked ? 1 : 0;

	var msg = 'Router must be rebooted to proceed.';
	if (moved.joined.length)
		msg += '\n\nBonded with a WAN port, so moved to the same VLANs as that port: '+moved.joined.map(portLabel).join(', ')+'.';
	if (moved.left.length)
		msg += '\n\nNo longer bonded with the WAN, so left without a VLAN: '+moved.left.map(portLabel).join(', ')+'. Assign them on Advanced: VLAN to use them again.';
	if (!lanPorts)
		msg += '\n\nNo Ethernet port will be left in the LAN: the router will only be reachable over Wi-Fi.';
	if (newBonds.length)
		msg += '\n\nMake sure the device on the other end is configured with the same bond mode first. A computer connected only through these ports may lose access until it is.';
	if (confirm(msg+'\n\nCommit changes to NVRAM and reboot now?'))
		form.submit(fom, 0);
}

/* /proc/net/bonding/<bond> -> { mode, active, partner, slaves: [{ name, mii, speed, actor, partnerState }] } */
function parseBond(text) {
	var r = { mode: '', mii: '', active: '', partner: '', slaves: [] };
	var lines = text.split('\n'), cur = null, side = '';

	for (var i = 0; i < lines.length; ++i) {
		var l = lines[i].replace(/^\s+/, ''), m;
		if ((m = l.match(/^Bonding Mode: (.*)$/)))
			r.mode = m[1];
		else if ((m = l.match(/^Slave Interface: (\S+)/))) {
			cur = { name: m[1], mii: '', speed: '', actor: '', partnerState: '' };
			r.slaves.push(cur);
			side = '';
		}
		else if ((m = l.match(/^MII Status: (\S+)/))) {
			if (cur)
				cur.mii = m[1];
			else
				r.mii = m[1];
		}
		else if ((m = l.match(/^Speed: (.*)$/)) && cur)
			cur.speed = m[1];
		else if ((m = l.match(/^Currently Active Slave: (\S+)/)))
			r.active = m[1];
		else if ((m = l.match(/^Partner Mac Address: (\S+)/)) && !cur)
			r.partner = m[1];
		else if (l.match(/^details actor lacp pdu/))
			side = 'actor';
		else if (l.match(/^details partner lacp pdu/))
			side = 'partner';
		else if ((m = l.match(/^port state: (\d+)/)) && cur) {
			if (side == 'actor')
				cur.actor = m[1];
			else if (side == 'partner')
				cur.partnerState = m[1];
		}
	}
	return r;
}

function lacpState(s) {
	if (s === '')
		return '';
	var n = parseInt(s, 10);
	/* bits 3-5: synchronization, collecting, distributing */
	return s+((n & 0x38) == 0x38 ? ' (in use)' : ' (not in use)');
}

function showStatus() {
	var t = [];

	/* the kernel keeps an idle bond0 when none is configured; list only ours */
	var shown = [];
	if (typeof bondstatus != 'undefined')
		for (var i = 0; i < bondstatus.length; ++i) {
			var m = bondstatus[i].name.match(/^bond(\d+)$/);
			if (m && savedBond(parseInt(m[1], 10)))
				shown.push(bondstatus[i]);
		}
	bondstatus = shown;

	if (!bondstatus.length) {
		elem.setInnerHTML('status', '<i>No bonds.<\/i>');
		return;
	}

	t.push('<table class="tomato-grid"><tr class="header"><td>Bond<\/td><td>Mode<\/td><td>Port<\/td><td>Link<\/td><td>Speed<\/td><td>LACP (router \/ partner)<\/td><\/tr>');
	for (var i = 0; i < bondstatus.length; ++i) {
		var b = parseBond(bondstatus[i].text);
		var name = escapeHTML(bondstatus[i].name);
		if (b.partner && b.partner != '00:00:00:00:00:00')
			name += '<br><small>partner '+escapeHTML(b.partner)+'<\/small>';
		if (!b.slaves.length)
			t.push('<tr><td>'+name+'<\/td><td>'+escapeHTML(b.mode)+'<\/td><td colspan="4"><i>no ports<\/i><\/td><\/tr>');
		for (var j = 0; j < b.slaves.length; ++j) {
			var s = b.slaves[j];
			var port = escapeHTML(ifLabel(s.name))+((b.active == s.name) ? ' <small>(active)<\/small>' : '');
			var lacp = (s.actor !== '') ? escapeHTML(lacpState(s.actor)+' / '+lacpState(s.partnerState)) : '';
			t.push('<tr>'+((j == 0) ? '<td rowspan="'+b.slaves.length+'">'+name+'<\/td><td rowspan="'+b.slaves.length+'">'+escapeHTML(b.mode)+'<\/td>' : '')+
			       '<td>'+port+'<\/td><td>'+escapeHTML(s.mii)+'<\/td><td>'+escapeHTML(s.speed)+'<\/td><td>'+lacp+'<\/td><\/tr>');
		}
	}
	t.push('<\/table>');
	elem.setInnerHTML('status', t.join(''));
}

function init() {
	restoreVisibility(cprefix, 'notes');
	showStatus();
	ref.initPage(3000, 3);
	eventHandler();
	window.addEventListener('resize', function() {
		for (var k = 0; k < Bonds.MAX; ++k)
			alignPorts(k);
	});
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

<input type="hidden" name="_nextpage" value="advanced-bonding.asp">
<input type="hidden" name="_nextwait" value="30">
<input type="hidden" name="_reboot" value="1">
<input type="hidden" name="_nvset" value="1">
<input type="hidden" name="_commit" value="1">
<input type="hidden" name="bond_list">
<input type="hidden" name="bond_steering">
<script>
(function() {
	var vars = Bonds.ifnameVars();
	for (var i = 0; i < vars.length; ++i)
		W('<input type="hidden" name="'+vars[i]+'">');
	for (var i = 0; i <= MAX_VLAN_ID; ++i)
		W('<input type="hidden" name="vlan'+i+'ports">');
})();
</script>

<!-- / / / -->

<div class="section-title" id="bond-ports-title">Ethernet Ports State</div>
<div class="section" id="bond-ports-section">
	<div id="bond-lines"></div>
	<div id="bond-ports"></div>
	<div id="bond-ports-hw-note" style="display:none"><small><b class="hw-capable">HW</b> - a Static bond made only of these ports can be forwarded by the switch. All other bonds are forwarded by the CPU.</small></div>
	<div id="bond-ports-sw-note" style="display:none"><small>Hardware bonding is not available on this device. All bonds are forwarded by the CPU (software).</small></div>
	<div style="margin-top:6px">Show bonds as <select id="bond-view" autocomplete="off" onchange="setView(this.value)"><option value="lines">Lines</option><option value="boxes">Boxes</option></select></div>
	<script>if (cookie.get(cprefix+'_view') == 'boxes') E('bond-view').value = 'boxes';</script>
</div>

<!-- / / / -->

<script>
for (var k = 0; k < Bonds.MAX; ++k) {
	var b = savedBond(k) || { ports: [], mode: '802.3ad', hash: 'layer3+4', lacp: 'fast', miimon: '100', minlinks: '0', primary: '' };
	var portFields = [], bondable = [].concat.apply([], groups).sort(portOrder);

	for (var j = 0; j < bondable.length; ++j) {
		var p = bondable[j];
		portFields.push({ name: 'f_b'+k+'_p'+p, type: 'checkbox', value: b.ports.indexOf(p) >= 0,
		                  prefix: ((j == 0) ? '<div class="bond-port-row" id="b'+k+'_ports" style="max-width:'+(bondable.length * 64)+'px">' : '')+'<label>',
		                  suffix: '<small'+(hwPort(p) ? ' class="hw-capable" title="'+HW_TITLE+'"' : '')+'>'+portLabel(p)+'<\/small><\/label>'+((j == bondable.length - 1) ? '<\/div>' : '') });
	}

	W('<div class="section-title">bond'+k+'<\/div><div class="section">');
	createFieldTable('', [
		{ title: 'Enable', name: 'f_b'+k+'_on', type: 'checkbox', value: !!savedBond(k) },
		{ title: 'Ports', multi: portFields },
		{ title: 'Mode', name: 'f_b'+k+'_mode', type: 'select', options: Bonds.MODES, value: b.mode },
		{ title: 'Transmit hash policy', name: 'f_b'+k+'_hash', type: 'select', options: Bonds.HASHES, value: b.hash,
		  suffix: ' &nbsp;<small>the other end should use the same<\/small>' },
		{ title: 'LACP rate', name: 'f_b'+k+'_lacp', type: 'select', options: [['fast','Fast (every second)'],['slow','Slow (every 30 seconds)']], value: b.lacp },
		{ title: 'Minimum links', name: 'f_b'+k+'_minlinks', type: 'text', maxlen: 1, size: 3, value: b.minlinks,
		  suffix: ' &nbsp;<small>bond goes down below this many active ports; 0 = never<\/small>' },
		{ title: 'Primary port', name: 'f_b'+k+'_primary', type: 'select', options: [['', 'None']], value: b.primary,
		  suffix: ' &nbsp;<small>used whenever its link is up<\/small>' },
		{ title: 'Link check interval', name: 'f_b'+k+'_miimon', type: 'text', maxlen: 5, size: 5, value: b.miimon, suffix: ' <small>ms<\/small>' },
		{ title: 'Forwarding', rid: 'b'+k+'_fwd_row', text: '<span id="b'+k+'_fwd">&nbsp;<\/span>' }
	]);
	W('<\/div>');
}
</script>

<!-- / / / -->

<div class="section-title">Packet Steering</div>
<div class="section">
	<script>
		createFieldTable('', [
			{ title: 'Optimize for software bonds', name: 'f_bond_steering', type: 'checkbox', value: nvram.bond_steering == '1',
			  suffix: ' &nbsp;<small>spreads wired packet processing over more CPU cores and enlarges the switch queues<\/small>' }
		]);
	</script>
	<div class="fields"><small>
		LACP and active-backup bonds, and static bonds that carry tagged VLANs, are forwarded by the CPU. This setting gives each Ethernet NAPI thread its own CPU core, spreads receive processing over the remaining cores and raises the fq_codel memory limit on the switch's CPU port to 32 MiB.
		<b>Wi-Fi then shares a core with that receive processing, so Wi-Fi throughput may drop under heavy simultaneous wired load.</b>
		With this setting off, packet steering behaves exactly as without bonding.
		<span id="steering_off_note" style="display:none"><br><b>Packet steering is disabled (Advanced: Firewall), so this setting has no effect.</b></span>
	</small></div>
</div>

<!-- / / / -->

<div class="section-title">Status</div>
<div class="section">
	<div id="status"></div>
	<script>genStdRefresh(1, 0, 'ref.toggle()');</script>
</div>

<!-- / / / -->

<div class="section-title">Notes <small><i><a href="javascript:toggleVisibility(cprefix,'notes');"><span id="sesdiv_notes_showhide">(Show)</span></a></i></small></div>
<div class="section" id="sesdiv_notes" style="display:none">
	<ul>
		<li><b>Bonds and VLANs</b> - A bond is one port made of several links. Put its ports in the same VLANs first (Advanced: VLAN), tagged the same way; the bond then carries exactly those VLANs. A bond can carry several VLANs.</li>
		<li><b>802.3ad (LACP)</b> - Needs LACP on the other end. Each link is checked by LACP, so a link that keeps its carrier but stops passing traffic is taken out. Forwarded by the CPU.</li>
		<li><b>Static (balance-xor)</b> - Needs a static bond with the same hash policy on the other end. A link is only taken out when it goes down. Where marked, forwarded by the switch at full speed.</li>
		<li><b>Active-backup</b> - One link carries traffic, the others stand by. Works with any switch.</li>
		<li><b>Hash policy</b> - Each flow stays on one link, so a single transfer never exceeds one link's speed. Layer 3+4 spreads many flows best.</li>
		<li><b>WAN</b> - Ports bonded with a WAN port are moved to its VLANs. A bond can carry the WAN and the LAN as separate VLANs, at least one of them tagged. Hardware NAT does not work over a bond, so internet traffic is forwarded by the CPU. Ports taken out of a WAN's bond are left without a VLAN.</li>
		<li><b>Different switches</b> - Ports on different switches can be bonded, but such a bond is always forwarded by the CPU.</li>
		<li>Changes take effect after a reboot.</li>
	</ul>
</div>

<!-- / / / -->

<div id="footer">
	<span id="footer-msg"></span>
	<input type="button" value="Save" id="save-button" onclick="save()">
	<input type="button" value="Cancel" id="cancel-button" onclick="reloadPage();">
</div>

</td></tr>
</table>
</form>
<script>verifyFields(null, true);</script>
</body>
</html>
