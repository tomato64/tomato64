<!DOCTYPE html>
<!--
	Tomato64 Docker
	Copyright (C) 2026 Lance Fredrickson
	lancethepants@gmail.com
-->

<html lang="en-GB">
<head>
<meta http-equiv="content-type" content="text/html;charset=utf-8">
<meta name="robots" content="noindex,nofollow">
<title>[<% ident(); %>] Docker</title>
<link rel="stylesheet" type="text/css" href="tomato.css?r=@GIT_HASH@">
<% css(); %>
<style>
/* compact buttons: the themes make every button at least 70-80px wide */
input[type="button"].dbtn {
	min-width: 0;
	width: auto;
	padding: 2px 8px;
	margin: 1px 3px 1px 0;
}
input[type="button"].dbtn.pri {
	background: #af4141;
	border-color: #8a2f2f;
	color: #fff;
	font-weight: bold;
}
input[type="button"].dbtn.go {
	background: #2e6b31;
	border-color: #24552a;
	color: #fff;
	font-weight: bold;
}
input[type="button"].dbtn.danger {
	color: #b02a2a;
	border-color: #d39a9a;
}
.dk-gap {
	display: inline-block;
	width: 8px;
}

/* status */
.dk-status {
	display: flex;
	flex-wrap: wrap;
	align-items: center;
	gap: 6px 14px;
	padding: 8px 12px;
	margin-bottom: 10px;
	border: 1px solid rgba(128,128,128,0.35);
	border-radius: 4px;
}
.dk-status.ok { background: rgba(46,125,50,0.08); border-color: rgba(46,125,50,0.35); }
.dk-status.warn { background: rgba(199,119,0,0.10); border-color: rgba(199,119,0,0.45); }
.dk-status .right { margin-left: auto; }
.dk-dot {
	display: inline-block;
	width: 9px;
	height: 9px;
	border-radius: 50%;
	vertical-align: middle;
	margin-right: 3px;
}
.dk-dot.ok { background: #2e7d32; }
.dk-dot.warn { background: #c77700; }
.dk-dot.off { background: #9e9e9e; }
.dk-dot.err { background: #b3261e; }
.dk-badge {
	display: inline-block;
	padding: 0 7px;
	border-radius: 9px;
	font-size: 11px;
	line-height: 16px;
	border: 1px solid rgba(128,128,128,0.5);
	white-space: nowrap;
	vertical-align: middle;
}
.dk-badge.ok { border-color: rgba(46,125,50,0.6); background: rgba(46,125,50,0.10); }
.dk-badge.warn { border-color: rgba(199,119,0,0.7); background: rgba(199,119,0,0.12); }
.dk-badge.custom { border-color: rgba(175,65,65,0.6); }
.dk-muted { opacity: 0.7; }
.dk-mono { font-family: monospace; }

/* tabs */
.dk-tabs {
	display: flex;
	flex-wrap: wrap;
	gap: 2px;
	border-bottom: 1px solid rgba(128,128,128,0.45);
	padding-left: 4px;
	margin-bottom: 12px;
}
.dk-tab {
	padding: 6px 14px;
	border: 1px solid transparent;
	border-bottom: none;
	margin-bottom: -1px;
	cursor: pointer;
	opacity: 0.75;
	border-radius: 3px 3px 0 0;
	user-select: none;
}
.dk-tab:hover { opacity: 1; }
.dk-tab.on {
	opacity: 1;
	font-weight: bold;
	border-color: rgba(128,128,128,0.45);
	border-top: 2px solid #af4141;
}
.dk-pane { display: none; }
.dk-pane.on { display: block; }
.dk-toolbar {
	display: flex;
	flex-wrap: wrap;
	align-items: center;
	gap: 6px 10px;
	margin-bottom: 8px;
}
.dk-toolbar .right { margin-left: auto; }

/* tables */
table.dk-t {
	width: 100%;
	border-collapse: collapse;
	border: 1px solid rgba(128,128,128,0.35);
	margin-bottom: 6px;
}
table.dk-t th {
	text-align: left;
	padding: 5px 7px;
	background: rgba(128,128,128,0.15);
	font-weight: bold;
}
table.dk-t td {
	padding: 5px 7px;
	border-top: 1px solid rgba(128,128,128,0.22);
	vertical-align: middle;
}
table.dk-t td.c, table.dk-t th.c { text-align: center; }
table.dk-t td.r { text-align: right; white-space: nowrap; }
table.dk-t tr.sub > td { border-top: none; padding: 0 7px 10px 30px; }
table.dk-t table.dk-t { margin: 0; }
table.dk-t tr.orphan td { background: rgba(199,119,0,0.10); }
.dk-expand {
	cursor: pointer;
	user-select: none;
	-webkit-user-select: none;
	display: inline-block;
	width: 22px;
	height: 22px;
	line-height: 22px;
	text-align: center;
	font-size: 18px;
	border-radius: 3px;
}
.dk-expand:hover { background: rgba(128,128,128,0.2); }
.dk-ports div { white-space: nowrap; margin: 1px 0; }
/* no text selection: a press that moves a pixel would select the text and not tick */
.dk-ticks label { margin-right: 8px; white-space: nowrap; user-select: none; -webkit-user-select: none; cursor: pointer; }
.dk-nowrap { white-space: nowrap; }
td.dk-wrap { white-space: normal; line-height: 1.9; }
/* a container: line 1 name/state/usage/buttons, line 2 its firewall ticks */
table.dk-ctr td { vertical-align: top; }
table.dk-ctr tr.dk-net td { border-top: none; padding-top: 0; padding-bottom: 8px; }
.dk-img { display: inline-block; max-width: 22em; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; vertical-align: bottom; }
.dk-fw { display: grid; grid-template-columns: max-content minmax(0, 1fr); gap: 3px 12px; align-items: baseline; }
.dk-lbl { opacity: 0.75; }
.dk-port { margin: 1px 0; line-height: 1.9; }	/* wraps between ticks (8 bridges), never inside one */
.dk-pnum { display: inline-block; min-width: 9em; }
.dk-sec { margin: 14px 0 6px; font-size: 14px; }

/* Apps tab */
.dk-apps { display: grid; grid-template-columns: repeat(auto-fill, minmax(320px, 1fr)); gap: 12px; }
.dk-app { border: 1px solid rgba(128,128,128,0.35); border-radius: 5px; padding: 10px 12px; display: flex; flex-direction: column; gap: 6px; }
.dk-app .title { font-size: 14px; font-weight: bold; }
.dk-app .row { display: flex; flex-wrap: wrap; align-items: center; gap: 4px 12px; }
.dk-app label { white-space: nowrap; }
.dk-app .foot { display: flex; flex-wrap: wrap; align-items: center; gap: 6px 10px; margin-top: auto; padding-top: 4px; }
.dk-app .notes { margin: 0; padding-left: 18px; }
.dk-app .notes li { margin: 2px 0; }

/* stack / log window, and the Delete stack question */
#dk-win, #dk-ask {
	display: none;
	position: fixed;
	left: 0;
	top: 0;
	right: 0;
	bottom: 0;
	background: rgba(20,20,20,0.55);
	z-index: 1000;
	overflow-y: auto;
}
#dk-dlg {
	width: 880px;
	max-width: calc(100% - 24px);
	margin: 40px auto;
	border-radius: 6px;
	box-shadow: 0 10px 40px rgba(0,0,0,0.4);
}
#dk-ask .dk-dlg { width: 560px; }
#dk-ask .dk-dlg-body p { margin: 4px 0 10px; }
#dk-ask label { display: flex; gap: 8px; align-items: flex-start; cursor: pointer; }
#dk-ask label input { margin-top: 2px; flex: none; }
.dk-dlg-head, .dk-dlg-foot {
	display: flex;
	flex-wrap: wrap;
	align-items: center;
	gap: 6px 10px;
	padding: 12px 16px;
}
.dk-dlg-head { border-bottom: 1px solid rgba(128,128,128,0.35); }
.dk-dlg-head .title { font-size: 16px; font-weight: bold; }
.dk-dlg-foot { border-top: 1px solid rgba(128,128,128,0.35); }
.dk-dlg-head .right, .dk-dlg-foot .right { margin-left: auto; }
.dk-dlg-body { padding: 10px 16px; }
.dk-fields {
	display: flex;
	flex-wrap: wrap;
	gap: 10px 16px;
	padding: 10px 16px 0;
}
.dk-fields label { display: flex; flex-direction: column; gap: 3px; font-weight: bold; }
.dk-fields .hint { font-weight: normal; }
.dk-dlg .dk-tabs { margin: 8px 16px 0; }
#dk-editor {
	width: 100%;
	height: 460px;
	box-sizing: border-box;
	font-family: monospace;
	font-size: 12px;
	resize: vertical;
	tab-size: 2;
}
#dk-log {
	width: 100%;
	height: 460px;
	box-sizing: border-box;
	font-family: monospace;
	font-size: 12px;
	background: #1d1f21;
	color: #d8dcd8;
	border: 1px solid #000;
	border-radius: 4px;
	padding: 8px 10px;
	resize: vertical;
}
#dk-msg { margin-top: 6px; }
#dk-msg .ok { padding: 5px 8px; border-radius: 3px; background: rgba(46,125,50,0.12); border: 1px solid rgba(46,125,50,0.4); }
#dk-msg pre { white-space: pre-wrap; margin: 4px 0 0; padding: 6px 8px; border-radius: 3px; background: rgba(179,38,30,0.08); border: 1px solid rgba(179,38,30,0.35); }

/* unsaved changes */
#dk-bar {
	display: none;
	position: fixed;
	left: 0;
	right: 0;
	bottom: 0;
	z-index: 900;
	padding: 10px 18px;
	background: #fff8e1;
	color: #222;
	border-top: 2px solid #e0b25c;
	box-shadow: 0 -2px 8px rgba(0,0,0,0.15);
	align-items: center;
	flex-wrap: wrap;
	gap: 6px 12px;
}
#dk-bar .right { margin-left: auto; }
#dk-bar.restart #dk-bar-text { color: #7a3a00; font-weight: bold; }
#dk-spacer { height: 0; }
</style>
<script src="tomato.js?r=@GIT_HASH@"></script>

<script>
//	<% nvram("t_model_name,docker_enable,docker_storage,docker_uuid,docker_pool,docker_bip,docker_stacks,docker_up_timeout,docker_late_delay,docker_access,docker_access_def,docker_expose,docker_expose_def,lan_ifname,usb_enable,usb_storage,usb_automount,wg0_enable,wg1_enable,wg2_enable,wg0_com,wg1_com,wg2_com,vpns_eas,vpns1_if,vpns2_if,vpns3_if,vpns4_if"); %>

var cprefix = 'admin_docker';
var MODES = [[0, 'Manual'], [1, 'Early'], [2, 'After WAN'], [3, 'Late']];
var MODE_HINT = 'Early: once the storage is ready, before the WAN.<br>After WAN: once the internet is up.<br>Late: after all boot services.<br>Manual: only with Up.';
var STATES = { running: 'Docker is running', starting: 'Docker is starting', storage: 'Waiting for storage', stopped: 'Docker is stopped', error: 'Docker could not start' };
var TABS = ['stacks', 'containers', 'access', 'images', 'apps', 'settings'];

/* Loaded by its plain name (an old link or bookmark): go to the page of the
 * last tab used, before the menu is drawn, so the Docker menu opens on it. */
if (myName() == 'docker.asp')
	location.replace('docker-'+(TABS.indexOf(cookie.get(cprefix+'_tab')) != -1 ? cookie.get(cprefix+'_tab') : 'stacks')+'.asp');
var NEW_COMPOSE = 'services:\n  app:\n    image: \n    restart: unless-stopped\n    ports:\n      - "8080:80"\n';

/* settings that need dockerd restarted when changed */
var DAEMON_KEYS = ['docker_enable', 'docker_storage', 'docker_uuid', 'docker_pool', 'docker_bip'];
/* everything the bar's Save stores; the stack list is saved by itself, straight away */
var SAVE_KEYS = DAEMON_KEYS.concat(['docker_up_timeout', 'docker_late_delay', 'docker_access', 'docker_access_def', 'docker_expose', 'docker_expose_def']);
var KEY_NAMES = { docker_enable: 'Enable Docker', docker_storage: 'Storage', docker_uuid: 'Partition', docker_pool: 'Stack address pool',
	docker_bip: 'docker0 address', docker_up_timeout: 'Compose time limit', docker_late_delay: 'Late-stage delay',
	docker_access: 'what containers can connect to', docker_access_def: 'default outgoing', docker_expose: 'who can connect to ports',
	docker_expose_def: 'default incoming' };

/* called by form.submit() once a save went through: the bar compares against these */
function update_nvram(fom) {
	for (var i = 0; i < fom.length; ++i) {
		if (fom[i].name in nvram)
			nvram[fom[i].name] = fom[i].value;
	}
	updateBar();
}

function submit_complete() {
	updateBar();
}

var dstate = null;	/* docker/state */
var dps = null;		/* docker/ps */
var dinfo = null;	/* docker/info */
var dstats = null, dstatsPrev = null;	/* docker/stats: {id: [mem, cpu usec]}, with the time taken */
var dimages = null;
var dplans = null;	/* docker/plans: per saved stack, what its compose file makes, or null */
var curTab = 'stacks';
var expanded = {};

/* LAN bridges that exist */
var lans = [];
for (var i = 0; i <= MAX_BRIDGE_ID; ++i) {
	var ifn = nvram[(i == 0) ? 'lan_ifname' : 'lan'+i+'_ifname'];
	if (ifn && ifn.indexOf('br') == 0) lans.push(ifn);
}

/* A VPN server is on: a WireGuard interface not set to 'External - VPN
 * Provider' (com 3), or an OpenVPN TUN server started with the router. The
 * firewall covers every such tunnel; the page only offers the VPN tick
 * when one is on, or when a rule or the default already uses it. */
var vpnServer = (function() {
	var i, e = (nvram.vpns_eas || '').split(',');
	for (i = 0; i < 3; ++i)
		if (nvram['wg'+i+'_enable'] == '1' && nvram['wg'+i+'_com'] != '3') return 1;
	for (i = 0; i < e.length; ++i)
		if (e[i] * 1 >= 1 && e[i] * 1 <= 4 && nvram['vpns'+(e[i] * 1)+'_if'] == 'tun') return 1;
	return 0;
})();

