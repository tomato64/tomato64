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

<script>

//	<% nvram("t_model_name,nics,bond_list,bond_steering,bond_portgroups,bond_hwxor,packet_steering,lan_ifnames,wan_ifnameX,vlan0ports,vlan1ports,vlan2ports,vlan3ports,vlan4ports,vlan5ports,vlan6ports,vlan7ports,vlan8ports,vlan9ports,vlan10ports,vlan11ports,vlan12ports,vlan13ports,vlan14ports,vlan15ports,vlan0hwname,vlan1hwname,vlan2hwname,vlan3hwname,vlan4hwname,vlan5hwname,vlan6hwname,vlan7hwname,vlan8hwname,vlan9hwname,vlan10hwname,vlan11hwname,vlan12hwname,vlan13hwname,vlan14hwname,vlan15hwname"); %>

//	<% bondstatus(); %>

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

function readBonds() {
	var out = [];
	for (var k = 0; k < Bonds.MAX; ++k) {
		var b = readBond(k);
		if (b)
			out.push(b);
	}
	return out;
}

function fillPrimary(k, ports) {
	var sel = E('_f_b'+k+'_primary'), cur = sel.value;
	if (cur == '' && oldBonds[k])
		cur = oldBonds[k].primary;
	sel.options.length = 0;
	sel.options[0] = new Option('None', '');
	for (var i = 0; i < ports.length; ++i)
		sel.options[sel.options.length] = new Option(portLabel(ports[i]), ports[i].toString());
	sel.value = (ports.indexOf(parseInt(cur, 10)) >= 0) ? cur : '';
}

function verifyFields(focused, quiet) {
	var ok = 1, used = {}, hwHash = null;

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
			if (Bonds.hwOffload(b)) {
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
		elem.setInnerHTML('b'+k+'_fwd', fwd);

		elem.setInnerHTML('b'+k+'_msg', msg);
		if (msg)
			ok = 0;
	}

	var steer = E('_f_bond_steering').checked;
	elem.display('steering_off_note', steer && nvram.packet_steering == '0');

	return ok;
}

function save() {
	if (!verifyFields(null, 0))
		return;

	var fom = E('t_fom');
	var newBonds = readBonds();
	var vars = Bonds.ifnameVars();
	var wanIfs = [];

	for (var i = 0; i < vars.length; ++i) {
		var expanded = Bonds.expand(nvram[vars[i]], oldBonds);
		if (vars[i].match(/^wan\d*_ifnameX$/))
			wanIfs = wanIfs.concat(expanded.split(' '));
		fom[vars[i]].value = Bonds.collapse(expanded, newBonds);
	}

	var err = Bonds.checkLayout(newBonds, function(i) { return nvram['vlan'+i+'ports']; }, wanIfs);
	if (err) {
		alert(err);
		return;
	}

	fom.bond_list.value = Bonds.format(newBonds);
	fom.bond_steering.value = E('_f_bond_steering').checked ? 1 : 0;

	var msg = 'Router must be rebooted to proceed.';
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
			if (m && parseInt(m[1], 10) < oldBonds.length)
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
})();
</script>

<!-- / / / -->

<script>
for (var k = 0; k < Bonds.MAX; ++k) {
	var b = oldBonds[k] || { ports: [], mode: '802.3ad', hash: 'layer3+4', lacp: 'fast', miimon: '100', minlinks: '0', primary: '' };
	var portFields = [];

	for (var g = 0; g < groups.length; ++g) {
		for (var j = 0; j < groups[g].length; ++j) {
			var p = groups[g][j];
			/* box and label wrap as one; a narrow window moves whole ports */
			portFields.push({ name: 'f_b'+k+'_p'+p, type: 'checkbox', value: b.ports.indexOf(p) >= 0,
			                  prefix: '<span style="white-space:nowrap;margin-right:0.5em">',
			                  suffix: '<label for="_f_b'+k+'_p'+p+'">'+portLabel(p)+'<\/label><\/span> ' });
		}
		if (g < groups.length - 1)
			portFields.push({ suffix: '<span style="margin-right:0.5em">|<\/span> ' });
	}
	portFields.push({ suffix: ' <span id="b'+k+'_msg" style="color:red"><\/span>' });

	W('<div class="section-title">bond'+k+'<\/div><div class="section">');
	createFieldTable('', [
		{ title: 'Enable', name: 'f_b'+k+'_on', type: 'checkbox', value: !!oldBonds[k] },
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
		{ title: 'Forwarding', text: '<span id="b'+k+'_fwd"><\/span>' }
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
		<li><b>LAN only</b> - A port carrying a WAN can't be bonded. Ports on different switches can be bonded, but such a bond is always forwarded by the CPU.</li>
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