/* the "who can connect" choices: WAN, the LAN bridges, and VPN where it applies */
function fromAll() {
	var all = ['wan'].concat(lans), vpn = vpnServer || inList(nvram.docker_expose_def, 'vpn'), i;
	for (i = 0; !vpn && i < expose.length; ++i)
		if (expose[i].from.indexOf('vpn') != -1) vpn = 1;
	return vpn ? all.concat(['vpn']) : all;
}

function fromLabel(w) {
	if (w == 'wan') return 'WAN';
	if (w == 'vpn') return '<span title="Clients of the WireGuard and OpenVPN servers on this router">VPN<\/span>';
	return w;
}

/* "Only from": addresses or networks, comma-separated; null if any is not one */
var SRC_MAX = 16;
function parseSrc(v) {
	var l = v.split(/[\s,]+/), out = [], i;
	for (i = 0; i < l.length; ++i) {
		if (l[i] == '') continue;
		if (!l[i].match(/^\d+\.\d+\.\d+\.\d+(\/\d+)?$/)) return null;
		out.push(l[i]);
	}
	return out.length > SRC_MAX ? null : out;
}

function inList(list, token) {
	return (','+list+',').indexOf(','+token+',') != -1;
}

function modeName(m) {
	for (var i = 0; i < MODES.length; ++i)
		if (MODES[i][0] == m) return MODES[i][1];
	return '?';
}

function q(s) {
	/* a value for a JS string inside an HTML attribute; names here are [A-Za-z0-9_./-] */
	return escapeHTML(String(s).replace(/['\\]/g, ''));
}

/* small row buttons */
function button(label, call, cls, title) {
	return '<input type="button" class="dbtn'+(cls ? ' '+cls : '')+'" value="'+label+'"'+(title ? ' title="'+title+'"' : '')+' onclick="'+call+'">';
}

function dot(cls) {
	return '<span class="dk-dot '+cls+'"><\/span>';
}

function size(b) {
	if (b >= 1073741824) return (b / 1073741824).toFixed(2)+' GB';
	if (b >= 1048576) return (b / 1048576).toFixed(1)+' MB';
	return Math.round(b / 1024)+' KB';
}

function since(sec) {
	sec = Math.max(0, sec);
	var m = Math.floor(sec / 60), s = sec % 60;
	return m+':'+(s < 10 ? '0' : '')+s;
}

/* ----------------------------------------------------------------- data */

/* stacks: [{name, mode, desc}], saved straight to nvram (putStacks) */
var stacks = [];

function parseStacks() {
	var nv = nvram.docker_stacks.split('>'), r, i;
	stacks = [];
	for (i = 0; i < nv.length; ++i) {
		r = nv[i].split('<');
		if (r.length < 2 || r[0] == '') continue;
		stacks.push({ name: r[0], mode: r[1] * 1, desc: r[2] || '' });
	}
	stacks.sort(function(a, b) { return a.name < b.name ? -1 : (a.name > b.name ? 1 : 0); });
}

function stacksString(list) {
	var s = '';
	for (var i = 0; i < list.length; ++i)
		s += list[i].name+'<'+list[i].mode+'<'+list[i].desc.replace(/[<>]/g, '_')+'>';
	return s;
}

function findStack(name) {
	for (var i = 0; i < stacks.length; ++i)
		if (stacks[i].name == name) return stacks[i];
	return null;
}

/* access rules, outgoing: what a container can connect to. [{key, inet, lans: []}] */
var access = [];
/* port rules, incoming: who can connect to a published port. [{on, key, proto, port, from: [], src, desc}] */
var expose = [];

function parseRules() {
	var nv, r, i;

	access = [];
	nv = nvram.docker_access.split('>');
	for (i = 0; i < nv.length; ++i) {
		r = nv[i].split('<');
		if (r.length < 3 || r[0] == '') continue;
		access.push({ key: r[0], inet: r[1] == '1', lans: r[2] ? r[2].split(',') : [] });
	}

	expose = [];
	nv = nvram.docker_expose.split('>');
	for (i = 0; i < nv.length; ++i) {
		r = nv[i].split('<');
		if (r.length < 6 || r[1] == '') continue;
		expose.push({ on: r[0], key: r[1], proto: r[2], port: r[3] * 1, from: r[4] ? r[4].split(',') : [], src: r[5], desc: r[6] || '' });
	}
}

function accessString() {
	var s = '';
	for (var i = 0; i < access.length; ++i)
		s += access[i].key+'<'+(access[i].inet ? 1 : 0)+'<'+access[i].lans.join(',')+'>';
	return s;
}

function exposeString() {
	var s = '', e;
	for (var i = 0; i < expose.length; ++i) {
		e = expose[i];
		s += [e.on, e.key, e.proto, e.port, e.from.join(','), e.src, e.desc].join('<')+'>';
	}
	return s;
}

function accessRule(key) {
	for (var i = 0; i < access.length; ++i)
		if (access[i].key == key) return access[i];
	return null;
}

function portRule(key, proto, port) {
	for (var i = 0; i < expose.length; ++i)
		if (expose[i].key == key && expose[i].proto == proto && expose[i].port == port && expose[i].on == '1') return expose[i];
	return null;
}

/* the defaults, as currently ticked on the Settings tab */
function defAccess() {
	var l = [];
	if (E('_f_def_router').checked) l.push('router');
	for (var i = 0; i < lans.length; ++i) if (E('_f_def_lan_'+lans[i]).checked) l.push(lans[i]);
	return { inet: E('_f_def_inet').checked, lans: l };
}

function defFrom() {
	var l = E('_f_def_from_wan').checked ? ['wan'] : [];
	for (var i = 0; i < lans.length; ++i) if (E('_f_def_from_'+lans[i]).checked) l.push(lans[i]);
	if (E('_f_def_from_vpn') && E('_f_def_from_vpn').checked) l.push('vpn');
	return l;
}

/* ----------------------------------------------------------- containers */

/* compose containers: "stack/service"; others: the container name */
function ctrKey(c) {
	var l = c.Labels || {};
	if (l['com.docker.compose.project'] && l['com.docker.compose.service'])
		return l['com.docker.compose.project']+'/'+l['com.docker.compose.service'];
	return ctrName(c);
}

function ctrName(c) {
	return (c.Names && c.Names[0] || '').replace(/^\//, '');
}

function ctrStack(c) {
	return (c.Labels || {})['com.docker.compose.project'] || '';
}

function isHostNet(c) {
	return c.HostConfig && c.HostConfig.NetworkMode == 'host';
}

/* a stack's containers, in a fixed order (docker/ps order changes from one call to the next) */
function containersOf(stack) {
	var out = [];
	for (var i = 0; dps && i < dps.length; ++i)
		if (ctrStack(dps[i]) == stack) out.push(dps[i]);
	out.sort(function(a, b) { var x = ctrKey(a), y = ctrKey(b); return x < y ? -1 : (x > y ? 1 : 0); });
	return out;
}

/*
 * A saved stack's services that have no container now (the stack is down),
 * from its compose file, shaped like docker/ps entries so the same tables
 * show them: planned set, no Id, State 'planned'.
 */
function plannedOf(stack) {
	var pl = dplans && dplans[stack], out = [], have = {}, i, j, v, pub, ports;

	if (!pl || !pl.s) return out;
	for (i = 0; dps && i < dps.length; ++i)
		if (ctrStack(dps[i]) == stack) have[ctrKey(dps[i])] = 1;
	for (i = 0; i < pl.s.length; ++i) {
		v = pl.s[i];
		if (have[stack+'/'+v.s]) continue;
		ports = [];
		for (j = 0; !v.h && v.p && j < v.p.length; ++j) {
			pub = parseInt(v.p[j].p, 10);
			if (pub > 0) ports.push({ PublicPort: pub, PrivatePort: v.p[j].t, Type: v.p[j].r });
		}
		out.push({ planned: 1, Id: '', Names: ['/'+(v.n || stack+'-'+v.s+'-1')], State: 'planned', Status: '',
			Labels: { 'com.docker.compose.project': stack, 'com.docker.compose.service': v.s },
			Image: v.i || (stack+'-'+v.s), HostConfig: { NetworkMode: v.h ? 'host' : 'default' }, Ports: ports });
	}
	return out;
}

/* a stack's containers, and the services it would create that have none */
function stackRows(stack) {
	var out = containersOf(stack).concat(plannedOf(stack));
	out.sort(function(a, b) { var x = ctrKey(a), y = ctrKey(b); return x < y ? -1 : (x > y ? 1 : 0); });
	return out;
}

/* every container, and every saved stack's services that have none */
function allRows() {
	var out = (dps || []).slice(), i;
	for (i = 0; i < stacks.length; ++i)
		out = out.concat(plannedOf(stacks[i].name));
	return out;
}

/* [class, text] */
function ctrState(c) {
	var st = c.Status || '', m;
	switch (c.State) {
	case 'planned':
		return ['off', 'down'];
	case 'running':
		if (st.indexOf('unhealthy') != -1) return ['warn', 'running, unhealthy'];
		if (st.indexOf('health: starting') != -1) return ['warn', 'starting'];
		if (st.indexOf('healthy') != -1) return ['ok', 'running, healthy'];
		return ['ok', 'running'];
	case 'restarting':
		return ['warn', 'restarting'];
	case 'paused':
		return ['warn', 'paused'];
	case 'created':
		return ['off', 'created'];
	case 'exited':
		m = st.match(/Exited \((\d+)\)/);
		return (m && m[1] != '0') ? ['err', 'exited ('+m[1]+')'] : ['off', 'stopped'];
	}
	return ['err', escapeHTML(c.State || '?')];
}

/* published ports, one per port and protocol (not per address family), sorted: [{pub, priv, proto}] */
function ctrPorts(c) {
	var out = [], seen = {}, p, i;
	for (i = 0; c.Ports && i < c.Ports.length; ++i) {
		p = c.Ports[i];
		if (!p.PublicPort || (p.IP && p.IP.indexOf(':') != -1) || seen[p.PublicPort+'/'+p.Type]) continue;
		seen[p.PublicPort+'/'+p.Type] = 1;
		out.push({ pub: p.PublicPort, priv: p.PrivatePort, proto: p.Type });
	}
	out.sort(function(a, b) { return (a.pub - b.pub) || (a.proto < b.proto ? -1 : (a.proto > b.proto ? 1 : 0)); });
	return out;
}

/* the same, one entry per port number: 5300/tcp and 5300/udp become one {pub, protos: ['tcp', 'udp']} */
function portsMerged(list) {
	var out = [], by = {}, i, p;
	for (i = 0; i < list.length; ++i) {
		p = list[i];
		if (!by[p.pub]) {
			by[p.pub] = { pub: p.pub, priv: p.priv, protos: [] };
			out.push(by[p.pub]);
		}
		if (by[p.pub].protos.indexOf(p.proto) == -1) by[p.pub].protos.push(p.proto);
	}
	out.sort(function(a, b) { return a.pub - b.pub; });
	return out;
}

/* a port number; TCP ones are links (a web page, most likely) */
function portLink(p) {
	var protos = p.protos || [p.proto], s;
	if (protos.indexOf('tcp') == -1)
		s = '<span class="dk-mono">'+p.pub+'<\/span>';
	else
		s = '<a class="dk-mono" href="http://'+escapeHTML(location.hostname)+':'+p.pub+'/" target="_blank" title="Open in a new tab">'+p.pub+'<\/a>';
	if (p.protos && (protos.length > 1 || protos[0] != 'tcp'))
		s += '<span class="dk-muted">/'+protos.join('+')+'<\/span>';
	return s;
}

/* an image reference the way Docker lists it: nginx -> nginx:latest, docker.io/library/x -> x */
function imgNorm(s) {
	var d = '', at = s.indexOf('@'), slash, colon;
	if (at != -1) {
		d = s.substr(at);
		s = s.substr(0, at);
	}
	slash = s.lastIndexOf('/');
	colon = s.lastIndexOf(':');
	if (d) {
		if (colon > slash) s = s.substr(0, colon);	/* name:tag@digest: listed as name@digest */
	}
	else if (colon <= slash)
		s += ':latest';
	return s.replace(/^(index\.)?docker\.io\//, '').replace(/^library\//, '')+d;
}

/* {normalized image: [stack, ...]} for every saved stack's compose file */
function planImages() {
	var out = {}, n, i, v, k;
	for (n in dplans) {
		if (!dplans[n] || !dplans[n].s) continue;
		for (i = 0; i < dplans[n].s.length; ++i) {
			v = dplans[n].s[i];
			k = imgNorm(v.i || (n+'-'+v.s));
			if (!out[k]) out[k] = [];
			if (out[k].indexOf(n) == -1) out[k].push(n);
		}
	}
	return out;
}

/* who uses image M: 'ctr' (a container), [stacks] (only saved stacks' compose files), or null */
function imgUse(m, used, planned) {
	var names = (m.RepoTags || []).concat(m.RepoDigests || []), out = [], i, j, k;
	if (used[m.Id]) return 'ctr';
	for (i = 0; i < names.length; ++i) {
		k = planned[imgNorm(names[i])];
		for (j = 0; k && j < k.length; ++j)
			if (out.indexOf(k[j]) == -1) out.push(k[j]);
	}
	return out.length ? out : null;
}

function imgTag(m) {
	return (m.RepoTags && m.RepoTags.length && m.RepoTags[0] != '<none>:<none>') ? m.RepoTags.join(', ') : '<none>';
}

/* CPU % of one core since the previous sample, and memory */
function usage(c) {
	var a, b, cpu = '', mem = '';
	if (!dstats || !(a = dstats.v[c.Id])) return '';
	mem = size(a[0]);
	if (dstatsPrev && (b = dstatsPrev.v[c.Id]) && dstats.t > dstatsPrev.t)
		cpu = Math.max(0, (a[1] - b[1]) / ((dstats.t - dstatsPrev.t) * 10)).toFixed(1)+'%';
	return (cpu ? cpu+' · ' : '')+mem;
}

/* ------------------------------------------------------------- fetching */

function fetchJSON(url, done) {
	var x = new XmlHttp();
	if (!x) return;
	x.onCompleted = function(text) {
		var j = null;
		try { j = JSON.parse(text); } catch (ex) { }
		done(j);
	}
	x.onError = function() { done(null); }
	x.get(url, '');
}

/* POST an action; the reply is {"ok":true} or {"ok":false,"error":"..."} */
function post(url, vars, what, done) {
	var x = new XmlHttp();
	if (!x) return;
	x.onCompleted = function(text) {
		var j = null;
		try { j = JSON.parse(text); } catch (ex) { }
		if (!j || !j.ok)
			alert(what+': '+(j && j.error ? j.error : 'failed'));
		if (done) done(j && j.ok);
		setTimeout(refresh, 800);
	}
	x.onError = function(ex) { alert(what+': '+ex); if (done) done(0); }
	x.post(url, vars);
}

var lastUpdate = 0;

/* read everything the page shows; DONE (optional) once it is all in */
function refresh(done) {
	var left = 2;
	var fin = function() { if (--left == 0 && done) done(); };

	fetchJSON('docker/plans', function(j) { dplans = j; render(); fin(); });
	fetchJSON('docker/state', function(j) {
		dstate = j;
		lastUpdate = Date.now();
		if (j && j.state == 'running') {
			left += 2;
			fetchJSON('docker/ps', function(p) { dps = p; render(); fin(); });
			fetchJSON('docker/stats', function(t) {
				dstatsPrev = dstats;
				dstats = t ? { t: Date.now(), v: t } : null;
				render();
				fin();
			});
			if (!dinfo)
				fetchJSON('docker/info', function(i) { dinfo = i; render(); });
			if (curTab == 'images')
				fetchJSON('docker/images', function(m) { dimages = m; renderImages(); });
		}
		else {
			dps = null;
			dstats = dstatsPrev = null;
			render();
		}
		fin();
	});
}

/*
 * The usual Tomato refresh control (genStdRefresh: One off / every N, Refresh
 * turning into Stop, the spinner). TomatoRefresh.start() reads one URL; this
 * page reads several, so only start() is replaced, scheduling as the original.
 */
var ref = new TomatoRefresh('', '', 0, cprefix+'_refresh');

ref.start = function() {
	var e, p = this;

	if ((e = E('refresh-time')) != null) {
		cookie.set(this.cookieTag, e.value);
		this.refreshTime = e.value * 1000;
	}
	this.updateUI('start');
	if ((e = E('refresh-button')) != null && e.value == 'Refresh')
		this.once = 1;
	this.running = 1;

	refresh(function() {
		if (!p.running) {
			p.stop();
			return;
		}
		if ((p.refreshTime > 0) && (!p.once)) {
			p.updateUI('wait');
			p.timer.start(Math.round(p.refreshTime));
		}
		else
			p.stop();
	});
}
/* the constructor bound its timer to the original start() */
ref.timer = new TomatoTimer(THIS(ref, ref.start));

function running() {
	return dstate && dstate.state == 'running';
}

/* ------------------------------------------------------------- rendering */

/*
 * The panes are rebuilt on every refresh. Rebuilding one between a press and
 * its release replaces the button or tick box under the pointer, and the
 * click is lost: so the same HTML is not written again, and while a press is
 * held, writes wait for its release.
 */
var shown = {}, held = {}, pressed = 0;

function setHTML(id, html) {
	if (shown[id] === html) {
		delete held[id];
		return;
	}
	if (pressed && (Date.now() - pressed < 5000)) {	/* a release outside the window is never seen */
		held[id] = html;
		return;
	}
	shown[id] = html;
	delete held[id];
	elem.setInnerHTML(id, html);
}

function pressStart(ev) {
	if (ev.button === undefined || ev.button == 0) pressed = Date.now();
}

function pressEnd() {
	/* after the click this release makes */
	setTimeout(function() {
		var id;
		pressed = 0;
		for (id in held) setHTML(id, held[id]);
	}, 0);
}

function render() {
	renderStatus();
	optHint();
	if (curTab == 'stacks') renderStacks();
	else if (curTab == 'containers') renderContainers();
	else if (curTab == 'access') renderAccess();
	else if (curTab == 'images') renderImages();
	else if (curTab == 'apps') renderApps();
	renderWin();
}

/* Why a USB partition will never be mounted, if a USB setting stops hotplug
 * from mounting it; '' when that is not the case. A build without USB has none
 * of these settings ('' rather than '0'), and an internal partition is mounted
 * by the worker itself. */
function usbBlocker() {
	var link = '<a href="nas-usb.asp">USB and NAS &rarr; USB Support<\/a>', p = null, i;

	for (i = 0; i < parts.length; ++i) if (parts[i].uuid == nvram.docker_uuid) p = parts[i];
	if (p && !p.usb) return '';
	if (nvram.usb_enable == '0') return 'USB support is off, so a USB drive is never mounted. Turn it on in '+link+'.';
	if (nvram.usb_storage == '0') return 'USB storage support is off, so a USB drive is never mounted. Turn it on in '+link+'.';
	if (nvram.usb_automount == '0') return 'Automount is off, so a USB drive is not mounted by itself. Turn it on in '+link+', or mount the partition yourself.';
	return '';
}

function renderStatus() {
	var st = dstate ? dstate.state : 'stopped', s, t, run = 0, mem = 0, i, cls;

	cls = (st == 'running') ? 'ok' : ((st == 'starting' || st == 'storage' || st == 'error') ? 'warn' : '');
	s = dot(cls || 'off')+'<b>'+(STATES[st] || escapeHTML(st))+'<\/b>';
	if (dinfo && dinfo.ServerVersion && st == 'running')
		s += '<span class="dk-muted">Docker '+escapeHTML(dinfo.ServerVersion)+' · '+escapeHTML(dinfo.Driver || '')+'<\/span>';
	if (dstate && dstate.root)
		s += '<span class="dk-muted">data in <span class="dk-mono">'+escapeHTML(dstate.root)+'<\/span><\/span>';
	if (dps) {
		for (i = 0; i < dps.length; ++i) {
			if (dps[i].State == 'running') ++run;
			if (dstats && dstats.v[dps[i].Id]) mem += dstats.v[dps[i].Id][0];
		}
		s += '<span class="right">'+run+' of '+dps.length+' containers running'+(mem ? ' · '+size(mem)+' RAM' : '')+'<\/span>';
	}
	if (st == 'storage' && nvram.docker_storage == '1') {
		t = usbBlocker();
		s += '<div style="width:100%"><small>Waiting for the partition to be mounted.'+(t ? ' '+t : '')+'<\/small><\/div>';
	}
	if (st == 'stopped' && nvram.docker_enable != '1')
		s += '<span class="right">Docker is off. Turn it on in <a href="javascript:showTab(\'settings\')">Settings<\/a>.<\/span>';

	E('dk-status').className = 'dk-status '+cls;
	setHTML('dk-status', s);
}

/* last action, when it went wrong: a warning badge (the row shows the current state) */
function resultBadge(name) {
	var r = (dstate && dstate.stacks && dstate.stacks[name]) ? dstate.stacks[name].split(' ') : null, t, why;
	if (!r || r[1] == '0' || r[1] == '-3') return '';	/* -3: ended, exit code lost; the row shows how it is */
	t = new Date(r[2] * 1000).toLocaleTimeString();
	why = (r[1] == '-1') ? 'timed out' : (r[1] == '-2' ? 'found no compose.yaml' : 'failed ('+escapeHTML(r[1])+')');
	return ' <span class="dk-badge warn" title="'+escapeHTML(r[0])+' at '+t+'; see its log">&#9888; last '+escapeHTML(r[0])+' '+why+'<\/span>';
}

/* "up 1795035477" -> ['up', seconds] while a job is queued or running */
function stackBusy(name) {
	var b = (dstate && dstate.busy && dstate.busy[name]) ? dstate.busy[name].split(' ') : null;
	if (!b) return null;
	return [b[0], (dstate.now || 0) - (b[1] * 1 || 0)];
}

function busyText(b) {
	if (b[0] == 'queued') return 'waiting to start';
	return b[0].charAt(0).toUpperCase()+b[0].substr(1)+' in progress, '+since(b[1]);
}

function stackHeld(name) {
	return dstate && dstate.held && (name in dstate.held);
}

function stackButtons(n, inWin) {
	var s = '', c = containersOf(n), up = 0, i;

	for (i = 0; i < c.length; ++i) if (c[i].State == 'running') up = 1;
	if (!running()) return '';
	if (stackBusy(n)) return '';
	if (up) {
		s += button('Restart', "stackAction('restart','"+q(n)+"')");
		s += button('Update', "stackAction('update','"+q(n)+"')", '', 'Download newer images and recreate the containers whose image changed');
		s += button('Down', "stackAction('down','"+q(n)+"')", 'danger');
	}
	else {
		s += button('Up', "stackAction('up','"+q(n)+"')", 'go');
		s += button('Pull', "stackAction('pull','"+q(n)+"')", '', 'Download newer images; Up then uses them');
	}
	return s;
}

function stackSummary(n) {
	var c = containersOf(n), run = 0, health = '', st, b, i, s = '';

	b = stackBusy(n);
	for (i = 0; i < c.length; ++i) {
		st = ctrState(c[i]);
		s += dot(st[0]);
		if (c[i].State == 'running') ++run;
		if (st[1].indexOf('unhealthy') != -1) health = 'unhealthy';
		else if (st[1].indexOf('healthy') != -1 && health == '') health = 'healthy';
	}
	if (!dps)
		s = '<span class="dk-muted">-<\/span>';
	else if (c.length == 0)
		s = dot('off')+'<span class="dk-muted">'+(stackHeld(n) ? 'down (held until Up)' : 'down')+'<\/span>';
	else {
		s += ' '+run+' / '+c.length+' running';
		if (health == 'healthy') s += ' <span class="dk-badge ok">healthy<\/span>';
		if (health == 'unhealthy') s += ' <span class="dk-badge warn">unhealthy<\/span>';
	}
	if (b) s += ' <span class="dk-badge warn">'+busyText(b)+'<\/span>';
	else s += resultBadge(n);
	return s;
}

function renderStacks() {
	var s, i, j, k, n, c, ports;

	if (stacks.length == 0) {
		setHTML('dk-stacks', '<p><i>No stacks yet.<\/i> A stack is a set of containers from one compose file, usually the one the image\'s documentation gives. Press <b>+ New stack<\/b> to add one.<\/p>');
		return;
	}

	s = '<table class="dk-t"><tr><th style="width:22px"><\/th><th>Stack<\/th><th>Start<\/th><th>Containers<\/th><th>Ports<\/th><th class="c" style="text-align:right">Actions<\/th><\/tr>';
	for (i = 0; i < stacks.length; ++i) {
		n = stacks[i].name;
		c = stackRows(n);
		ports = [];
		for (j = 0; j < c.length; ++j)
			ports = ports.concat(ctrPorts(c[j]));
		ports = portsMerged(ports).map(portLink);
		s += '<tr><td>'+(c.length ? '<span class="dk-expand" onclick="toggleExpand(\''+q(n)+'\')" title="Show its containers">'+(expanded[n] ? '&#9662;' : '&#9656;')+'<\/span>' : '')+'<\/td>';
		s += '<td><b>'+escapeHTML(n)+'<\/b>'+(stacks[i].desc ? '<br><span class="dk-muted">'+escapeHTML(stacks[i].desc)+'<\/span>' : '')+'<\/td>';
		s += '<td><span class="dk-badge">'+modeName(stacks[i].mode)+'<\/span><\/td>';
		s += '<td>'+stackSummary(n)+'<\/td>';
		s += '<td>'+(ports.length ? ports.join(' · ') : '<span class="dk-muted">-<\/span>')+'<\/td>';
		s += '<td class="r">'+stackButtons(n)+'<span class="dk-gap"><\/span>';
		s += button('Edit', "openStack('"+q(n)+"','compose')");
		s += button('Log', "openStack('"+q(n)+"','log')");
		if (dps && containersOf(n).length == 0 && !stackBusy(n))
			s += button('Delete', "deleteStack('"+q(n)+"')", 'danger');
		s += '<\/td><\/tr>';

		if (expanded[n] && c.length)
			s += '<tr class="sub"><td colspan="6">'+ctrTable(c, 1)+'<\/td><\/tr>';
	}
	s += '<\/table>';
	s += '<div class="dk-muted">'+dot('ok')+'running &nbsp; '+dot('warn')+'starting or unhealthy &nbsp; '+dot('off')+'stopped &nbsp; '+dot('err')+'exited with an error &nbsp; &middot; &nbsp; TCP port numbers open the port in a new tab.<\/div>';
	setHTML('dk-stacks', s);
}

/* tick boxes for what a container can connect to (outgoing) */
function reachTicks(key, host) {
	var r = accessRule(key), a = r || defAccess(), s = '', i;
	if (host) return '<span class="dk-muted">host network: not limited<\/span>';
	s += '<label><input type="checkbox"'+(a.inet ? ' checked' : '')+' onclick="setReach(\''+q(key)+'\',\'inet\',this.checked)"> Internet<\/label>';
	s += '<label title="The router itself: its web interface and other services, host-network containers, and other stacks\' published ports"><input type="checkbox"'+(inList(a.lans.join(','), 'router') ? ' checked' : '')+' onclick="setReach(\''+q(key)+'\',\'router\',this.checked)"> Router<\/label>';
	for (i = 0; i < lans.length; ++i)
		s += '<label><input type="checkbox"'+(inList(a.lans.join(','), lans[i]) ? ' checked' : '')+' onclick="setReach(\''+q(key)+'\',\''+lans[i]+'\',this.checked)"> '+lans[i]+'<\/label>';
	return s+ruleBadge(r);
}

/* tick boxes for who can connect to one published port (incoming) */
function fromTicks(key, proto, port) {
	var r = portRule(key, proto, port), from = r ? r.from : defFrom(), s = '', i, all = fromAll();
	for (i = 0; i < all.length; ++i)
		s += '<label><input type="checkbox"'+(inList(from.join(','), all[i]) ? ' checked' : '')+' onclick="setFrom(\''+q(key)+'\',\''+proto+'\','+port+',\''+all[i]+'\',this.checked)"> '+fromLabel(all[i])+'<\/label>';
	return s+ruleBadge(r);
}

function ruleBadge(r) {
	return r ? ' <span class="dk-badge custom">custom<\/span>' : ' <span class="dk-badge dk-muted">default<\/span>';
}

/*
 * The containers of a stack (inStack), or the ones outside stacks. Two lines
 * each, to stay narrow: name/image, state, CPU and RAM, buttons; then under
 * it, across the whole width, what it can connect to and who can connect to
 * its ports. LIST may hold planned entries (plannedOf) for a stack that is down.
 */
function ctrTable(list, inStack) {
	var s, i, j, c, st, key, n, p, img;

	s = '<table class="dk-t dk-ctr"><tr><th>Container<\/th><th>State<\/th><th>CPU · RAM<\/th><th><\/th><\/tr>';
	for (i = 0; i < list.length; ++i) {
		c = list[i];
		st = ctrState(c);
		key = ctrKey(c);
		n = ctrName(c);
		img = c.Image || '';

		s += '<tr><td><b title="'+escapeHTML(key)+'">'+escapeHTML(inStack ? ((c.Labels || {})['com.docker.compose.service'] || n) : n)+'<\/b>';
		s += '<br><span class="dk-mono dk-muted dk-img" title="'+escapeHTML(img)+'">'+escapeHTML(img)+'<\/span><\/td>';
		s += '<td class="dk-nowrap">'+dot(st[0])+st[1]+'<\/td>';
		s += '<td class="dk-nowrap">'+(c.State == 'running' ? usage(c) : '')+'<\/td>';
		s += '<td class="r">';
		if (c.planned)
			s += '<span class="dk-muted">starts with Up<\/span>';
		else if (c.State == 'running') {
			if (!inStack) s += button('Stop', "ctrAction('stop','"+q(c.Id)+"','"+q(n)+"')");
			s += button('Restart', "ctrAction('restart','"+q(c.Id)+"','"+q(n)+"')");
		}
		else
			s += button('Start', "ctrAction('start','"+q(c.Id)+"','"+q(n)+"')", 'go');
		if (!c.planned)
			s += button('Logs', "openCtrLog('"+q(c.Id)+"','"+q(n)+"','"+q(inStack ? ctrStack(c) : '')+"')");
		if (!inStack && !c.planned) s += button('Remove', "ctrAction('remove','"+q(c.Id)+"','"+q(n)+"')", 'danger');
		s += '<\/td><\/tr>';

		/* second line: firewall. Labels on the left, one port per line */
		p = ctrPorts(c);
		s += '<tr class="dk-net"><td colspan="4"><div class="dk-fw dk-ticks">';
		s += '<span class="dk-lbl" title="What this container can connect to">Outgoing<\/span><div>'+reachTicks(key, isHostNet(c))+'<\/div>';
		s += '<span class="dk-lbl" title="Who can connect to each port this container publishes">Incoming<\/span><div>';
		if (isHostNet(c))
			s += '<span class="dk-muted">host network: its ports are the router\'s; open one to the WAN on the Access tab<\/span>';
		else if (p.length == 0)
			s += '<span class="dk-muted">no published ports<\/span>';
		for (j = 0; j < p.length; ++j)
			s += '<div class="dk-port"><span class="dk-pnum">'+portLink(p[j])+'<span class="dk-mono dk-muted">&rarr;'+p[j].priv+'/'+p[j].proto+'<\/span><\/span>'+fromTicks(key, p[j].proto, p[j].pub)+'<\/div>';
		s += '<\/div><\/div><\/td><\/tr>';
	}
	return s+'<\/table>';
}

function renderContainers() {
	var out = [], i;

	if (!dps) {
		setHTML('dk-containers', '<p><i>'+(running() ? 'Loading...' : 'Docker is not running.')+'<\/i><\/p>');
		return;
	}
	for (i = 0; i < dps.length; ++i)
		if (!findStack(ctrStack(dps[i]))) out.push(dps[i]);
	if (out.length == 0)
		setHTML('dk-containers', '<p><i>None.<\/i> Containers of a stack are on the Stacks tab; this tab lists containers made some other way, such as <span class="dk-mono">docker run<\/span> from a shell.<\/p>');
	else
		setHTML('dk-containers', ctrTable(out, 0));
}

/*
 * A rule whose container is not found: '' if that cannot be told (Docker not
 * running, or the stack's compose file not read), else a short warning
 */
function orphanText(key, what) {
	var st = key.indexOf('/') != -1 ? key.split('/')[0] : '';
	if (!running() || (st && findStack(st) && !(dplans && dplans[st])))
		return '<span class="dk-muted">unknown<\/span>';
	return '<span title="No container and no saved stack\'s compose file has '+what+'. The rule does nothing until one does.">&#9888; not found<\/span>';
}

/* every container key and rule, running, down or gone: the Access tab */
function renderAccess() {
	var seen = {}, rows = [], prows = [], pseen = {}, i, j, c, key, p, r, s, all, st, list = allRows();

	/* keep a half-typed Only from */
	if (document.activeElement && document.activeElement.className == 'dk-src') return;

	for (i = 0; i < list.length; ++i) {
		c = list[i];
		key = ctrKey(c);
		if (!seen[key]) {
			seen[key] = 1;
			rows.push({ key: key, c: c });
		}
		p = ctrPorts(c);
		for (j = 0; j < p.length; ++j) {
			if (pseen[key+'|'+p[j].proto+'|'+p[j].pub]) continue;
			pseen[key+'|'+p[j].proto+'|'+p[j].pub] = 1;
			prows.push({ key: key, proto: p[j].proto, port: p[j].pub, priv: p[j].priv, c: c });
		}
	}
	for (i = 0; i < access.length; ++i)
		if (!seen[access[i].key]) {
			seen[access[i].key] = 1;
			rows.push({ key: access[i].key, c: null });
		}
	for (i = 0; i < expose.length; ++i) {
		r = expose[i];
		if (r.on != '1' || pseen[r.key+'|'+r.proto+'|'+r.port]) continue;
		pseen[r.key+'|'+r.proto+'|'+r.port] = 1;
		prows.push({ key: r.key, proto: r.proto, port: r.port, priv: '', c: null });
	}
	rows.sort(function(a, b) { return a.key < b.key ? -1 : (a.key > b.key ? 1 : 0); });
	prows.sort(function(a, b) { return a.key < b.key ? -1 : (a.key > b.key ? 1 : (a.port - b.port)); });

	all = ['wan'].concat(lans);

	/* one cell of ticks per line, wrapping, not one column per bridge: 8 LAN bridges stay narrow */
	s = '<table class="dk-t"><tr><th>Container<\/th><th>State<\/th><th>Can connect to<\/th><th><\/th><\/tr>';
	for (i = 0; i < rows.length; ++i) {
		key = rows[i].key;
		c = rows[i].c;
		r = accessRule(key);
		s += '<tr'+(c ? '' : ' class="orphan"')+'><td><b>'+escapeHTML(key)+'<\/b><\/td>';
		if (!c)
			s += '<td class="dk-nowrap">'+orphanText(key, 'this name')+'<\/td>';
		else {
			st = ctrState(c);
			s += '<td class="dk-nowrap">'+dot(st[0])+st[1]+'<\/td>';
		}
		s += '<td class="dk-ticks dk-wrap">'+reachTicks(key, c && isHostNet(c))+'<\/td><td class="r">';
		if (r) s += button(c ? 'Use default' : 'Remove rule', "dropReach('"+q(key)+"')", c ? '' : 'danger');
		s += '<\/td><\/tr>';
	}
	if (rows.length == 0)
		s += '<tr><td colspan="4"><i>No containers or rules yet.<\/i><\/td><\/tr>';
	s += '<\/table>';
	setHTML('dk-acc-reach', s);

	/* the "+ Rule" and "+ Port rule" forms are fixed markup between these parts: a refresh never clears them */
	s = '<table class="dk-t"><tr><th>Container<\/th><th>Port<\/th><th>Who can connect<\/th><th>Only from<\/th><th><\/th><\/tr>';
	var wanOpen = 0;
	for (i = 0; i < prows.length; ++i) {
		p = prows[i];
		r = portRule(p.key, p.proto, p.port);
		var from = r ? r.from : defFrom();
		if (p.c && inList(from.join(','), 'wan') && !(r && r.src)) ++wanOpen;
		s += '<tr'+(p.c ? '' : ' class="orphan"')+'><td><b>'+escapeHTML(p.key)+'<\/b>'+(p.c ? (p.c.planned ? '<br><span class="dk-muted">down<\/span>' : '') : '<br>'+orphanText(p.key, 'this port'))+'<\/td>';
		s += '<td>'+portLink({ pub: p.port, proto: p.proto })+'<span class="dk-mono dk-muted">'+(p.priv ? ' &rarr; '+p.priv : '')+'/'+p.proto+'<\/span><\/td>';
		s += '<td class="dk-ticks dk-wrap">'+fromTicks(p.key, p.proto, p.port)+'<\/td>';
		s += '<td><input type="text" class="dk-src" size="24" maxlength="320" placeholder="anyone" title="Addresses or networks (CIDR), separated by commas; empty for anyone" value="'+escapeHTML(r ? r.src.split(',').join(', ') : '')+'" onchange="setSrc(this,\''+q(p.key)+'\',\''+p.proto+'\','+p.port+')"><\/td>';
		s += '<td class="r">';
		if (r) s += button(p.c ? 'Use default' : 'Remove rule', "dropFrom('"+q(p.key)+"','"+p.proto+"',"+p.port+")", p.c ? '' : 'danger');
		s += '<\/td><\/tr>';
	}
	if (prows.length == 0)
		s += '<tr><td colspan="5"><i>No published ports.<\/i><\/td><\/tr>';
	s += '<\/table>';
	setHTML('dk-acc-ports', s);

	s = '';
	if (wanOpen)
		s += '<div class="dk-status warn">&#9888; '+wanOpen+' port'+(wanOpen > 1 ? 's are' : ' is')+' open to the WAN: anyone on the internet can reach '+(wanOpen > 1 ? 'them' : 'it')+' unless <b>Only from<\/b> is set.<\/div>';
	s += '<p class="dk-muted"><b>Outgoing<\/b> is what a container can start a connection to; <b>incoming<\/b> is who can start one to a port it publishes (the router itself always can). The same ticks are on each container\'s row on the Stacks tab. <b>Default<\/b> follows the Settings tab; changing a tick makes it <b>custom<\/b>. Containers in the same stack can always reach each other, also through their published ports; containers in different stacks cannot, except through published ports with <b>Router<\/b> ticked. DNS and NTP on the router are always allowed. <b>Only from<\/b> narrows a port to the addresses or networks listed, separated by commas (e.g. <code>203.0.113.5, 198.51.100.0/24<\/code>), whichever ticked interface they come in on. <b>VPN<\/b> is the clients of this router\'s WireGuard and OpenVPN servers; it shows once one of them is on.<\/p>';

	setHTML('dk-acc-foot', s);
}

function renderImages() {
	var used = {}, planned = planImages(), s, i, m, tag, u;

	if (!dimages) {
		setHTML('dk-images', '<p><i>'+(running() ? 'Loading...' : 'Docker is not running.')+'<\/i><\/p>');
		return;
	}
	for (i = 0; dps && i < dps.length; ++i) used[dps[i].ImageID] = 1;
	if (dimages.length == 0)
		s = '<p><i>No images.<\/i><\/p>';
	else {
		var total = 0;
		s = '<table class="dk-t"><tr><th>Image<\/th><th>ID<\/th><th>Size<\/th><th>Created<\/th><th>In use<\/th><\/tr>';
		for (i = 0; i < dimages.length; ++i) {
			m = dimages[i];
			total += m.Size || 0;
			tag = imgTag(m);
			u = imgUse(m, used, planned);
			s += '<tr><td class="dk-mono">'+escapeHTML(tag)+'<\/td><td class="dk-mono dk-muted">'+escapeHTML((m.Id || '').replace(/^sha256:/, '').substr(0, 12))+'<\/td>';
			s += '<td>'+size(m.Size || 0)+'<\/td><td>'+(m.Created ? new Date(m.Created * 1000).toLocaleDateString() : '')+'<\/td>';
			s += '<td>'+(u == 'ctr' ? dot('ok')+'yes' : (u ? dot('off')+'<span title="Not by a container now; '+(u.length > 1 ? 'these stacks\' compose files name' : 'this stack\'s compose file names')+' it">stack '+escapeHTML(u.join(', '))+'<\/span>' : '<span class="dk-muted">no<\/span>'))+'<\/td><\/tr>';
		}
		s += '<\/table><p class="dk-muted">'+dimages.length+' images, '+size(total)+'.<\/p>';
	}
	setHTML('dk-images', s);
}

/* ---------------------------------------------------------------- apps */

/*
 * One-click stacks. ports: the router ports the user may change, each
 * { id, label, def, protos }; compose(p) gets them as { id: port }.
 */
var APPS = [
	{ id: 'adguard', title: 'AdGuard Home', mode: 1, desc: 'DNS filter',
	  about: 'Blocks ads and trackers for every device, by filtering DNS.',
	  ports: [ { id: 'web', label: 'Web interface', def: 3003, protos: ['tcp'] },
	           { id: 'dns', label: 'DNS', def: 5300, protos: ['tcp', 'udp'] } ],
	  compose: function(p) {
		return 'services:\n'+
		       '  adguard:\n'+
		       '    image: adguard/adguardhome:latest\n'+
		       '    restart: unless-stopped\n'+
		       '    # the image\'s own arguments, plus --web-addr: the setup wizard is on port 80\n'+
		       '    # too (not 3000), and the web interface stays on 80 whatever the config says\n'+
		       '    command: ["--no-check-update", "-c", "/opt/adguardhome/conf/AdGuardHome.yaml",\n'+
		       '              "-w", "/opt/adguardhome/work", "--web-addr", "0.0.0.0:80"]\n'+
		       '    volumes:\n'+
		       '      - ./work:/opt/adguardhome/work\n'+
		       '      - ./conf:/opt/adguardhome/conf\n'+
		       '    ports:\n'+
		       '      - "'+p.web+':80/tcp"     # web interface: setup wizard, then admin\n'+
		       '      - "'+p.dns+':53/udp"     # DNS, for the router\'s dnsmasq\n'+
		       '      - "'+p.dns+':53/tcp"\n';
	  },
	  notes: function(p) {
		return '<li>Open <a href="http://'+escapeHTML(location.hostname)+':'+p.web+'/" target="_blank">port '+p.web+'<\/a> for the setup wizard. Leave the <b>admin web interface<\/b> on port <b>80<\/b> and <b>DNS<\/b> on port <b>53<\/b>, its defaults (they are inside the container).<\/li>'+
		       '<li>When the wizard finishes it may send the browser to port 80, which is the router\'s own page. AdGuard stays on <a href="http://'+escapeHTML(location.hostname)+':'+p.web+'/" target="_blank">port '+p.web+'<\/a>.<\/li>'+
		       '<li>To filter the whole LAN, add to Advanced &rarr; DHCP/DNS &rarr; <i>Dnsmasq custom configuration<\/i>:<br><span class="dk-mono">no-resolv<br>server=127.0.0.1#'+p.dns+'<br>server=/pool.ntp.org/1.1.1.1<\/span><br>The last line keeps the time server lookup off AdGuard: the router has no clock at boot, and AdGuard\'s encrypted upstreams fail until the time is set, so without it nothing resolves and the time never gets set.<\/li>'+
		       '<li>While AdGuard is down, the LAN has no DNS. It starts Early for that reason.<\/li>';
	  } },
	{ id: 'openspeedtest', title: 'OpenSpeedTest', mode: 2, desc: 'Speed Test',
	  about: 'Measures the speed between a device and the router, in a browser.',
	  ports: [ { id: 'http', label: 'HTTP', def: 3000, protos: ['tcp'] },
	           { id: 'https', label: 'HTTPS', def: 3001, protos: ['tcp'] } ],
	  compose: function(p) {
		return 'services:\n'+
		       '  speedtest:\n'+
		       '    image: openspeedtest/latest\n'+
		       '    restart: unless-stopped\n'+
		       '    ports:\n'+
		       '      - "'+p.http+':3000/tcp"\n'+
		       '      - "'+p.https+':3001/tcp"\n';
	  },
	  notes: function(p) {
		return '<li>Open <a href="http://'+escapeHTML(location.hostname)+':'+p.http+'/" target="_blank">port '+p.http+'<\/a> on a LAN device and press Start. Use a wired device to measure the router, not the Wi-Fi.<\/li>';
	  } }
];

/* router ports that cannot be published: Tomato's own services */
var ROUTER_PORTS = { 22: 'SSH', 53: 'DNS', 67: 'DHCP', 80: 'the web interface', 443: 'the web interface' };

function findApp(id) {
	for (var i = 0; i < APPS.length; ++i) if (APPS[i].id == id) return APPS[i];
	return null;
}

/* the ports typed on an app's card: { id: number }, or null after an alert */
function appPorts(a) {
	var out = {}, used = {}, rows = allRows(), i, j, k, p, v, e;

	for (i = 0; i < rows.length; ++i)
		for (j = 0; rows[i].Ports && j < rows[i].Ports.length; ++j) {
			p = rows[i].Ports[j];
			if (p.PublicPort) used[p.PublicPort+'/'+p.Type] = ctrKey(rows[i]);
		}

	for (i = 0; i < a.ports.length; ++i) {
		e = E('dk-app-'+a.id+'-'+a.ports[i].id);
		v = e.value.trim() * 1;
		if (!(v >= 1 && v <= 65535) || v != Math.floor(v)) {
			alert(a.title+': '+a.ports[i].label+' needs a port number, 1-65535.');
			e.focus();
			return null;
		}
		if (ROUTER_PORTS[v]) {
			alert(a.title+': port '+v+' is used by the router for '+ROUTER_PORTS[v]+'.');
			e.focus();
			return null;
		}
		for (k = 0; k < a.ports[i].protos.length; ++k)
			if (used[v+'/'+a.ports[i].protos[k]]) {
				alert(a.title+': port '+v+' is already used by '+used[v+'/'+a.ports[i].protos[k]]+'.');
				e.focus();
				return null;
			}
		for (k = 0; k < i; ++k)
			if (out[a.ports[k].id] == v) {
				alert(a.title+': '+a.ports[i].label+' and '+a.ports[k].label+' need different ports.');
				e.focus();
				return null;
			}
		out[a.ports[i].id] = v;
	}
	return out;
}

/* the cards are built once (their port fields keep what is typed); only the state line follows refreshes */
function renderApps() {
	var s, i, j, a, st, p, d;

	if (!E('dk-apps').firstChild) {
		s = '';
		for (i = 0; i < APPS.length; ++i) {
			a = APPS[i];
			d = {};
			for (j = 0; j < a.ports.length; ++j) d[a.ports[j].id] = a.ports[j].def;
			s += '<div class="dk-app"><div class="row"><span class="title">'+escapeHTML(a.title)+'<\/span><span class="dk-badge" title="Start">'+modeName(a.mode)+'<\/span><span id="dk-app-'+a.id+'-st"><\/span><\/div>';
			s += '<div>'+escapeHTML(a.about)+'<\/div>';
			s += '<div class="dk-muted dk-mono dk-img" style="max-width:100%">'+escapeHTML(a.compose(d).match(/image: (\S+)/)[1])+'<\/div>';
			s += '<div class="row">';
			for (j = 0; j < a.ports.length; ++j) {
				p = a.ports[j];
				s += '<label>'+escapeHTML(p.label)+' <input type="text" id="dk-app-'+a.id+'-'+p.id+'" size="5" maxlength="5" value="'+p.def+'" oninput="appNotes(\''+a.id+'\')"> <span class="dk-muted">'+p.protos.join('+')+'<\/span><\/label>';
			}
			s += '<\/div>';
			s += '<details><summary class="dk-muted">After deploying<\/summary><ul class="notes" id="dk-app-'+a.id+'-notes">'+a.notes(d)+'<\/ul><\/details>';
			s += '<div class="foot" id="dk-app-'+a.id+'-foot"><\/div><\/div>';
		}
		E('dk-apps').innerHTML = s;
	}

	for (i = 0; i < APPS.length; ++i) {
		a = APPS[i];
		st = findStack(a.id);
		if (st) {
			setHTML('dk-app-'+a.id+'-st', '<span class="dk-badge ok">&#10003; installed<\/span>');
			setHTML('dk-app-'+a.id+'-foot', button('Open', "openStack('"+a.id+"','compose')")+'<span class="dk-muted">It is the <b>'+escapeHTML(a.id)+'<\/b> stack on the Stacks tab.<\/span>');
		}
		else {
			setHTML('dk-app-'+a.id+'-st', '');
			setHTML('dk-app-'+a.id+'-foot', running() ? button('Deploy', "deployApp('"+a.id+"')", 'go') : '<span class="dk-muted">Docker is not running.<\/span>');
		}
	}
}

/* the notes follow the ports as they are typed */
function appNotes(id) {
	var a = findApp(id), p = {}, i, v;
	for (i = 0; i < a.ports.length; ++i) {
		v = E('dk-app-'+a.id+'-'+a.ports[i].id).value.trim() * 1;
		p[a.ports[i].id] = (v >= 1 && v <= 65535) ? v : a.ports[i].def;
	}
	E('dk-app-'+a.id+'-notes').innerHTML = a.notes(p);
}

/* write the compose file, add the stack, Up (its log opens) */
function deployApp(id) {
	var a = findApp(id), p, text, x;

	if (!a || findStack(a.id)) return;
	if (!running()) { alert('Docker is not running.'); return; }
	if ((p = appPorts(a)) == null) return;
	text = a.compose(p);

	/* a folder left from an earlier stack of the same name keeps its data, but its compose file is replaced */
	if (!(x = new XmlHttp())) return;
	x.onCompleted = function(old) {
		if (old.trim() && old.trim() != text.trim() &&
		    !confirm('A folder for "'+a.id+'" is already there, with a different compose file. Replace that file?\n\nData beside it, such as its settings, is kept.'))
			return;
		post('docker/compose', 'name='+escapeCGI(a.id)+'&content='+escapeCGI(text)+'&check=0', 'Deploy '+a.title, function(ok) {
			if (!ok) return;
			putStacks(stacks.concat([{ name: a.id, mode: a.mode, desc: a.desc }]), function(ok) {
				if (ok) stackAction('up', a.id);
			});
		});
	}
	x.onError = function(ex) { alert('Deploy '+a.title+': '+ex); }
	x.get('docker/compose', 'name='+escapeCGI(a.id));
}

/* ---------------------------------------------------------------- tabs */

/* The Docker menu links docker-<tab>.asp, all one page (www/Makefile). Keep
 * the address, the menu highlight and the menu's remembered entry on the tab
 * shown, without reloading the page. */
function tabFromName() {
	var m = myName().match(/^docker-(\w+)\.asp$/);
	return (m && TABS.indexOf(m[1]) != -1) ? m[1] : null;
}

function tabToMenu(t) {
	var page = 'docker-'+t+'.asp', a, i;

	if (myName() != page && window.history && history.replaceState)
		history.replaceState(null, '', page);
	cookie.set('menu_docker', t+'.asp');
	a = document.querySelectorAll('#navi a.indent2[href^="docker-"]');
	for (i = 0; i < a.length; ++i) {
		if (a[i].getAttribute('href') == page) a[i].classList.add('active');
		else a[i].classList.remove('active');
	}
	E('t_fom').elements['_nextpage'].value = page;
}

function showTab(t) {
	var i;
	if (TABS.indexOf(t) == -1) t = 'stacks';
	curTab = t;
	for (i = 0; i < TABS.length; ++i) {
		E('dk-tab-'+TABS[i]).className = 'dk-tab'+(TABS[i] == t ? ' on' : '');
		E('dk-pane-'+TABS[i]).className = 'dk-pane'+(TABS[i] == t ? ' on' : '');
	}
	cookie.set(cprefix+'_tab', t);
	tabToMenu(t);
	if (t == 'images' && running())
		fetchJSON('docker/images', function(m) { dimages = m; renderImages(); });
	render();
}

function toggleExpand(n) {
	expanded[n] = !expanded[n];
	renderStacks();
}

/* -------------------------------------------------------- access edits */

function setReach(key, what, on) {
	var r = accessRule(key), d, i;
	if (!r) {
		d = defAccess();
		r = { key: key, inet: d.inet, lans: d.lans.slice() };
		access.push(r);
	}
	if (what == 'inet')
		r.inet = on;
	else {
		i = r.lans.indexOf(what);
		if (on && i == -1) r.lans.push(what);
		if (!on && i != -1) r.lans.splice(i, 1);
	}
	changed();
}

function dropReach(key) {
	for (var i = 0; i < access.length; ++i)
		if (access[i].key == key) access.splice(i--, 1);
	changed();
}

function setFrom(key, proto, port, what, on) {
	var r = portRule(key, proto, port), i;
	if (!r) {
		r = { on: '1', key: key, proto: proto, port: port, from: defFrom(), src: '', desc: '' };
		expose.push(r);
	}
	i = r.from.indexOf(what);
	if (on && i == -1) r.from.push(what);
	if (!on && i != -1) r.from.splice(i, 1);
	/* keep "wan" first and "vpn" last, as the ticks are shown */
	r.from.sort(function(a, b) { var o = function(x) { return x == 'wan' ? 0 : (x == 'vpn' ? 2 : 1); }; return (o(a) - o(b)) || (a < b ? -1 : (a > b ? 1 : 0)); });
	changed();
}

function setSrc(e, key, proto, port) {
	var l = parseSrc(e.value), v, r;
	ferror.clear(e);
	if (l == null) {
		ferror.set(e, 'Addresses or networks (CIDR), at most '+SRC_MAX+', separated by commas; or empty for anyone', 0);
		return;
	}
	v = l.join(',');
	if (!(r = portRule(key, proto, port))) {
		if (v == '') return;
		r = { on: '1', key: key, proto: proto, port: port, from: defFrom(), src: '', desc: '' };
		expose.push(r);
	}
	r.src = v;
	e.blur();
	changed();
}

function dropFrom(key, proto, port) {
	for (var i = 0; i < expose.length; ++i)
		if (expose[i].key == key && expose[i].proto == proto && expose[i].port == port) expose.splice(i--, 1);
	changed();
}

function validKey(v) {
	return v.match(/^[A-Za-z0-9][A-Za-z0-9_.\/-]{0,70}$/);
}

function addReach() {
	var e = E('dk-new-key'), v = e.value.trim();
	if (!validKey(v)) { alert('Give stack/service (e.g. gitea/server), or a container name.'); return; }
	if (!accessRule(v)) {
		var d = defAccess();
		access.push({ key: v, inet: d.inet, lans: d.lans.slice(), explicit: 1 });
	}
	e.value = '';
	changed();
}

function addFrom() {
	var k = E('dk-new-pkey').value.trim(), proto = E('dk-new-proto').value, port = E('dk-new-port').value.trim() * 1;
	if (!validKey(k)) { alert('Give stack/service (e.g. gitea/server), or a container name.'); return; }
	if (!(port >= 1 && port <= 65535)) { alert('Give a port number, 1-65535.'); return; }
	if (!portRule(k, proto, port))
		expose.push({ on: '1', key: k, proto: proto, port: port, from: defFrom(), src: '', desc: '', explicit: 1 });
	E('dk-new-pkey').value = '';
	E('dk-new-port').value = '';
	changed();
}

/* ----------------------------------------------------- unsaved changes */

/* what the bar's Save would store */
function collect() {
	var v = {}, part = E('_f_docker_part').value;

	v.docker_enable = E('_f_docker_enable').checked ? '1' : '0';
	v.docker_storage = E('_f_docker_storage').value;
	v.docker_uuid = (part == '*') ? E('_f_docker_uuid').value.trim() : ((v.docker_storage == '1' && partsIn) ? part : nvram.docker_uuid);
	v.docker_pool = E('_f_docker_pool').value.trim();
	v.docker_bip = E('_f_docker_bip').value.trim();
	v.docker_up_timeout = E('_f_docker_up_timeout').value.trim();
	v.docker_late_delay = E('_f_docker_late_delay').value.trim();
	v.docker_access = accessString();
	v.docker_expose = exposeString();
	var d = defAccess();
	v.docker_access_def = (d.inet ? 1 : 0)+'<'+d.lans.join(',');
	v.docker_expose_def = defFrom().join(',');
	return v;
}

function pending() {
	var v = collect(), out = [], i;
	for (i = 0; i < SAVE_KEYS.length; ++i)
		if (v[SAVE_KEYS[i]] != nvram[SAVE_KEYS[i]]) out.push(SAVE_KEYS[i]);
	return out;
}

function needsRestart(keys) {
	for (var i = 0; i < keys.length; ++i)
		if (DAEMON_KEYS.indexOf(keys[i]) != -1) return 1;
	return 0;
}

function updateBar() {
	var p = pending(), names = [], i, restart, bar = E('dk-bar');

	if (form.xhttp) return;	/* saving: leave the bar as it is until the reply */
	if (p.length == 0) {
		bar.style.display = 'none';
		E('dk-spacer').style.height = '0';
		return;
	}
	restart = needsRestart(p);
	for (i = 0; i < p.length; ++i) names.push(KEY_NAMES[p[i]]);
	elem.setInnerHTML('dk-bar-count', p.length+' unsaved change'+(p.length > 1 ? 's' : ''));
	elem.setInnerHTML('dk-bar-text', restart ?
		'Saving restarts Docker: every container stops until it starts again.' :
		'Changed: '+escapeHTML(names.join(', '))+'. Saving restarts the firewall only; containers keep running.');
	E('save-button').value = restart ? 'Save and restart Docker' : 'Save';
	bar.className = restart ? 'restart' : '';
	bar.style.display = 'flex';
	E('dk-spacer').style.height = (bar.offsetHeight + 10)+'px';
}

/* an access tick, a rule, or a setting changed */
function changed() {
	pruneUnsaved();
	updateBar();
	render();
}

/* same members, any order */
function sameSet(a, b) {
	if (a.length != b.length) return 0;
	for (var i = 0; i < a.length; ++i)
		if (b.indexOf(a[i]) == -1) return 0;
	return 1;
}

/*
 * Ticking a box on a "default" line makes a rule for it. Ticked back, that
 * rule equals the defaults again: if it is new since the last save (and not
 * one added on purpose with "+ Rule"), drop it, so the line is "default" again
 * and nothing is left to save. Saved rules stay, even if equal to the defaults.
 */
function pruneUnsaved() {
	var savedA = {}, savedE = {}, nv, r, i, d = defAccess(), f = defFrom();

	nv = nvram.docker_access.split('>');
	for (i = 0; i < nv.length; ++i) savedA[nv[i].split('<')[0]] = 1;
	nv = nvram.docker_expose.split('>');
	for (i = 0; i < nv.length; ++i) {
		r = nv[i].split('<');
		if (r.length >= 4) savedE[r[1]+'|'+r[2]+'|'+r[3]] = 1;
	}

	for (i = 0; i < access.length; ++i) {
		r = access[i];
		if (!r.explicit && !savedA[r.key] && r.inet == d.inet && sameSet(r.lans, d.lans))
			access.splice(i--, 1);
	}
	for (i = 0; i < expose.length; ++i) {
		r = expose[i];
		if (!r.explicit && !savedE[r.key+'|'+r.proto+'|'+r.port] && r.src == '' && sameSet(r.from, f))
			expose.splice(i--, 1);
	}
}

/* ---------------------------------------------------------- stack list */

/* store the stack list now (no Save needed); the worker reads it as it goes */
function putStacks(list, done) {
	var s = stacksString(list), x = new XmlHttp();
	if (!x) return;
	x.onCompleted = function(text) {
		if (!text.match(/Settings saved/)) {
			alert('Could not store the stack list: '+(text.match(/@msg:(.+)/) ? RegExp.$1 : 'no answer'));
			if (done) done(0);
			return;
		}
		nvram.docker_stacks = s;
		parseStacks();
		render();
		if (done) done(1);
	}
	x.onError = function(ex) {
		alert('Could not store the stack list: '+ex);
		if (done) done(0);
	}
	x.post('tomato.cgi', '_ajax=1&_service=&_nextwait=0&docker_stacks='+escapeCGI(s));
}

/* Delete: asks first, with the choice of deleting the stack's data too */
var askName = '';

function deleteStack(n) {
	var root = (dstate && dstate.root) ? dstate.root : '/opt/docker';
	askName = n;
	E('dk-ask-head').innerHTML = '<span class="title">Delete stack '+escapeHTML(n)+'<\/span>';
	E('dk-ask-folder').innerHTML = escapeHTML(root+'/stacks/'+n);
	E('dk-ask-purge').checked = false;
	askPurge();
	E('dk-ask').querySelector('.dk-dlg').style.background = pageBg();
	E('dk-ask').style.display = 'block';
	E('dk-ask-no').focus();
}

function askPurge() {
	var p = E('dk-ask-purge').checked;
	E('dk-ask-yes').value = p ? 'Delete stack and data' : 'Delete stack';
	E('dk-ask-keep').style.display = p ? 'none' : '';
}

function askClose() {
	E('dk-ask').style.display = 'none';
	askName = '';
}

function askDelete() {
	var n = askName, list = [], i;
	if (!n) return;
	askClose();
	for (i = 0; i < stacks.length; ++i) if (stacks[i].name != n) list.push(stacks[i]);
	if (!E('dk-ask-purge').checked) {
		putStacks(list);
		return;
	}
	/* the data first: the stack must still be listed while it goes */
	post('docker/stack', 'action=purge&name='+escapeCGI(n), 'Delete the data of '+n, function(ok) {
		if (ok) putStacks(list);
	});
}

function stackAction(action, name) {
	post('docker/stack', 'action='+action+'&name='+escapeCGI(name), 'Stack '+name+': '+action, function(ok) {
		if (ok) openStack(name, 'log');
	});
}

function ctrAction(action, id, name) {
	if (action == 'remove' && !confirm('Remove container '+name+'? Its named volumes are kept.'))
		return;
	post('docker/ctl', 'action='+action+'&id='+id, 'Container '+name+': '+action);
}

/* one at a time, each image no container and no saved stack uses */
function pruneImages() {
	var used = {}, planned = planImages(), ids = [], names = [], unread = [], errs = [], i, m, next;

	if (!dimages || !dps) return;
	for (i = 0; i < dps.length; ++i) used[dps[i].ImageID] = 1;
	for (i = 0; i < dimages.length; ++i) {
		m = dimages[i];
		if (imgUse(m, used, planned)) continue;
		ids.push((m.Id || '').replace(/^sha256:/, ''));
		names.push(imgTag(m));
	}
	for (i = 0; i < stacks.length; ++i)
		if (!dplans || !dplans[stacks[i].name]) unread.push(stacks[i].name);
	if (ids.length == 0) {
		alert('Every image is used by a container or a saved stack.');
		return;
	}
	if (!confirm('Remove '+ids.length+' image'+(ids.length > 1 ? 's' : '')+' that no container and no saved stack uses?\n\n'+
	    names.slice(0, 12).join('\n')+(names.length > 12 ? '\n...' : '')+
	    (unread.length ? '\n\nThe compose file of '+unread.join(', ')+' could not be read: an image it needs may be in the list.' : '')+
	    '\n\nThey are downloaded again when needed.'))
		return;

	next = function() {
		var x, id;
		if (ids.length == 0) {
			if (errs.length) alert('Some images were not removed:\n\n'+errs.join('\n'));
			fetchJSON('docker/images', function(j) { dimages = j; renderImages(); });
			return;
		}
		id = ids.shift();
		if (!(x = new XmlHttp())) return;
		x.onCompleted = function(text) {
			var j = null;
			try { j = JSON.parse(text); } catch (ex) { }
			if (!j || !j.ok) errs.push(id.substr(0, 12)+': '+(j && j.error ? j.error : 'failed'));
			next();
		}
		x.onError = function(ex) { errs.push(id.substr(0, 12)+': '+ex); next(); }
		x.post('docker/prune', 'id='+id);
	}
	next();
}

/* --------------------------------------------------------------- window */

/* mode: 'new', 'stack' (compose + log) or 'ctr' (a container outside stacks: log only) */
var win = { mode: '', name: '', tab: '', src: '', orig: '', label: '' };
var logTimer = null;

function pageBg() {
	var e = E('content'), c;
	while (e) {
		c = getComputedStyle(e).backgroundColor;
		if (c && c != 'transparent' && !c.match(/rgba\(.*,\s*0\)$/)) return c;
		e = e.parentElement;
	}
	return '#fff';
}

function winOpen() {
	E('dk-dlg').style.background = pageBg();
	E('dk-win').style.display = 'block';
	if (!logTimer) logTimer = setInterval(winTimer, 1000);
}

/*
 * The window's own refresh, every second while it is open: the log, when it
 * is the tab shown (only what is new: see loadLog), and docker/state while an
 * action (Up, Pull...) runs, so the header shows the moment it ends.
 */
function winTimer() {
	if (!win.mode || win.mode == 'new') return;
	if ((win.mode == 'stack') && stackBusy(win.name))
		fetchJSON('docker/state', function(j) { if (j) { dstate = j; render(); } });
	if (win.tab == 'log') loadLog();
}

function openNew() {
	win = { mode: 'new', name: '', tab: 'compose', src: 'stack', orig: NEW_COMPOSE, label: '' };
	E('dk-name').value = '';
	E('dk-name').readOnly = false;
	E('dk-mode').value = 2;
	E('dk-desc').value = '';
	E('dk-editor').value = NEW_COMPOSE;
	elem.setInnerHTML('dk-msg', '');
	logReset();
	winOpen();
	renderWin();
	E('dk-name').focus();
}

function openStack(name, tab) {
	var st = findStack(name);
	if (!st) return;
	if (win.mode == 'stack' && win.name == name && E('dk-win').style.display == 'block') {
		winTab(tab);
		return;
	}
	if (!winCanLeave()) return;
	win = { mode: 'stack', name: name, tab: tab, src: 'stack', orig: null, label: name };
	E('dk-name').value = name;
	E('dk-name').readOnly = true;
	E('dk-mode').value = st.mode;
	E('dk-desc').value = st.desc;
	E('dk-editor').value = '';
	elem.setInnerHTML('dk-msg', '<i>Loading...<\/i>');
	logReset();
	winOpen();
	renderWin();
	loadCompose();
	if (tab == 'log') loadLog();
}

function openCtrLog(id, label, stack) {
	if (stack && findStack(stack)) {
		openStack(stack, 'log');
		win.src = id;
		logReset();
		renderWin();
		loadLog();
		return;
	}
	if (!winCanLeave()) return;
	win = { mode: 'ctr', name: '', tab: 'log', src: id, orig: null, label: label };
	logReset();
	winOpen();
	renderWin();
	loadLog();
}

function loadCompose() {
	var x = new XmlHttp(), name = win.name;
	if (!x) return;
	x.onCompleted = function(text) {
		if (win.name != name) return;
		win.orig = text || '';
		E('dk-editor').value = text || NEW_COMPOSE;
		elem.setInnerHTML('dk-msg', text ? '' : '<i>No compose file yet.<\/i>');
	}
	x.onError = function(ex) { elem.setInnerHTML('dk-msg', 'Cannot read the compose file: '+escapeHTML(''+ex)); }
	x.get('docker/compose', 'name='+escapeCGI(name));
}

function winDirty() {
	if (win.mode == 'new') return E('dk-editor').value != NEW_COMPOSE || E('dk-name').value != '';
	if (win.mode != 'stack') return 0;
	var st = findStack(win.name);
	return (win.orig !== null && E('dk-editor').value != (win.orig || NEW_COMPOSE)) ||
		(st && (E('dk-mode').value != st.mode || E('dk-desc').value != st.desc));
}

function winCanLeave() {
	if (E('dk-win').style.display != 'block' || !winDirty()) return 1;
	return confirm('Discard the changes in this window?');
}

function closeWin() {
	if (!winCanLeave()) return;
	E('dk-win').style.display = 'none';
	win.mode = '';
	if (logTimer) {
		clearInterval(logTimer);
		logTimer = null;
	}
}

function winTab(t) {
	if (win.mode == 'new' && t == 'log') return;
	win.tab = t;
	renderWin();
	if (t == 'log') loadLog();
}

function renderWin() {
	var s, b, i, c, st, opts, t;

	if (!win.mode || E('dk-win').style.display != 'block') return;

	/* head */
	if (win.mode == 'new')
		s = '<span class="title">New stack<\/span>';
	else if (win.mode == 'ctr')
		s = '<span class="title">'+escapeHTML(win.label)+'<\/span><span class="dk-muted">container log<\/span>';
	else {
		st = findStack(win.name);
		s = '<span class="title">'+escapeHTML(win.name)+'<\/span>';
		if (st) s += '<span class="dk-badge">'+modeName(st.mode)+'<\/span>';
		b = stackBusy(win.name);
		s += '<span>'+(b ? dot('warn')+busyText(b) : stackSummary(win.name))+'<\/span>';
		s += '<span class="right">'+stackButtons(win.name)+'<\/span>';
	}
	s += (win.mode == 'stack' ? '' : '<span class="right"><\/span>')+button('&#x2715;', 'closeWin()');
	setHTML('dk-head', s);

	elem.display('dk-fields', win.mode != 'ctr');
	elem.display('dk-wtabs', win.mode != 'ctr');
	E('dk-wtab-compose').className = 'dk-tab'+(win.tab == 'compose' ? ' on' : '');
	E('dk-wtab-log').className = 'dk-tab'+(win.tab == 'log' ? ' on' : '')+(win.mode == 'new' ? ' dk-muted' : '');
	E('dk-wtab-log').title = (win.mode == 'new') ? 'The log is there once the stack is created' : '';
	elem.display('dk-pane-compose', win.tab == 'compose');
	elem.display('dk-pane-log', win.tab == 'log');

	/* log source: the stack's compose actions, or one of its containers */
	if (win.tab == 'log') {
		opts = '';
		if (win.mode == 'stack') {
			opts += '<option value="stack"'+(win.src == 'stack' ? ' selected' : '')+'>Stack actions (Up, Update, Pull, Down)<\/option>';
			c = containersOf(win.name);
			for (i = 0; i < c.length; ++i)
				opts += '<option value="'+escapeHTML(c[i].Id)+'"'+(win.src == c[i].Id ? ' selected' : '')+'>Container: '+escapeHTML(ctrKey(c[i]))+'<\/option>';
		}
		else
			opts = '<option value="'+escapeHTML(win.src)+'">Container: '+escapeHTML(win.label)+'<\/option>';
		t = E('dk-src');
		if (t.getAttribute('data-opts') != opts) {
			t.innerHTML = opts;
			t.setAttribute('data-opts', opts);
		}
	}

	/* foot */
	if (win.tab == 'log')
		s = '<span class="dk-muted">Opens here after Up, Update, Pull, Restart or Down. Follows new lines while you are at the bottom; scroll up to read and it stays put. Closing the window does not stop the action.<\/span><span class="right">'+button('Close', 'closeWin()')+'<\/span>';
	else if (win.mode == 'new')
		s = button('Check', "saveWin('check')")+'<span class="dk-muted">Nothing is stored until you press Create.<\/span><span class="right">'+
			button('Cancel', 'closeWin()')+button('Create', "saveWin('save')", 'pri')+(running() ? button('Create &amp; Up', "saveWin('up')", 'go') : '')+'<\/span>';
	else
		s = button('Check', "saveWin('check')")+'<span class="dk-muted">Kept in <span class="dk-mono">'+escapeHTML((dstate && dstate.root ? dstate.root : '/opt/docker')+'/stacks/'+win.name)+'/compose.yaml<\/span><\/span><span class="right">'+
			button('Close', 'closeWin()')+button('Save', "saveWin('save')", 'pri')+(running() ? button('Save &amp; Up', "saveWin('up')", 'go') : '')+'<\/span>';
	setHTML('dk-foot', s);
}

function pickSrc() {
	win.src = E('dk-src').value;
	logReset();
	renderWin();
	loadLog();
}

/*
 * The log shown starts over (another source, another window): the next
 * loadLog() reads all of it, and after that only what is new.
 */
var logGenSeq = 0;	/* page-wide: a reply meant for an earlier window never matches */

function logReset() {
	E('dk-log').value = '';
	win.logGen = ++logGenSeq;
	win.logPending = 0;
	win.logOff = -1;	/* stack log: bytes we have */
	win.logKey = '';	/* container log: newest line we have, as a comparable timestamp */
}

/* "2026-11-21T05:00:00.12Z" -> "2026-11-21T05:00:00.120000000", which sorts as text */
function tsKey(line) {
	var m = line.match(/^(\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d)(?:\.(\d+))?Z /);
	return m ? m[1]+'.'+((m[2] || '')+'000000000').substr(0, 9) : null;
}

function loadLog() {
	var x, src = win.src, name = win.name, gen = win.logGen;

	if (!win.mode || win.mode == 'new' || win.logPending) return;
	if (!(x = new XmlHttp())) return;
	win.logPending = 1;

	x.onCompleted = function(text) {
		var t = E('dk-log'), nl, hdr, data, lines, i, k, add;
		if (gen != win.logGen) return;	/* started over meanwhile */
		win.logPending = 0;

		if (src == 'stack') {
			/* "SIZE RESET" then the bytes after what we have (all of it on RESET 1) */
			nl = text.indexOf('\n');
			if (nl < 0) return;
			hdr = text.substr(0, nl).split(' ');
			data = text.substr(nl + 1);
			win.logOff = hdr[0] * 1;
			logShow(data, hdr[1] == '1');
			return;
		}

		/* container: all of it the first time, then lines newer than the newest we have */
		if (win.logKey == '') {
			lines = text.split('\n');
			for (i = lines.length - 1; i >= 0; --i)
				if ((k = tsKey(lines[i]))) { win.logKey = k; break; }
			logShow(text, 1);
			return;
		}
		lines = text.split('\n');
		add = [];
		for (i = 0; i < lines.length; ++i) {
			k = tsKey(lines[i]);
			if (k && k > win.logKey) {
				add.push(lines[i]);
				win.logKey = k;
			}
		}
		if (add.length) logShow(add.join('\n')+'\n', 0);
	}
	x.onError = function() { if (gen == win.logGen) win.logPending = 0; }

	if (src == 'stack')
		x.get('docker/log', 'name='+escapeCGI(name)+'&from='+(win.logOff >= 0 ? win.logOff : ''));
	else
		x.get('docker/clog', 'id='+escapeCGI(src)+(win.logKey ? '&since='+(Date.parse(win.logKey.substr(0, 19)+'Z') / 1000)+'.'+win.logKey.substr(20) : ''));
}

/* put TEXT in the log box (REPLACE) or after what is there; like a terminal,
   keep up with new lines while at the bottom, stay put when scrolled up */
function logShow(text, replace) {
	var t = E('dk-log');
	var atEnd = (t.scrollTop + t.clientHeight >= t.scrollHeight - 4) || t.value == '';
	var top = t.scrollTop;

	if (replace) {
		if (t.value == text) return;
		t.value = text;
	}
	else if (text != '')
		t.value += text;
	else
		return;
	t.scrollTop = atEnd ? t.scrollHeight : top;
}

function copyLog() {
	var t = E('dk-log');
	t.select();
	try { document.execCommand('copy'); } catch (ex) { }
}

/* how: 'check', 'save' or 'up' */
function saveWin(how) {
	var name = E('dk-name').value.trim(), mode = E('dk-mode').value * 1, desc = E('dk-desc').value.replace(/[<>]/g, '_');
	var text = E('dk-editor').value, isNew = (win.mode == 'new'), x, list, i;

	ferror.clear('dk-name');
	if (isNew) {
		if (!name.match(/^[a-z0-9][a-z0-9_-]{0,31}$/)) {
			ferror.set('dk-name', 'Lower-case letters, digits, "_" and "-", starting with a letter or digit (up to 32)', 0);
			return;
		}
		if (findStack(name)) {
			ferror.set('dk-name', 'A stack with this name already exists', 0);
			return;
		}
	}

	if (!(x = new XmlHttp())) return;
	elem.setInnerHTML('dk-msg', '<i>Checking...<\/i>');
	x.onCompleted = function(t) {
		var j = null;
		try { j = JSON.parse(t); } catch (ex) { }
		if (!j || !j.ok) {
			elem.setInnerHTML('dk-msg', '<b>'+(how == 'check' ? 'Not valid' : 'Not saved')+':<\/b><pre>'+escapeHTML(j && j.error ? j.error : 'failed')+'<\/pre>');
			return;
		}
		if (how == 'check') {
			elem.setInnerHTML('dk-msg', '<div class="ok">&#10003; Valid.<\/div>');
			return;
		}
		win.orig = text;

		/* the stack list: a new stack, or a changed Start / Description */
		list = [];
		for (i = 0; i < stacks.length; ++i)
			list.push(stacks[i].name == name ? { name: name, mode: mode, desc: desc } : stacks[i]);
		if (isNew) list.push({ name: name, mode: mode, desc: desc });

		putStacks(list, function(ok) {
			if (!ok) return;
			if (isNew) {
				win.mode = 'stack';
				win.name = win.label = name;
				E('dk-name').readOnly = true;
			}
			elem.setInnerHTML('dk-msg', '<div class="ok">&#10003; '+(isNew ? 'Created.' : 'Saved.')+'<\/div>');
			renderWin();
			if (how == 'up') stackAction('up', name);
		});
	}
	x.onError = function(ex) { elem.setInnerHTML('dk-msg', 'Error: '+escapeHTML(''+ex)); }
	x.post('docker/compose', 'name='+escapeCGI(name)+'&content='+escapeCGI(text)+'&check='+(how == 'check' ? 1 : 0));
}

/* Tab in the editor indents instead of leaving it */
function editorKey(ev) {
	if (ev.key != 'Tab' || ev.shiftKey || ev.ctrlKey || ev.altKey) return true;
	var t = E('dk-editor'), a = t.selectionStart, b = t.selectionEnd;
	t.value = t.value.substring(0, a)+'  '+t.value.substring(b);
	t.selectionStart = t.selectionEnd = a + 2;
	ev.preventDefault();
	return false;
}

/* ------------------------------------------------------- storage picker */

var parts = [];
var partsIn = 0;	/* until docker/parts answers, the Partition list is only a placeholder */

function partOk(p) {
	return p.type == 'ext4' || p.type == 'btrfs' || p.type == 'xfs';
}

/* fill the Partition list from docker/parts; keep the current choice */
function loadParts() {
	fetchJSON('docker/parts', function(j) {
		var sel = E('_f_docker_part'), cur = (sel.value && sel.value != '*') ? sel.value : nvram.docker_uuid;
		var i, p, o, t, have = 0;

		parts = j || [];
		partsIn = 1;
		sel.options.length = 0;
		sel.options[sel.options.length] = new Option('Choose a partition', '');
		for (i = 0; i < parts.length; ++i) {
			p = parts[i];
			t = (p.label ? p.label+' - ' : '')+p.dev+', '+p.type+', '+size(p.size)+', '+(p.usb ? 'USB' : 'internal');
			if (!partOk(p)) t += ' (Docker needs ext4, btrfs or xfs)';
			o = new Option(t, p.uuid);
			o.disabled = !partOk(p);
			sel.options[sel.options.length] = o;
			if (p.uuid == cur) have = 1;
		}
		if (cur != '' && !have)
			sel.options[sel.options.length] = new Option('UUID '+cur+' (not connected)', cur);
		sel.options[sel.options.length] = new Option('Other (enter its UUID)', '*');
		sel.value = cur;
		if (sel.value != cur) sel.value = '';
		verifyFields(null, 1);
	});
}

function partHint() {
	var u = E('_f_docker_part').value, s = '', i, p = null;

	for (i = 0; i < parts.length; ++i) if (parts[i].uuid == u) p = parts[i];
	if (p && !p.usb && p.mnt)
		s = 'Internal, mounted on <code>'+escapeHTML(p.mnt)+'<\/code>.';
	else if (p && !p.usb)
		s = 'Internal: Docker mounts it on <code>/mnt/docker<\/code>.';
	elem.setInnerHTML('part-hint', '<small>'+s+'<\/small>');
}

/* Folder storage: say what /opt/docker is really on. Usually the boot disk,
 * but an fstab line or a script can mount another disk on /opt. */
function optHint() {
	var o = dstate && dstate.opt, s = '', i, p = null;

	if (E('_f_docker_storage').value == '0' && o && o.mnt) {
		if (o.mnt == '/')
			s = 'On the boot disk.';
		else {
			for (i = 0; i < parts.length; ++i) if (parts[i].dev == o.dev) p = parts[i];
			s = 'On <code>'+escapeHTML(o.dev)+'<\/code>'+(p ? (p.usb ? ' (USB)' : ' (internal)') : '')+', mounted on <code>'+escapeHTML(o.mnt)+'<\/code>, not the boot disk.';
		}
	}
	elem.setInnerHTML('opt-hint', s ? '<small>'+s+'<\/small>' : '');
}

function verifyFields(focused, quiet) {
	var part = E('_f_docker_storage').value == '1';
	var other = E('_f_docker_part').value == '*';
	var ok = 1;

	elem.display(PR('_f_docker_part'), part);
	elem.display(PR('_f_docker_uuid'), part && other);
	partHint();
	optHint();

	ferror.clear('_f_docker_part');
	ferror.clear('_f_docker_uuid');
	if (part && E('_f_docker_part').value == '') {
		ferror.set('_f_docker_part', 'Choose a partition', quiet);
		ok = 0;
	}
	if (part && other && !E('_f_docker_uuid').value.match(/^[0-9A-Fa-f-]{4,36}$/)) {
		ferror.set('_f_docker_uuid', 'Filesystem UUID of an ext4, btrfs or xfs partition (see blkid)', quiet);
		ok = 0;
	}

	if (!v_range('_f_docker_up_timeout', quiet, 30, 1800)) ok = 0;
	if (!v_range('_f_docker_late_delay', quiet, 0, 600)) ok = 0;

	ferror.clear('_f_docker_pool');
	if (!E('_f_docker_pool').value.match(/^\d+\.\d+\.\d+\.\d+\/\d+$/)) {
		ferror.set('_f_docker_pool', 'Network in CIDR form, e.g. 172.31.0.0/16', quiet);
		ok = 0;
	}
	ferror.clear('_f_docker_bip');
	if (!E('_f_docker_bip').value.match(/^\d+\.\d+\.\d+\.\d+\/\d+$/)) {
		ferror.set('_f_docker_bip', 'Address in CIDR form, e.g. 172.30.0.1/24', quiet);
		ok = 0;
	}

	/* a default changed: the Stacks and Access tabs show it on unruled containers */
	if (focused && focused.id && focused.id.indexOf('_f_def_') == 0)
		render();
	updateBar();

	return ok;
}

function defAccessFields() {
	var def = nvram.docker_access_def.split('<'), m = [];
	m.push({ name: 'f_def_inet', type: 'checkbox', suffix: ' Internet &nbsp; ', value: def[0] == '1' });
	m.push({ name: 'f_def_router', type: 'checkbox', suffix: ' Router &nbsp; ', value: inList(def[1] || '', 'router') });
	for (var i = 0; i < lans.length; ++i)
		m.push({ name: 'f_def_lan_'+lans[i], type: 'checkbox', suffix: ' '+lans[i]+' &nbsp; ', value: inList(def[1] || '', lans[i]) });
	return m;
}

function defExposeFields() {
	var m = [];
	m.push({ name: 'f_def_from_wan', type: 'checkbox', suffix: ' WAN &nbsp; ', value: inList(nvram.docker_expose_def, 'wan') });
	for (var i = 0; i < lans.length; ++i)
		m.push({ name: 'f_def_from_'+lans[i], type: 'checkbox', suffix: ' '+lans[i]+' &nbsp; ', value: inList(nvram.docker_expose_def, lans[i]) });
	if (vpnServer || inList(nvram.docker_expose_def, 'vpn'))
		m.push({ name: 'f_def_from_vpn', type: 'checkbox', suffix: ' '+fromLabel('vpn')+' &nbsp; ', value: inList(nvram.docker_expose_def, 'vpn') });
	return m;
}

/* ---------------------------------------------------------------- save */

function save() {
	var fom = E('t_fom'), v, p, restart, i;

	if (!verifyFields(null, 0)) {
		showTab('settings');
		return;
	}

	v = collect();
	for (i = 0; i < SAVE_KEYS.length; ++i)
		fom[SAVE_KEYS[i]].value = v[SAVE_KEYS[i]];

	p = pending();
	restart = needsRestart(p);
	/* restarting dockerd stops every container: only when a daemon setting changed;
	   the firewall makes the Docker chains and fills them, and restarting it is cheap */
	if (restart)
		fom._service.value = 'firewall-restart,docker-restart';
	else if (p.length)
		fom._service.value = (p.length == 1 && (p[0] == 'docker_up_timeout' || p[0] == 'docker_late_delay')) ? '' : 'firewall-restart';
	else
		fom._service.value = '';
	/* dnsmasq listens on the Docker bridges only while Docker is on */
	if (p.indexOf('docker_enable') != -1)
		fom._service.value += (fom._service.value ? ',' : '')+'dnsmasq-restart';
	fom._nextwait.value = restart ? 10 : 1;

	form.submit(fom, 1);
}

function discard() {
	if (confirm('Discard all unsaved changes?'))
		reloadPage();
}

function init() {
	var t = tabFromName() || cookie.get(cprefix+'_tab');

	loadParts();
	showTab(t || 'stacks');
	updateBar();
	refresh();
	ref.initPage(5000, 5);	/* every 5 s unless the cookie says otherwise (One off, another time, or stopped) */

	document.addEventListener('pointerdown', pressStart, true);
	document.addEventListener('pointerup', pressEnd, true);
	document.addEventListener('pointercancel', pressEnd, true);

	document.addEventListener('keydown', function(ev) {
		if (ev.key != 'Escape') return;
		if (E('dk-ask').style.display == 'block') askClose();
		else if (E('dk-win').style.display == 'block') closeWin();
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

<input type="hidden" name="_nextpage" value="docker.asp">
<input type="hidden" name="_nextwait" value="1">
<input type="hidden" name="_service" value="">
<input type="hidden" name="docker_enable">
<input type="hidden" name="docker_storage">
<input type="hidden" name="docker_uuid">
<input type="hidden" name="docker_pool">
<input type="hidden" name="docker_bip">
<input type="hidden" name="docker_up_timeout">
<input type="hidden" name="docker_late_delay">
<input type="hidden" name="docker_access">
<input type="hidden" name="docker_access_def">
<input type="hidden" name="docker_expose">
<input type="hidden" name="docker_expose_def">

<!-- / / / -->

<div class="section-title">Docker</div>
<div class="section">
	<div id="dk-status" class="dk-status">...</div>

	<div class="dk-tabs">
		<span class="dk-tab on" id="dk-tab-stacks" onclick="showTab('stacks')">Stacks</span>
		<span class="dk-tab" id="dk-tab-containers" onclick="showTab('containers')">Containers</span>
		<span class="dk-tab" id="dk-tab-access" onclick="showTab('access')">Access</span>
		<span class="dk-tab" id="dk-tab-images" onclick="showTab('images')">Images</span>
		<span class="dk-tab" id="dk-tab-apps" onclick="showTab('apps')">Apps</span>
		<span class="dk-tab" id="dk-tab-settings" onclick="showTab('settings')">Settings</span>
		<span style="margin-left:auto; align-self:center; padding-bottom:3px"><script>genStdRefresh(1, 1, 'ref.toggle()');</script></span>
	</div>

	<!-- Stacks -->
	<div class="dk-pane on" id="dk-pane-stacks">
		<div class="dk-toolbar">
			<input type="button" class="dbtn pri" value="+ New stack" onclick="openNew()">
			<span class="dk-muted">A stack is a folder with a <span class="dk-mono">compose.yaml</span>. Changes on this tab take effect at once.</span>
		</div>
		<div id="dk-stacks"></div>
	</div>

	<!-- Apps: ready-made stacks -->
	<div class="dk-pane" id="dk-pane-apps">
		<p class="dk-muted" style="margin-top:0">Ready-made stacks: <b>Deploy</b> creates the stack with the ports below, downloads the image and starts it. It is then an ordinary stack on the Stacks tab, to edit, stop or delete.</p>
		<div class="dk-apps" id="dk-apps"></div>
	</div>

	<!-- Containers outside stacks -->
	<div class="dk-pane" id="dk-pane-containers">
		<div id="dk-containers"></div>
	</div>

	<!-- Access -->
	<div class="dk-pane" id="dk-pane-access">
		<p class="dk-muted" style="margin-top:0">Every container's firewall rules in one place, including those of stacks that are down, of containers that do not exist yet, and of containers that are gone. Changes here are kept with the bar at the bottom of the window.</p>
		<div class="dk-sec">Outgoing: what each container can connect to</div>
		<div id="dk-acc-reach"></div>
		<div class="dk-toolbar">
			<input type="text" id="dk-new-key" size="28" maxlength="72" placeholder="stack/service or container name" onkeydown="if (event.key == 'Enter') { addReach(); return false; }">
			<input type="button" class="dbtn" value="+ Rule" onclick="addReach()">
			<span class="dk-muted">for a container not in a saved stack, made later</span>
		</div>
		<div class="dk-sec">Incoming: who can connect to each published port</div>
		<div id="dk-acc-ports"></div>
		<div class="dk-toolbar">
			<input type="text" id="dk-new-pkey" size="28" maxlength="72" placeholder="stack/service or container name" onkeydown="if (event.key == 'Enter') { addFrom(); return false; }">
			<select id="dk-new-proto"><option value="tcp">TCP</option><option value="udp">UDP</option></select>
			<input type="text" id="dk-new-port" size="6" maxlength="5" placeholder="port" onkeydown="if (event.key == 'Enter') { addFrom(); return false; }">
			<input type="button" class="dbtn" value="+ Port rule" onclick="addFrom()">
			<span class="dk-muted">for a port of a container made later, or of a host-network container</span>
		</div>
		<div id="dk-acc-foot"></div>
	</div>

	<!-- Images -->
	<div class="dk-pane" id="dk-pane-images">
		<div class="dk-toolbar">
			<input type="button" class="dbtn danger" value="Remove unused images" onclick="pruneImages()">
			<span class="dk-muted">Images no container and no saved stack uses. They are downloaded again when needed.</span>
		</div>
		<div id="dk-images"></div>
	</div>

	<!-- Settings -->
	<div class="dk-pane" id="dk-pane-settings">
		<div class="section-title">Docker</div>
		<script>
			createFieldTable('', [
				{ title: 'Enable Docker', name: 'f_docker_enable', type: 'checkbox', value: nvram.docker_enable == '1' },
				{ title: 'Storage', name: 'f_docker_storage', type: 'select', options: [['0', 'Folder (/opt/docker)'], ['1', 'Partition (by UUID)']], value: nvram.docker_storage, suffix: ' <span id="opt-hint"><\/span>' },
				{ title: 'Partition', indent: 2, name: 'f_docker_part', type: 'select', options: [['', 'Looking for partitions...']], suffix: ' <input type="button" class="dbtn" value="Rescan" onclick="loadParts()"> <span id="part-hint"><\/span>' },
				{ title: 'Filesystem UUID', indent: 2, name: 'f_docker_uuid', type: 'text', maxlen: 36, size: 40, value: nvram.docker_uuid, suffix: ' <small>ext4, btrfs or xfs; Docker uses a <code>tomato-docker<\/code> folder on it<\/small>' }
			]);
		</script>

		<div class="section-title">Stacks</div>
		<script>
			createFieldTable('', [
				{ title: 'Compose time limit', name: 'f_docker_up_timeout', type: 'text', maxlen: 4, size: 6, value: nvram.docker_up_timeout, suffix: ' <small>seconds per Up, Update, Pull or Down before it is stopped (30-1800)<\/small>' },
				{ title: 'Late-stage delay', name: 'f_docker_late_delay', type: 'text', maxlen: 3, size: 6, value: nvram.docker_late_delay, suffix: ' <small>seconds after boot services start (0-600)<\/small>' }
			]);
		</script>

		<div class="section-title">Networks <small>(change only if they clash with a LAN or VPN)</small></div>
		<script>
			createFieldTable('', [
				{ title: 'Stack address pool', name: 'f_docker_pool', type: 'text', maxlen: 18, size: 20, value: nvram.docker_pool, suffix: ' <small>each stack gets a /24 from it<\/small>' },
				{ title: 'docker0 address', name: 'f_docker_bip', type: 'text', maxlen: 18, size: 20, value: nvram.docker_bip, suffix: ' <small>for containers made with plain <code>docker run<\/code>; keep outside the pool<\/small>' }
			]);
		</script>

		<div class="section-title">Defaults for containers without their own rule</div>
		<script>
			createFieldTable('', [
				{ title: 'Outgoing (can connect to)', multi: defAccessFields() },
				{ title: 'Incoming (reachable from)', multi: defExposeFields() }
			]);
		</script>
	</div>
</div>

<!-- / / / -->

<div class="section-title">Notes <small><i><a href="javascript:toggleVisibility(cprefix,'notes');" id="toggleLink-notes"><span id="sesdiv_notes_showhide">(Show)</span></a></i></small></div>
<div class="section" id="sesdiv_notes" style="display:none">
	<ul>
		<li><b>Stacks</b> - A stack is a Docker Compose project, kept at <code>&lt;data root&gt;/stacks/&lt;name&gt;/compose.yaml</code> (e.g. <code>/opt/docker/stacks/gitea/compose.yaml</code>). An <code>.env</code> file and bind-mounted folders (<code>./data:/data</code>) can sit beside it. Containers in one stack can always reach each other.</li>
		<li><b>Start</b> - <i>Early</i>: as soon as Docker is up, before the WAN (images are never downloaded in this stage; a missing one is fetched once the WAN is up). <i>After WAN</i>: once the WAN is up and the clock is set. <i>Late</i>: after the rest of the router's services. <i>Manual</i>: only with the Up button. Starting containers never holds up the router's boot.</li>
		<li><b>restart: unless-stopped</b> - Recommended in compose files: Docker revives a crashed container, and a stopped stack stays stopped until its stage comes round.</li>
		<li><b>Down</b> - Keeps the stack down until you press Up, even across WAN reconnects. A reboot or Docker restart starts it again by its stage.</li>
		<li><b>Access</b> - Rules belong to a container: <code>stack/service</code> for a stack's container (the rule survives the container being re-created), or the container's name. Containers with no rule get the defaults on the Settings tab. A stack that is down keeps its rules, and its services are listed from its compose file.</li>
		<li><b>Outgoing and incoming</b> - <i>Outgoing</i> is what a container can start a connection to: the internet, the router, a LAN; replies to it always get back. <i>Router</i> covers the router's own services (web interface, file sharing...), host-network containers, and other stacks' published ports through the router's address; DNS and NTP are always allowed, and a container can always use its own stack's published ports. LAN devices see the router's address as the source. <i>Incoming</i> is who can start a connection to a port the container publishes. The router itself can always connect to published ports.</li>
		<li><b>Published ports</b> - A port published in a compose file (<code>ports: - "8080:80"</code>) is reachable on the router's address of each LAN ticked (and on the WAN address from that LAN), and on the WAN if WAN is ticked. <i>Only from</i> limits it to the addresses or networks listed, separated by commas (e.g. <code>203.0.113.5, 198.51.100.0/24</code>), at most 16; they apply on every ticked interface, so with a LAN ticked, list its network too. Empty means anyone.</li>
		<li><b>Host network</b> - A container with <code>network_mode: host</code> uses the router's own ports: LANs can always reach them; add a port rule with WAN ticked to open one to the WAN. What it can connect to cannot be limited.</li>
		<li><b>Saving</b> - The stack list and compose files are stored at once. Settings and access rules wait for the bar at the bottom; changing Enable, Storage or the network addresses restarts Docker, which stops all containers.</li>
	</ul>
</div>

<div id="dk-spacer"></div>
<div id="footer">&nbsp;</div>

</td></tr>
</table>

<!-- unsaved changes -->
<div id="dk-bar">
	<b id="dk-bar-count"></b>
	<span id="dk-bar-text"></span>
	<span id="footer-msg"></span>
	<span class="right">
		<input type="button" class="dbtn" value="Discard" id="cancel-button" onclick="discard()">
		<input type="button" class="dbtn pri" value="Save" id="save-button" onclick="save()">
	</span>
</div>
</form>

<!-- stack / log window -->
<div id="dk-win" onclick="if (event.target == this) closeWin()">
	<div id="dk-dlg" class="dk-dlg" role="dialog" aria-modal="true">
		<div class="dk-dlg-head" id="dk-head"></div>
		<div class="dk-fields" id="dk-fields">
			<label>Name<input type="text" id="dk-name" class="dk-mono" size="24" maxlength="32"><span class="hint dk-muted"><small>lower-case; also its folder name</small></span></label>
			<label>Start<select id="dk-mode"><option value="0">Manual</option><option value="1">Early</option><option value="2">After WAN</option><option value="3">Late</option></select><span class="hint dk-muted" style="max-width:300px"><small><script>document.write(MODE_HINT)</script></small></span></label>
			<label>Description<input type="text" id="dk-desc" size="30" maxlength="64"></label>
		</div>
		<div class="dk-tabs" id="dk-wtabs">
			<span class="dk-tab on" id="dk-wtab-compose" onclick="winTab('compose')">Compose file</span>
			<span class="dk-tab" id="dk-wtab-log" onclick="winTab('log')">Log</span>
		</div>
		<div class="dk-dlg-body">
			<div id="dk-pane-compose">
				<textarea id="dk-editor" spellcheck="false" wrap="off" onkeydown="return editorKey(event)" aria-label="compose.yaml"></textarea>
				<div id="dk-msg"></div>
			</div>
			<div id="dk-pane-log" style="display:none">
				<div class="dk-toolbar">
					<label>Show <select id="dk-src" onchange="pickSrc()"></select></label>
					<span class="right"><input type="button" class="dbtn" value="Copy" onclick="copyLog()"></span>
				</div>
				<textarea id="dk-log" readonly wrap="off" aria-label="Log" placeholder="(empty)"></textarea>
			</div>
		</div>
		<div class="dk-dlg-foot" id="dk-foot"></div>
	</div>
</div>

<!-- Delete stack -->
<div id="dk-ask" onclick="if (event.target == this) askClose()">
	<div class="dk-dlg" role="dialog" aria-modal="true">
		<div class="dk-dlg-head" id="dk-ask-head"></div>
		<div class="dk-dlg-body">
			<p>It leaves the stack list. Its access rules stay until you remove them on the Access tab.</p>
			<p id="dk-ask-keep" class="dk-muted">Its folder stays on the disk, so a new stack of the same name starts with the same settings and data.</p>
			<label><input type="checkbox" id="dk-ask-purge" onclick="askPurge()"><span>Also delete its data: the folder <span class="dk-mono" id="dk-ask-folder"></span> (the compose file, settings and anything else in it) and the volumes Compose made for it. A new stack of the same name then starts fresh. <b>This cannot be undone.</b><br><span class="dk-muted">Folders it mounts from elsewhere on the disk, and external volumes, are not touched.</span></span></label>
		</div>
		<div class="dk-dlg-foot">
			<span class="right">
				<input type="button" class="dbtn" value="Cancel" id="dk-ask-no" onclick="askClose()">
				<input type="button" class="dbtn danger" value="Delete stack" id="dk-ask-yes" onclick="askDelete()">
			</span>
		</div>
	</div>
</div>

<script>parseStacks(); parseRules(); verifyFields(null, 1);</script>
</body>
</html>
