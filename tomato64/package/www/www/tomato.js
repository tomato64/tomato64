/*
 * Tomato GUI
 * Copyright (C) 2006-2010 Jonathan Zarate
 * http://www.polarcloud.com/tomato/
 *
 * For use with Tomato Firmware only.
 * No part of this file may be used without permission.
 *
 * Fixes/updates (C) 2018 - 2026 pedro
 * https://freshtomato.org/
 */

// -----------------------------------------------------------------------------

/* global variables */
var mac_null = '00:00:00:00:00:00';
var serviceLastUp = [];
var countButton = 0;

// -----------------------------------------------------------------------------

/* OUI-BEGIN */
var xoboui = null;
/* OUI-END */

Array.prototype.find = function(v) {
	for (var i = 0; i < this.length; ++i)
		if (this[i] == v) return i;
	return -1;
}

Array.prototype.remove = function(v) {
	for (var i = 0; i < this.length; ++i) {
		if (this[i] == v) {
			this.splice(i, 1);
			return true;
		}
	}
	return false;
}

// -----------------------------------------------------------------------------

String.prototype.trim = function() {
	return this.replace(/^\s+/, '').replace(/\s+$/, '');
}

// -----------------------------------------------------------------------------

Number.prototype.pad = function(min) {
	var s = this.toString();
	while (s.length < min) s = '0'+s;
	return s;
}

Number.prototype.hex = function(min) {
	var h = '0123456789ABCDEF';
	var n = this;
	var s = '';
	do {
		s = h.charAt(n & 15)+s;
		n = n >>> 4;
	} while ((--min > 0) || (n > 0));
	return s;
}

// -----------------------------------------------------------------------------

// ---- Element.prototype. doesn't work with all browsers

var elem = {
	getOffset: function(e) {
		var r = { x: 0, y: 0 };
		e = E(e);
		while (e.offsetParent) {
			r.x += e.offsetLeft;
			r.y += e.offsetTop;
			e = e.offsetParent;
		}
		return r;
	},

	addClass: function(e, name) {
		if ((e = E(e)) == null) return;
		var a = e.className.split(/\s+/);
		var k = 0;
		for (var i = 1; i < arguments.length; ++i) {
			if (a.find(arguments[i]) == -1) {
				a.push(arguments[i]);
				k = 1;
			}
		}
		if (k) e.className = a.join(' ');
	},

	removeClass: function(e, name) {
		if ((e = E(e)) == null) return;
		var a = e.className.split(/\s+/);
		var k = 0;
		for (var i = 1; i < arguments.length; ++i)
			k |= a.remove(arguments[i]);
		if (k) e.className = a.join(' ');
	},

	remove: function(e) {
		 if ((e = E(e)) != null) e.parentNode.removeChild(e);
	},

	parentElem: function(e, tagName) {
		e = E(e);
		tagName = tagName.toUpperCase();
		while (e.parentNode) {
			e = e.parentNode;
			if (e.tagName == tagName) return e;
		}
		return null;
	},

	display: function() {
		var enable = arguments[arguments.length - 1];
		for (var i = 0; i < arguments.length - 1; ++i) {
			E(arguments[i]).style.display = (enable ? '' : 'none');
		}
	},

	isVisible: function(e) {
		e = E(e);
		while (e) {
			if (e.style.display == 'none') return false;;
			e = e.parentNode;
		}
		return true;
	},

	setInnerHTML: function(e, html) {
		 e = E(e);
		 if (e.innerHTML != html) e.innerHTML = html; /* reduce flickering */
	}
};

// -----------------------------------------------------------------------------

var fields = {
	getAll: function(e) {
		var a = [];
		switch (e.tagName) {
			case 'INPUT':
			case 'SELECT':
				a.push(e);
			break;
			default:
				if (e.childNodes) {
					for (var i = 0; i < e.childNodes.length; ++i) {
						a = a.concat(fields.getAll(e.childNodes[i]));
					}
				}
		}
		return a;
	},
	disableAll: function(e, d) {
		var i;

		if ((typeof(e.tagName) == 'undefined') && (typeof(e) != 'string')) {
			for (i = e.length - 1; i >= 0; --i) {
				e[i].disabled = d;
			}
		}
		else {
			var a = this.getAll(E(e));
			for (var i = a.length - 1; i >= 0; --i) {
				a[i].disabled = d;
			}
		}
	},
	radio: {
		selected: function(e) {
			for (var i = 0; i < e.length; ++i) {
				if (e[i].checked) return e[i];
			}
			return null;
		},
		find: function(e, value) {
			for (var i = 0; i < e.length; ++i) {
				if (e[i].value == value) return e[i];
			}
			return null;
		}
	}
};

// -----------------------------------------------------------------------------

var form = {
	submitHidden: function(url, fields) {
		var fom, body;

		fom = document.createElement('FORM');
		fom.action = url;
		fom.method = 'post';
		for (var f in fields) {
			var e = document.createElement('INPUT');
			e.type = 'hidden';
			e.name = f;
			e.value = fields[f];
			fom.appendChild(e);
		}
		body = document.getElementsByTagName('body')[0];
		fom = body.appendChild(fom);
		this.submit(fom);
		body.removeChild(fom);
	},

	submit: function(fom, async, url) {
		var e, v, f, i, wait, msg, sb, cb, nomsg = 0;

		fom = E(fom);

		if (isLocal()) {
			this.dump(fom, async, url);
			return;
		}

		if (this.xhttp) return;

		if ((sb = E('save-button')) != null) sb.disabled = 1;
		if ((cb = E('cancel-button')) != null) cb.disabled = 1;

		if ((!async) || (!useAjax())) {
			this.addId(fom);
			if (url) fom.action = url;
			fom.submit();
			if (typeof update_nvram === 'function') update_nvram(fom);
			return;
		}

		v = ['_ajax=1'];
		wait = 5;
		for (var i = 0; i < fom.elements.length; ++i) {
			f = fom.elements[i];
			if ((f.disabled) || (f.name == '') || (f.name.substr(0, 2) == 'f_')) continue;
			if ((f.tagName == 'INPUT') && ((f.type == 'CHECKBOX') || (f.type == 'RADIO')) && (!f.checked)) continue;
			if (f.name == '_nextwait') {
				wait = f.value * 1;
				if (isNaN(wait))
					wait = 5;
				else
					wait = Math.abs(wait);
			}
			if (f.name == '_nofootermsg') {
				nomsg = f.value * 1;
				if (isNaN(nomsg))
					nomsg = 0;
			}
			v.push(escapeCGI(f.name)+'='+escapeCGI(f.value));
		}

		if ((msg = E('footer-msg')) != null && !nomsg) {
			msg.innerHTML = 'Saving...';
			msg.style.display = 'inline';
		}

		this.xhttp = new XmlHttp();
		this.xhttp.onCompleted = function(text, xml) {
			if (msg && !nomsg) {
				if (text.match(/@msg:(.+)/))
					msg.innerHTML = escapeHTML(RegExp.$1);
				else
					msg.innerHTML = 'Saved';

				if (typeof update_nvram === 'function') update_nvram(fom);
			}
			setTimeout(
				function() {
					if (sb) sb.disabled = 0;
					if (cb) cb.disabled = 0;
					if (msg) msg.style.display = 'none';
					if (typeof(submit_complete) != 'undefined') submit_complete();
				}, wait * 1100);
			form.xhttp = null;
		}
		this.xhttp.onError = function(x) {
			if (url) fom.action = url;
			fom.submit();
		}

		this.xhttp.post(url ? url : fom.action, v.join('&'));
	},

	addId: function(fom) {
		var e;

		if (typeof(fom._http_id) == 'undefined') {
			e = document.createElement('INPUT');
			e.type = 'hidden';
			e.name = '_http_id';
			e.value = nvram.http_id;
			fom.appendChild(e);
		}
		else
			fom._http_id.value = nvram.http_id;
	},

	addIdAction: function(fom) {
		if (fom.action.indexOf('?') != -1)
			fom.action += '&_http_id='+nvram.http_id;
		else
			fom.action += '?_http_id='+nvram.http_id;
	},

	dump: function(fom, async, url) {
	}
};

// -----------------------------------------------------------------------------

var ferror = {
	set: function(e, message, quiet) {
		if ((e = E(e)) == null) return;
		e._error_msg = message;
		e._error_org = e.title;
		e.title = message;
		elem.addClass(e, 'error');
		if (!quiet) this.show(e);
	},

	clear: function(e) {
		if ((e = E(e)) == null) return;
		e.title = e._error_org || '';
		elem.removeClass(e, 'error');
		e._error_msg = null;
		e._error_org = null;
	},

	clearAll: function(e) {
		for (var i = 0; i < e.length; ++i)
			this.clear(e[i]);
	},

	show: function(e) {
		if ((e = E(e)) == null) return;
		if (!e._error_msg) return;
		elem.addClass(e, 'error-focused');
		e.focus();
		alert(e._error_msg);
		elem.removeClass(e, 'error-focused');
	},

	ok: function(e) {
		if ((e = E(e)) == null) return 0;
		return !e._error_msg;
	}
};

// -----------------------------------------------------------------------------

function fixFile(name) {
	var i;
	if (((i = name.lastIndexOf('/')) > 0) || ((i = name.lastIndexOf('\\')) > 0))
		name = name.substring(i + 1, name.length);
	return name;
}

function _v_range(e, quiet, min, max, name) {
	if ((e = E(e)) == null) return 0;
	var v = e.value;
	if ((!v.match(/^ *[-\+]?\d+ *$/)) || (v < min) || (v > max)) {
		ferror.set(e, 'Invalid '+name+'. Valid range: '+min+'-'+max, quiet);
		return 0;
	}
	e.value = v * 1;
	ferror.clear(e);
	return 1;
}

function v_range(e, quiet, min, max) {
	return _v_range(e, quiet, min, max, 'number');
}

function v_port(e, quiet) {
	return _v_range(e, quiet, 1, 0xFFFF, 'port');
}

function v_octet(e, quiet) {
	return _v_range(e, quiet, 1, 254, 'address');
}

function v_mins(e, quiet, min, max) {
	var v, m;

	if ((e = E(e)) == null) return 0;
	if (e.value.match(/^\s*(.+?)([mhd])?\s*$/)) {
		m = 1;
		if (RegExp.$2 == 'h')
			m = 60;
		else if (RegExp.$2 == 'd')
			m = 60 * 24;

		v = Math.round(RegExp.$1 * m);
		if (!isNaN(v)) {
			e.value = v;
			return _v_range(e, quiet, min, max, 'minutes');
		}
	}
	ferror.set(e, 'Invalid number of minutes', quiet);
	return 0;
}

function v_macip(e, quiet, bok, lan_ipaddr, lan_netmask) {
	var s, a, b, c, d, i;
	var ipp, temp;

	temp = lan_ipaddr.split('.');
	ipp = temp[0]+'.'+temp[1]+'.'+temp[2]+'.';

	if ((e = E(e)) == null) return 0;
	s = e.value.replace(/\s+/g, '');

	if ((a = fixMAC(s)) != null) {
		if (isMAC0(a)) {
			if (bok)
				e.value = '';
			else {
				ferror.set(e, 'Invalid MAC or IP address');
				return false;
			}
		}
		else
			e.value = a;

		ferror.clear(e);
		return true;
	}

	a = s.split('-');

	if (a.length > 2) {
		ferror.set(e, 'Invalid IP address range', quiet);
		return false;
	}
	
	if (a[0].match(/^\d+$/)){
		a[0] = ipp + a[0];
		if ((a.length == 2) && (a[1].match(/^\d+$/)))
			a[1] = ipp + a[1];
	}
	else {
		if ((a.length == 2) && (a[1].match(/^\d+$/))) {
			temp = a[0].split('.');
			a[1]=temp[0]+'.'+temp[1]+'.'+temp[2]+'.'+a[1];
		}
	}
	for (i = 0; i < a.length; ++i) {
		b = a[i];
		b = fixIP(b);
		if (!b) {
			ferror.set(e, 'Invalid IP address', quiet);
			return false;
		}

		if ((aton(b) & aton(lan_netmask))!=(aton(lan_ipaddr) & aton(lan_netmask))) {
			ferror.set(e, 'IP address outside of LAN', quiet);
			return false;
		}

		d = (b.split('.'))[3];
		if (parseInt(d) <= parseInt(c)) {
			ferror.set(e, 'Invalid IP address range', quiet);
			return false;
		}

		a[i] = c = d;
	}
	e.value = b.split('.')[0]+'.'+b.split('.')[1]+'.'+b.split('.')[2]+'.'+a.join('-');
	return true;
}

function fixIP(ip, x) {
	var a, n, i;
	a = ip;
	i = a.indexOf("<br>");
	if (i > 0)
		a = a.slice(0, i);

	a = a.split('.');
	if (a.length != 4) return null;
	for (i = 0; i < 4; ++i) {
		n = a[i] * 1;
		if ((isNaN(n)) || (n < 0) || (n > 255)) return null;
		a[i] = n;
	}
	if ((x) && ((a[3] == 0) || (a[3] == 255))) return null;
	return a.join('.');
}

function v_ip(e, quiet, x) {
	var ip;

	if ((e = E(e)) == null) return 0;
	ip = fixIP(e.value, x);
	if (!ip) {
		ferror.set(e, 'Invalid IP address', quiet);
		return false;
	}
	e.value = ip;
	ferror.clear(e);
	return true;
}

function v_ipz(e, quiet) {
	if ((e = E(e)) == null) return 0;
	if (e.value == '') e.value = '0.0.0.0';
	return v_ip(e, quiet);
}

function v_dns(e, quiet) {
	if ((e = E(e)) == null) return 0;
	if (e.value == '') {
		e.value = '0.0.0.0';
	}
	else {
		var s = e.value.split(':');
		if (s.length == 1) {
			s.push(53);
		}
		else if (s.length != 2) {
			ferror.set(e, 'Invalid IP address or port', quiet);
			return false;
		}

		if ((s[0] = fixIP(s[0])) == null) {
			ferror.set(e, 'Invalid IP address', quiet);
			return false;
		}

		if ((s[1] = fixPort(s[1], -1)) == -1) {
			ferror.set(e, 'Invalid port', quiet);
			return false;
		}

		if (s[1] == 53)
			e.value = s[0];
		else
			e.value = s.join(':');
	}

	ferror.clear(e);
	return true;
}

function aton(ip) {
	var o, x, i;

	// ---- this is goofy because << mangles numbers as signed
	o = ip.split('.');
	x = '';
	for (i = 0; i < 4; ++i) x += (o[i] * 1).toString(16).padStart(2, '0');
	return parseInt(x, 16);
}

function ntoa(ip) {
	return ((ip >> 24) & 255)+'.'+((ip >> 16) & 255)+'.'+((ip >> 8) & 255)+'.'+(ip & 255);
}

// ---- 1.2.3.4, 1.2.3.4/24, 1.2.3.4/255.255.255.0, 1.2.3.4-1.2.3.5
function _v_iptip(e, ip, quiet) {
	var ma, x, y, z, oip;
	var a, b;

	oip = ip;

	/* x.x.x.x - y.y.y.y */
	if (ip.match(/^(.*)-(.*)$/)) {
		a = fixIP(RegExp.$1);
		b = fixIP(RegExp.$2);
		if ((a == null) || (b == null)) {
			ferror.set(e, oip+' - invalid IP address range', quiet);
			return null;
		}
		ferror.clear(e);

		if (aton(a) > aton(b)) return b+'-'+a;
		return a+'-'+b;
	}

	ma = '';

	/* x.x.x.x/nn */
	/* x.x.x.x/y.y.y.y */
	if (ip.match(/^(.*)\/(.*)$/)) {
		ip = RegExp.$1;
		b = RegExp.$2;

		ma = b * 1;
		if (isNaN(ma)) {
			ma = fixIP(b);
			if ((ma == null) || (!_v_netmask(ma))) {
				ferror.set(e, oip+' - invalid netmask', quiet);
				return null;
			}
		}
		else {
			if ((ma < 0) || (ma > 32)) {
				ferror.set(e, oip+' - invalid netmask', quiet);
				return null;
			}
		}
	}
	ip = fixIP(ip);
	if (!ip) {
		ferror.set(e, oip+' - invalid IP address', quiet);
		return null;
	}

	ferror.clear(e);
	return ip + ((ma != '') ? ('/' + ma) : '');
}

function v_iptip(e, quiet, multi) {
	var v, i;

	if ((e = E(e)) == null) return 0;
	v = e.value.split(',');
	if (multi) {
		if (v.length > multi) {
			ferror.set(e, 'Too many IP addresses', quiet);
			return 0;
		}
	}
	else {
		if (v.length > 1) {
			ferror.set(e, 'Invalid IP address', quiet);
			return 0;
		}
	}
	for (i = 0; i < v.length; ++i) {
		if ((v[i] = _v_iptip(e, v[i], quiet)) == null) return 0;
	}
	e.value = v.join(', ');
	return 1;
}

function _v_subnet(e, ip, quiet) {
	var ma, oip;
	oip = ip;

	/* x.x.x.x/nn */
	if (ip.match(/^(.*)\/(.*)$/)) {
		ip = RegExp.$1;
		ma = RegExp.$2;

		if ((ma < 0) || (ma > 32)) {
			ferror.set(e, oip+' - invalid subnet', quiet);
			return null;
		}
	}
	else {
		ferror.set(e, oip+' - invalid subnet', quiet);
		return null;
	}

	ferror.clear(e);
	return ip + ((ma != '') ? ('/' + ma) : '');
}

function v_subnet(e, quiet) {
	if ((_v_subnet(e, e.value, quiet)) == null) return 0;

	return 1;
}

function _v_domain(e, dom, quiet) {
	var s;

	s = dom.replace(/\s+/g, ' ').trim();
	if (s.length > 0) {
		s = _v_hostname(e, s, 1, 1, 7, '.', true);
		if (s == null) {
			ferror.set(e, 'Invalid name. Only characters "A-Z 0-9 . -" are allowed', quiet);
			return null;
		}
	}
	ferror.clear(e);
	return s;
}

/* TOMATO64-BEGIN */
/*
 * A server name for the nDPI match.
 *
 * Held to what the match and the rule can carry: the xt_ndpi hostname buffer
 * is 128 bytes, iptables-restore acts on whitespace, quoting and backslashes,
 * and '<', '>' and '|' separate the fields of the rule this ends up in. A
 * value wrapped in slashes is a regexp and is left to the kernel to compile.
 */
function v_ndpi_host(e, quiet) {
	var v;

	if ((e = E(e)) == null) return 0;

	v = e.value.trim().toLowerCase();
	if (v.length >= 128) {
		ferror.set(e, 'Host name is too long, 127 characters maximum', quiet);
		return 0;
	}
	if (v.match(/[\s"'\\<>|]/)) {
		ferror.set(e, 'Host name cannot contain spaces, quotes, backslashes, or < > |', quiet);
		return 0;
	}

	e.value = v;
	ferror.clear(e);
	return 1;
}

/* TOMATO64-END */
function v_domain(e, quiet) {
	var v;

	if ((e = E(e)) == null) return 0;
	if ((v = _v_domain(e, e.value, quiet)) == null) return 0;

	e.value = v;
	return 1;
}

/* IPV6-BEGIN */
function ExpandIPv6Address(ip) {
	var a, pre, n, i, fill, post;

	ip = ip.toLowerCase();
	if (!ip.match(/^(::)?([a-f0-9]{1,4}::?){0,7}([a-f0-9]{1,4})(::)?$/)) return null;

	a = ip.split('::');
	switch (a.length) {
		case 1:
			if (a[0] == '') return null;
			pre = a[0].split(':');
			if (pre.length != 8) return null;
			ip = pre.join(':');
		break;
		case 2:
			pre = a[0].split(':');
			post = a[1].split(':');
			n = 8 - pre.length - post.length;
			for (i = 0; i < 2; i++) {
				if (a[i]=='') n++;
			}
			if (n < 0) return null;
			fill = '';
			while (n-- > 0) fill += ':0';
			ip = pre.join(':')+fill+':'+post.join(':');
			ip = ip.replace(/^:/, '').replace(/:$/, '');
		break;
		default:
			return null;
	}

	ip = ip.replace(/([a-f0-9]{1,4})/ig, '000$1');
	ip = ip.replace(/0{0,3}([a-f0-9]{4})/ig, '$1');
	return ip;
}

function CompressIPv6Address(ip) {
	var a, segments;

	ip = ExpandIPv6Address(ip);
	if (!ip) return null;

	/* if (ip.match(/(?:^00)|(?:^fe[8-9a-b])|(?:^ff)/)) return null; // not valid routable unicast address */

	ip = ip.replace(/(^|:)0{1,3}/g, '$1');
	ip = ip.replace(/(:0)+$/, '::');
	ip = ip.replace(/(?:(?:^|:)0){2,}(?!.*(?:::|(?::0){3,}))/, ':');
	return ip;
}

function joinIPv6Addr(a) {
	var r, i, s;

	r = [];
	for (i = 0; i < a.length; ++i) {
		s = CompressIPv6Address(a[i]);
		if ((s) && (s != '')) r.push(s);
	}

	return r.join(' ');
}

function ZeroIPv6PrefixBits(ip, prefix_length) {
	var b, c, m, n;
	ip = ExpandIPv6Address(ip);
	ip = ip.replace(/:/g,'');
	n = Math.floor(prefix_length/4);
	m = 32 - Math.ceil(prefix_length/4);
	b = prefix_length % 4;
	if (b != 0)
		c = (parseInt(ip.charAt(n), 16) & (0xf << 4-b)).toString(16);
	else
		c = '';

	ip = ip.substring(0, n)+c+Array((m%4) + 1).join('0')+(m >= 4 ? '::' : '');
	ip = ip.replace(/([a-f0-9]{4})(?=[a-f0-9])/g,'$1:');
	ip = ip.replace(/(^|:)0{1,3}/g, '$1');
	return ip;
}
/*
function ntoav6(ip) {
	var output = '';
	if (typeof(ip) == 'number')
		ip = BigInt(ip);
	for (var i = BigInt(7); i >= BigInt(0); --i) {
		output += ((ip >> (i * BigInt(16))) & BigInt(65535)).toString(16).padStart(2, '0');
		if (i > BigInt(0))
			output += ':';
	}
	return output;
}

function atonv6(ip) {
	return BigInt('0x'+ip.replaceAll(':', ''));
}
*/
function ipv6ton(ip) {
	var o, x, i;

	ip = ExpandIPv6Address(ip);
	if (!ip) return 0;

	o = ip.split(':');
	x = '';
	for (i = 0; i < 8; ++i) x += (('0x'+o[i]) * 1).hex(4);
	return parseInt(x, 16);
}

function _v_ipv6_addr(e, ip, ipt, quiet) {
	var oip;
	var a, b;

	oip = ip;

	/* ip range */
	if ((ipt) && ip.match(/^(.*)-(.*)$/)) {
		a = RegExp.$1;
		b = RegExp.$2;
		a = CompressIPv6Address(a);
		b = CompressIPv6Address(b);
		if ((a == null) || (b == null)) {
			ferror.set(e, oip+' - invalid IPv6 address range', quiet);
			return null;
		}
		ferror.clear(e);

		if (ipv6ton(a) > ipv6ton(b)) return b+'-'+a;
		return a + '-' + b;
	}

	/* mask matches */
	if ((ipt) && ip.match(/^([A-Fa-f0-9:]+)\/(\d+)$/)) {
		a = RegExp.$1;
		b = parseInt(RegExp.$2, 10);
		a = ExpandIPv6Address(a);
		if ((a == null) || (b == null)) {
			ferror.set(e, oip+' - invalid IPv6 address', quiet);
			return null;
		}
		if (b < 0 || b > 128) {
			ferror.set(e, oip+' - invalid CIDR notation on IPv6 address', quiet);
			return null;
		}
		ferror.clear(e);

		ip = ZeroIPv6PrefixBits(a, b);
		return ip+'/'+b.toString(10);
	}

	if ((ipt) && ip.match(/^([A-Fa-f0-9:]+)\/([A-Fa-f0-9:]+)$/)) {
		a = RegExp.$1;
		b = RegExp.$2;
		a = CompressIPv6Address(a);
		b = CompressIPv6Address(b);
		if ((a == null) || (b == null)) {
			ferror.set(e, oip+' - invalid IPv6 address with mask', quiet);
			return null;
		}
		ferror.clear(e);

		return ip;
	}

	ip = CompressIPv6Address(oip);
	if (!ip) {
		ferror.set(e, oip+' - invalid IPv6 address', quiet);
		return null;
	}

	ferror.clear(e);
	return ip;
}

function v_ipv6_addr(e, quiet) {
	if ((e = E(e)) == null) return 0;

	ip = _v_ipv6_addr(e, e.value, false, quiet);
	if (ip) e.value = ip;
	return (ip != null);
}
/* IPV6-END */

function fixPort(p, def) {
	if (def == null) def = -1;
	if (p == null) return def;
	p *= 1;
	if ((isNaN(p) || (p < 1) || (p > 65535) || ((''+p).indexOf('.') != -1))) return def;
	return p;
}

function _v_portrange(e, quiet, v) {
	if (v.match(/^(.*)[-:](.*)$/)) {
		var x = RegExp.$1;
		var y = RegExp.$2;

		x = fixPort(x, -1);
		y = fixPort(y, -1);
		if ((x == -1) || (y == -1)) {
			ferror.set(e, 'Invalid port range: '+v, quiet);
			return null;
		}
		if (x > y) {
			v = x;
			x = y;
			y = v;
		}
		ferror.clear(e);
		if (x == y) return x;
		return x + '-' + y;
	}

	v = fixPort(v, -1);
	if (v == -1) {
		ferror.set(e, 'Invalid port', quiet);
		return null;
	}

	ferror.clear(e);
	return v;
}

function v_portrange(e, quiet) {
	var v;

	if ((e = E(e)) == null) return 0;
	v = _v_portrange(e, quiet, e.value);
	if (v == null) return 0;
	e.value = v;
	return 1;
}

function v_iptport(e, quiet) {
	var a, i, v, q;

	if ((e = E(e)) == null) return 0;

	a = e.value.split(/[,\.]/);

	if (a.length == 0) {
		ferror.set(e, 'Expecting a list of ports or port range', quiet);
		return 0;
	}
	if (a.length > 10) {
		ferror.set(e, 'Only 10 ports/range sets are allowed', quiet);
		return 0;
	}

	q = [];
	for (i = 0; i < a.length; ++i) {
		v = _v_portrange(e, quiet, a[i]);
		if (v == null) return 0;
		q.push(v);
	}

	e.value = q.join(',');
	ferror.clear(e);
	return 1;
}

function _v_netmask(mask) {
	var v = aton(mask) ^ 0xFFFFFFFF;
	return (((v + 1) & v) == 0);
}

function v_netmask(e, quiet) {
	var n, b;

	if ((e = E(e)) == null) return 0;
	n = fixIP(e.value);
	if (n) {
		if (_v_netmask(n)) {
			e.value = n;
			ferror.clear(e);
			return 1;
		}
	}
	else if (e.value.match(/^\s*\/\s*(\d+)\s*$/)) {
		b = RegExp.$1 * 1;
		if ((b >= 1) && (b <= 32)) {
			if (b == 32)
				n = 0xFFFFFFFF;	/* js quirk */
			else
				n = (0xFFFFFFFF >>> b) ^ 0xFFFFFFFF;

			e.value = (n >>> 24)+'.'+((n >>> 16) & 0xFF)+'.'+((n >>> 8) & 0xFF)+'.'+(n & 0xFF);
			ferror.clear(e);
			return 1;
		}
	}
	ferror.set(e, 'Invalid netmask', quiet);
	return 0;
}

function fixMAC(mac) {
	var t, i;

	mac = mac.replace(/\s+/g, '').toUpperCase();
	if (mac.length == 0) {
		mac = [0,0,0,0,0,0];
	}
	else if (mac.length == 12) {
		mac = mac.match(/../g);
	}
	else {
		mac = mac.split(/[:\-]/);
		if (mac.length != 6) return null;
	}
	for (i = 0; i < 6; ++i) {
		t = '' + mac[i];
		if (t.search(/^[0-9A-F]+$/) == -1) return null;
		if ((t = parseInt(t, 16)) > 255) return null;
		mac[i] = t.hex(2);
	}
	return mac.join(':');
}

function v_mac(e, quiet) {
	var mac;

	if ((e = E(e)) == null) return 0;
	mac = fixMAC(e.value);
	if ((!mac) || (isMAC0(mac))) {
		ferror.set(e, 'Invalid MAC address', quiet);
		return 0;
	}
	e.value = mac;
	ferror.clear(e);
	return 1;
}

function v_macz(e, quiet) {
	var mac;

	if ((e = E(e)) == null) return 0;
	mac = fixMAC(e.value);
	if (!mac) {
		ferror.set(e, 'Invalid MAC address', quiet);
		return false;
	}
	e.value = mac;
	ferror.clear(e);
	return true;
}

function v_length(e, quiet, min, max) {
	var s, n;

	if ((e = E(e)) == null) return 0;
	s = e.value.trim();
	n = s.length;
	if (min == undefined) min = 1;
	if (n < min) {
		ferror.set(e, 'Invalid length. Please enter at least '+min+' character'+(min == 1 ? '' : 's'), quiet);
		return 0;
	}
	max = max || e.maxlength;
	if (n > max) {
		ferror.set(e, 'Invalid length. Please reduce the length to '+max+' characters or less', quiet);
		return 0;
	}
	e.value = s;
	ferror.clear(e);
	return 1;
}

function _v_iptaddr(e, quiet, multi, ipv4, ipv6) {
	var v, t, i;

	if ((e = E(e)) == null) return 0;
	v = e.value.split(',');
	if (multi) {
		if (v.length > multi) {
			ferror.set(e, 'Too many addresses', quiet);
			return 0;
		}
	}
	else {
		if (v.length > 1) {
			ferror.set(e, 'Invalid domain name or IP address', quiet);
			return 0;
		}
	}

	for (i = 0; i < v.length; ++i) {
		if ((t = _v_domain(e, v[i], 1)) == null) {
/* IPV6-BEGIN */
			if ((!ipv6) && (!ipv4)) {
				if (!quiet) ferror.show(e);
				return 0;
			}
			if ((!ipv6) || ((t = _v_ipv6_addr(e, v[i], 1, 1)) == null)) {
/* IPV6-END */
				if (!ipv4) {
					if (!quiet) ferror.show(e);
					return 0;
				}
				if ((t = _v_iptip(e, v[i], 1)) == null) {
					ferror.set(e, e._error_msg+', or invalid domain name', quiet);
					return 0;
				}
/* IPV6-BEGIN */
			}
/* IPV6-END */
		}
		v[i] = t;
	}

	e.value = v.join(', ');
	ferror.clear(e);
	return 1;
}

function v_iptaddr(e, quiet, multi) {
	return _v_iptaddr(e, quiet, multi, 1, 0);
}

function _v_hostname(e, h, quiet, required, multi, delim, cidr) {
	var s;
	var v, i;
	var re;

	v = (typeof(delim) == 'undefined') ? h.split(/\s+/) : h.split(delim);
	if (multi) {
		if (v.length > multi) {
			ferror.set(e, 'Too many hostnames', quiet);
			return null;
		}
	}
	else {
		if (v.length > 1) {
			ferror.set(e, 'Invalid hostname', quiet);
			return null;
		}
	}

	re = /^[a-zA-Z0-9](([a-zA-Z0-9\-]{0,61})[a-zA-Z0-9]){0,1}$/;

	for (i = 0; i < v.length; ++i) {
		s = v[i].replace(/_+/g, '-').replace(/ - /g, '-').replace(/\s+/g, '-');
		if (s.length > 0) {
			if (cidr && i == v.length-1)
				re = /^[a-zA-Z0-9](([a-zA-Z0-9\-]{0,61})[a-zA-Z0-9]){0,1}(\/\d{1,3})?$/;

			if (s.search(re) == -1) {
				ferror.set(e, 'Invalid hostname. Only "A-Z 0-9" and "-" in the middle are allowed (up to 63 characters)', quiet);
				return null;
			}
		} else if (required) {
			ferror.set(e, 'Invalid hostname', quiet);
			return null;
		}
		v[i] = s;
	}
	ferror.clear(e);
	return v.join((typeof(delim) == 'undefined') ? ' ' : delim);
}

function v_hostname(e, quiet, multi, delim) {
	var v;

	if ((e = E(e)) == null) return 0;

	v = _v_hostname(e, e.value, quiet, 0, multi, delim, false);

	if (v == null) return 0;

	e.value = v;
	return 1;
}

function v_nodelim(e, quiet, name, checklist) {
	if ((e = E(e)) == null) return 0;

	e.value = e.value.trim();
	if (e.value.indexOf('<') != -1 || (checklist && e.value.indexOf('>') != -1)) {
		ferror.set(e, 'Invalid '+name+': "<" '+(checklist ? 'or ">" are' : 'is')+' not allowed', quiet);
		return 0;
	}
	ferror.clear(e);
	return 1;
}

function v_path(e, quiet, required) {
	if ((e = E(e)) == null) return 0;
	if (required && !v_length(e, quiet, 1)) return 0;

	if (!required && e.value.trim().length == 0) {
		ferror.clear(e);
		return 1;
	}
	if (e.value.substr(0, 1) != '/') {
		ferror.set(e, 'Please start at the / root directory', quiet);
		return 0;
	}
	ferror.clear(e);
	return 1;
}

function isMAC0(mac) {
	return (mac == mac_null);
}

// -----------------------------------------------------------------------------

function cmpIP(a, b) {
	if ((a = fixIP(a)) == null) a = '255.255.255.255';
	if ((b = fixIP(b)) == null) b = '255.255.255.255';
	return aton(a) - aton(b);
}

function cmpText(a, b) {
	if (a == '') a = '\xff';
	if (b == '') b = '\xff';
	return (a < b) ? -1 : ((a > b) ? 1 : 0);
}

function cmpInt(a, b) {
	a = parseInt(a, 10);
	b = parseInt(b, 10);
	return ((isNaN(a)) ? -0x7FFFFFFF : a) - ((isNaN(b)) ? -0x7FFFFFFF : b);
}

function cmpFloat(a, b) {
	a = parseFloat(a);
	b = parseFloat(b);
	return ((isNaN(a)) ? -Number.MAX_VALUE : a) - ((isNaN(b)) ? -Number.MAX_VALUE : b);
}

function cmpDate(a, b) {
	return b.getTime() - a.getTime();
}

// -----------------------------------------------------------------------------

// ---- todo: cleanup this mess

function TGO(e) {
	return elem.parentElem(e, 'TABLE').gridObj;
}

function tgHideIcons() {
	var e;
	while ((e = E('tg-row-panel')) != null) e.parentNode.removeChild(e);
}

// ---- options = sort, move, delete
function TomatoGrid(tb, options, maxAdd, editorFields) {
	this.init(tb, options, maxAdd, editorFields);
	return this;
}

TomatoGrid.prototype = {
	init: function(tb, options, maxAdd, editorFields) {
		if (tb) {
			this.tb = E(tb);
			this.tb.gridObj = this;

			var att_c = this.tb.getAttribute('class');
			var att_s = this.tb.getAttribute('style');
			var table = document.createElement('table');
			if (att_c) table.setAttribute('class', att_c);
			if (att_s) table.setAttribute('style', att_s);
			this.tb.appendChild(table);
			this.tb = E(table);
			this.tb.gridObj = this;
		}
		else
			this.tb = null;

		if (!options) options = '';
		this.header = null;
		this.footer = null;
		this.editor = null;
		this.canSort = options.indexOf('sort') != -1;
		this.canMove = options.indexOf('move') != -1;
		this.maxAdd = maxAdd || 500;
		this.canEdit = (editorFields != null);
		this.canDelete = this.canEdit || (options.indexOf('delete') != -1);
		this.editorFields = editorFields;
		this.sortColumn = -1;
		this.sortAscending = true;
	},

	_insert: function(at, cells, escCells) {
		var tr, td, c;
		var i, t;

		tr = this.tb.insertRow(at);
		for (i = 0; i < cells.length; ++i) {
			c = cells[i];
			if (typeof(c) == 'string') {
				td = tr.insertCell(i);
				td.className = 'co'+(i + 1);
				if (escCells)
					td.appendChild(document.createTextNode(c));
				else
					td.innerHTML = c;
			}
			else
				tr.appendChild(c);
		}
		return tr;
	},

	// ---- header

	headerClick: function(cell) {
		if (this.canSort) this.sort(cell.cellN);
	},

	headerSet: function(cells, escCells) {
		var e, i;

		elem.remove(this.header);
		this.header = e = this._insert(0, cells, escCells);
		e.className = 'header';

		for (i = 0; i < e.cells.length; ++i) {
			e.cells[i].cellN = i; /* cellIndex broken in Safari */
			e.cells[i].onclick = function() { return TGO(this).headerClick(this); };
		}
		return e;
	},

	// ---- footer

	footerClick: function(cell) {
	},

	footerSet: function(cells, escCells) {
		var e, i;

		elem.remove(this.footer);
		this.footer = e = this._insert(-1, cells, escCells);
		e.className = 'footer';
		for (i = 0; i < e.cells.length; ++i) {
			e.cells[i].cellN = i;
			e.cells[i].onclick = function() { TGO(this).footerClick(this) };
		}
		return e;
	},

	// ----

	rpUp: function(e) {
		var i;

		e = PR(e);
		TGO(e).moving = null;
		i = e.previousSibling;
		if (i == this.header) return;
		e.parentNode.removeChild(e);
		i.parentNode.insertBefore(e, i);

		this.recolor();
		this.rpHide();
	},

	rpDn: function(e) {
		var i;

		e = PR(e);
		TGO(e).moving = null;
		i = e.nextSibling;
		if (i == this.footer) return;
		e.parentNode.removeChild(e);
		i.parentNode.insertBefore(e, i.nextSibling);

		this.recolor();
		this.rpHide();
	},

	rpMo: function(img, e) {
		var me;

		e = PR(e);
		me = TGO(e);
		if (me.moving == e) {
			me.moving = null;
			this.rpHide();
			return;
		}
		me.moving = e;
		img.style.border = "1px dotted red";
	},

	rpDel: function(e) {
		e = PR(e);
		TGO(e).moving = null;
		e.parentNode.removeChild(e);
		this.recolor();
		this.rpHide();
	},

	rpMouIn: function(evt) {
		var e, x, ofs, me, s, n;

		if ((evt = checkEvent(evt)) == null) return;

		me = TGO(evt.target);
		if (me.isEditing()) return;
		if (me.moving) return;

		me.rpHide();
		e = document.createElement('div');
		e.tgo = me;
		e.ref = evt.target;
		e.setAttribute('id', 'tg-row-panel');

		n = 0;
		s = '';
		if (me.canMove) {
			s = '<img src="rpu.gif" onclick="this.parentNode.tgo.rpUp(this.parentNode.ref)" title="Move Up"><img src="rpd.gif" onclick="this.parentNode.tgo.rpDn(this.parentNode.ref)" title="Move Down"><img src="rpm.gif" onclick="this.parentNode.tgo.rpMo(this,this.parentNode.ref)" title="Move">';
			n += 3;
		}
		if (me.canDelete) {
			s += '<img src="rpx.gif" onclick="this.parentNode.tgo.rpDel(this.parentNode.ref)" title="Delete">';
			++n;
		}
		x = PR(evt.target);
		x = x.cells[x.cells.length - 1];
		ofs = elem.getOffset(x);
		if (ofs['x'] == 0 && ofs['y'] == 0) {
			x = PR(evt.target);
			x = x.cells[x.cells.length - 3];
			ofs = elem.getOffset(x);
		}
		n *= 18;
		e.style.left = (ofs.x + x.offsetWidth - n)+'px';
		e.style.top = ofs.y+'px';
		e.style.width = n+'px';
		e.innerHTML = s;

		document.body.appendChild(e);
	},

	rpHide: tgHideIcons,

	// ----

	onClick: function(cell) {
		if (this.canEdit) {
			if (this.moving) {
				var p = this.moving.parentNode;
				var q = PR(cell);
				if (this.moving != q) {
					var v = this.moving.rowIndex > q.rowIndex;
					p.removeChild(this.moving);
					if (v)
						p.insertBefore(this.moving, q);
					else
						p.insertBefore(this.moving, q.nextSibling);

					this.recolor();
				}
				this.moving = null;
				this.rpHide();
				return;
			}
			this.edit(cell);
		}
	},

	insert: function(at, data, cells, escCells) {
		var e, i;

		if ((this.footer) && (at == -1)) at = this.footer.rowIndex;
		e = this._insert(at, cells, escCells);
		e.className = (e.rowIndex & 1) ? 'even' : 'odd';

		for (i = 0; i < e.cells.length; ++i) {
			e.cells[i].onclick = function() { return TGO(this).onClick(this); };
		}

		e._data = data;
		e.getRowData = function() { return this._data; }
		e.setRowData = function(data) { this._data = data; }

		if ((this.canMove) || (this.canEdit) || (this.canDelete)) {
			e.onmouseover = this.rpMouIn;
//			e.onmouseout = this.rpMouOut;
			if (this.canEdit) e.title = 'Click to edit';
		}

		return e;
	},

	// ----

	insertData: function(at, data) {
		return this.insert(at, data, this.dataToView(data), false);
	},

	dataToView: function(data) {
		var v = [];
		for (var i = 0; i < data.length; ++i) {
			var s = escapeHTML('' + data[i]);
			if (this.editorFields && this.editorFields.length > i) {
				var ef = this.editorFields[i].multi;
				if (!ef) ef = [this.editorFields[i]];
				var f = (ef && ef.length > 0 ? ef[0] : null);
				if (f && f.type == 'password') {
					if ((!f.peekaboo) || (get_config('web_pb', '1') != '0'))
						s = s.replace(/./g, '&#x25CF;');
				}
			}
			v.push(s);
		}
		return v;
	},

	dataToFieldValues: function(data) {
		return data;
	},

	fieldValuesToData: function(row) {
		var e, i, data;

		data = [];
		e = fields.getAll(row);
		for (i = 0; i < e.length; ++i) data.push(e[i].value);
		return data;
	},

	// ----

	edit: function(cell) {
		var sr, er, e, c;

		if (this.isEditing()) return;

		sr = PR(cell);
		sr.style.display = 'none';
		elem.removeClass(sr, 'hover');
		this.source = sr;

		er = this.createEditor('edit', sr.rowIndex, sr);
		er.className = 'editor';
		this.editor = er;

		c = er.cells[cell.cellIndex || 0];
		e = c.getElementsByTagName('input');
		if ((e) && (e.length > 0)) {
			try { /* IE quirk */
				e[0].focus();
			}
			catch (ex) {
			}
		}

		this.controls = this.createControls('edit', sr.rowIndex);
		this.disableNewEditor(true);
		this.rpHide();
		this.verifyFields(this.editor, true);
	},

	createEditor: function(which, rowIndex, source) {
		var values;

		if (which == 'edit') values = this.dataToFieldValues(source.getRowData());

		var row = this.tb.insertRow(rowIndex);
		row.className = 'editor';

		var common = ' onkeypress="return TGO(this).onKey(\''+which+'\', event)" onchange="TGO(this).onChange(\''+which+'\', this)"';

		var vi = 0;
		for (var i = 0; i < this.editorFields.length; ++i) {
			var s = '';
			var ef = this.editorFields[i].multi;
			if (!ef) ef = [this.editorFields[i]];

			for (var j = 0; j < ef.length; ++j) {
				var f = ef[j];

				if (f.prefix) s += f.prefix;
				var attrib = ' class="fi'+(vi + 1)+'" '+(f.attrib || '');
				var id = (this.tb.parentElement.id ? ('_'+this.tb.parentElement.id+'_'+(vi + 1)) : null);
				if (id) attrib += ' id="'+id+'"';
				switch (f.type) {
					case 'password':
						if (f.peekaboo) {
							switch (get_config('web_pb', '1')) {
								case '0':
									f.type = 'text';
								case '2':
									f.peekaboo = 0;
								break;
							}
						}
						attrib += ' autocomplete="off"';
						if (f.peekaboo && id) attrib += ' onfocus="peekaboo(\''+id+'\',1)"';
						/* drop */
					case 'text':
						s += '<input type="'+f.type+'" maxlength='+f.maxlen+common+attrib;
						if (which == 'edit')
							s += ' value="'+escapeHTML(''+values[vi])+'">';
						else
							s += '>';
					break;
						case 'display':
							s += '<span'+attrib+'>';
							if (which == 'edit')
								s += escapeHTML(''+values[vi]);
							else if (typeof f.value != 'undefined')
								s += escapeHTML(''+f.value);
							s += '</span>';
						break;
					case 'clear':
						s += '';
					break;
					case 'select':
						s += '<select'+common+attrib+'>';
						for (var k = 0; k < f.options.length; ++k) {
							var a = f.options[k];
							if (which == 'edit')
								s += '<option value="'+a[0]+'"'+((a[0] == values[vi]) ? ' selected="selected">' : '>')+a[1]+'</option>';
							else
								s += '<option value="'+a[0]+'">'+a[1]+'</option>';
						}
						s += '</select>';
					break;
					case 'checkbox':
						s += '<input type="checkbox"'+common+attrib;
						if ((which == 'edit') && (values[vi])) s += ' checked="checked"';
						s += '>';
					break;
					case 'textarea':
						if (which == 'edit') E(f.proxy).value = values[vi];
					break;
					default:
						s += f.custom.replace(/\$which\$/g, which);
				}
				if (f.suffix) s += f.suffix;

				++vi;
			}
			if (this.editorFields[i].type != 'textarea') {
				var c = row.insertCell(i);
				c.innerHTML = s;
				if (this.editorFields[i].vtop) c.style = 'vertical-align:top';
			}
		}

		return row;
	},

	createControls: function(which, rowIndex) {
		var r, c;

		r = this.tb.insertRow(rowIndex);
		r.className = 'controls';

		c = r.insertCell(0);
		c.colSpan = this.header.cells.length;
		if (which == 'edit')
			c.innerHTML = '<input type=button value="Delete" onclick="TGO(this).onDelete()"> &nbsp; <input type=button value="OK" onclick="TGO(this).onOK()"> <input type=button value="Cancel" onclick="TGO(this).onCancel()">';
		else
			c.innerHTML = '<input type=button value="Add" onclick="TGO(this).onAdd()">';

		return r;
	},

	removeEditor: function() {
		if (this.editor) {
			elem.remove(this.editor);
			this.editor = null;
		}
		if (this.controls) {
			elem.remove(this.controls);
			this.controls = null;
		}
	},

	showSource: function() {
		if (this.source) {
			this.source.style.display = '';
			this.source = null;
		}
	},

	onChange: function(which, cell) {
		return this.verifyFields((which == 'new') ? this.newEditor : this.editor, true);
	},

	onKey: function(which, ev) {
		switch (ev.keyCode) {
			case 27:
				if (which == 'edit') this.onCancel();
				return false;
			case 13:
				if (((ev.srcElement) && (ev.srcElement.tagName == 'SELECT')) || ((ev.target) && (ev.target.tagName == 'SELECT'))) return true;
				if (which == 'edit')
					this.onOK();
				else
					this.onAdd();

				return false;
		}
		return true;
	},

	onDelete: function() {
		this.removeEditor();
		elem.remove(this.source);
		this.source = null;
		this.disableNewEditor(false);
		this.clearTextarea();
	},

	onCancel: function() {
		this.removeEditor();
		this.showSource();
		this.disableNewEditor(false);
		this.clearTextarea();
	},

	onOK: function() {
		var i, data, view;

		if (!this.verifyFields(this.editor, false)) return;

		data = this.fieldValuesToData(this.editor);
		view = this.dataToView(data);

		this.source.setRowData(data);
		for (i = 0; i < this.source.cells.length; ++i) {
			this.source.cells[i].innerHTML = view[i];
		}

		this.removeEditor();
		this.showSource();
		this.disableNewEditor(false);
		this.clearTextarea();
	},

	onAdd: function() {
		var data;

		this.moving = null;
		this.rpHide();

		if (!this.verifyFields(this.newEditor, false)) return;

		data = this.fieldValuesToData(this.newEditor);
		this.insertData(-1, data);

		this.disableNewEditor(false);
		this.resetNewEditor();
	},

	clearTextarea: function() {
		for (var i = 0; i < this.editorFields.length; ++i) {
			if (this.editorFields[i].type == 'textarea') {
				E(this.editorFields[i].proxy).value = '';
				ferror.clear(E(this.editorFields[i].proxy));
			}
		}
	},

	verifyFields: function(row, quiet) {
		return true;
	},

	showNewEditor: function() {
		var r;

		r = this.createEditor('new', -1, null);
		this.footer = this.newEditor = r;

		r = this.createControls('new', -1);
		this.newControls = r;

		this.disableNewEditor(false);
	},

	disableNewEditor: function(disable) {
		if (this.getDataCount() >= this.maxAdd) disable = true;
		if (this.newEditor) fields.disableAll(this.newEditor, disable);
		if (this.newControls) fields.disableAll(this.newControls, disable);
	},

	resetNewEditor: function() {
		var i, e;

		e = fields.getAll(this.newEditor);
		ferror.clearAll(e);
		for (i = 0; i < e.length; ++i) {
			var f = e[i];
			if (f.selectedIndex)
				f.selectedIndex = 0;
			else
				f.value = '';
		}
		try { if (e.length) e[0].focus(); } catch (er) { }
	},

	getDataCount: function() {
		var n;
		n = this.tb.rows.length;
		if (this.footer) n = this.footer.rowIndex;
		if (this.header) n -= this.header.rowIndex + 1;
		return n;
	},

	sortCompare: function(a, b) {
		var obj = TGO(a);
		var col = obj.sortColumn;
		var r = cmpText(a.cells[col].innerHTML, b.cells[col].innerHTML);
		return obj.sortAscending ? r : -r;
	},

	sort: function(column) {
		if (this.editor) return;
		if (this.sortColumn >= 0) elem.removeClass(this.header.cells[this.sortColumn], 'sortasc', 'sortdes');

		if (column == this.sortColumn)
			this.sortAscending = !this.sortAscending;
		else {
			this.sortAscending = true;
			this.sortColumn = column;
		}
		elem.addClass(this.header.cells[column], this.sortAscending ? 'sortasc' : 'sortdes');

		this.resort();
	},

	resort: function() {
		if ((this.sortColumn < 0) || (this.getDataCount() == 0) || (this.editor)) return;

		var p = this.header.parentNode;
		var a = [];
		var i, j, max, e, p;
		var top;

		this.moving = null;

		top = this.header ? this.header.rowIndex + 1 : 0;
		max = this.footer ? this.footer.rowIndex : this.tb.rows.length;
		for (i = top; i < max; ++i) a.push(p.rows[i]);
		a.sort(THIS(this, this.sortCompare));
		this.removeAllData();
		j = top;
		for (i = 0; i < a.length; ++i) {
			e = p.insertBefore(a[i], this.footer);
			e.className = (j & 1) ? 'even' : 'odd';
			++j;
		}
	},

	recolor: function() {
		 var i, e, o;

		 i = this.header ? this.header.rowIndex + 1 : 0;
		 e = this.footer ? this.footer.rowIndex : this.tb.rows.length;
		 for (; i < e; ++i) {
			 o = this.tb.rows[i];
			 o.className = (o.rowIndex & 1) ? 'even' : 'odd';
		 }
	},

	removeAllData: function() {
		var i, count;

		i = this.header ? this.header.rowIndex + 1 : 0;
		count = (this.footer ? this.footer.rowIndex : this.tb.rows.length) - i;
		while (count-- > 0) elem.remove(this.tb.rows[i]);
	},

	getAllData: function() {
		var i, max, data, r;

		data = [];
		max = this.footer ? this.footer.rowIndex : this.tb.rows.length;
		for (i = this.header ? this.header.rowIndex + 1 : 0; i < max; ++i) {
			r = this.tb.rows[i];
			if ((r.style.display != 'none') && (r._data)) data.push(r._data);
		}
		return data;
	},

	isEditing: function() {
		return (this.editor != null);
	}
}


// -----------------------------------------------------------------------------


function xmlHttpObj() {
	var ob;
	try {
		ob = new XMLHttpRequest();
		if (ob) return ob;
	}
	catch (ex) { }
	try {
		ob = new ActiveXObject('Microsoft.XMLHTTP');
		if (ob) return ob;
	}
	catch (ex) { }
	return null;
}

var _useAjax = -1;
var _holdAjax = null;

function useAjax() {
	if (_useAjax == -1) _useAjax = ((_holdAjax = xmlHttpObj()) != null);
	return _useAjax;
}

/* httpd sends JavaScript literals. Decode them into private data before
 * publishing any results, including the indexed MultiWAN QoS arrays */
function invalidReply() {
	throw new Error('Invalid router response');
}

function decodeString(s) {
	return s.replace(/\\(?:x([\da-fA-F]{2})|u([\da-fA-F]{4}))|['\\\r\n]/g, function(match, x, u) {
		if (!x && !u) invalidReply();
		return String.fromCharCode(parseInt(x || u, 16));
	});
}

function decodeText(text, name, limit) {
	if (limit && text.length > limit * 6 + 256) invalidReply();
	var m = /^\s*(\w+)\s*=\s*'([\s\S]*)';\s*$/.exec(text);
	if (!m || m[1] != (name || 'cmdresult')) invalidReply();
	var value = decodeString(m[2]);
	if (limit && value.length > limit) invalidReply();
	return value;
}

/* Each required field starts with its expected type (array, string or object) */
function decodeData(text, required, optional) {
	var data = Object.create(null), token;
	var lexer = /\s+|\/\/[ \t]*(?=\r?\n|$)|'[^'\r\n]*'|0x[\da-fA-F]+|[+-]?\d+|parseInt\('\d+'\)|[a-zA-Z_]\w*|./g;

	function next() {
		var m, old = token;
		if (old === '') invalidReply();
		do {
			m = lexer.exec(text);
			if (!m) {
				token = '';
				break;
			}
			token = m[0];
			if (token == "'") invalidReply();
		} while (/^\s|^\/\//.test(token));
		return old;
	}

	function expect(s) {
		if (token != s) invalidReply();
		next();
	}

	function key() {
		var k = next();
		if (k.charAt(0) == "'") k = decodeString(k.slice(1, -1));
		else if (!/^[a-zA-Z_]\w*$/.test(k)) invalidReply();
		if (k == '__proto__' || k == 'constructor' || k == 'prototype') invalidReply();
		return k;
	}

	function value(depth) {
		if (depth > 12) invalidReply();
		var t = next();
		if (t.charAt(0) == "'") return decodeString(t.slice(1, -1));
		if (t == 'null') return null;
		if (/^parseInt\(/.test(t)) t = t.slice(10, -2);
		if (t == '[' || t == '{') {
			var array = t == '[', end = array ? ']' : '}', result = array ? [] : Object.create(null);
			while (token != end) {
				if (array) result.push(value(depth + 1));
				else {
					var k = key();
					expect(':');
					result[k] = value(depth + 1);
				}
				if (token != ',') break;
				next();
			}
			expect(end);
			return result;
		}
		if (!t || !isFinite(t)) invalidReply();
		return Number(t);
	}

	next();
	while (token) {
		if (token == 'var') next();
		var name = key(), target = data, field = name;
		if (!/^[a-zA-Z_]\w*$/.test(name)) invalidReply();
		if ((required+' ').indexOf(':'+name+' ') < 0 && !(optional && optional.test(name))) {
			/* asp_nvram() and isup.jsx also emit the build constants */
/* BCM53XX-BEGIN */
			if (name != 'B43_NEXT')
/* BCM53XX-END */
			if (required.indexOf('o:nvram') < 0 || !/^(MAX_BRIDGE_ID|MAX_VLAN_ID|MAXWAN_NUM|MAX_PORT_ID|OVPN_CLIENT_COUNT|OVPN_SERVER_COUNT|WG_INTERFACE_COUNT|xifs)$/.test(name)) invalidReply();
		}
		if (token == '.') {
			next();
			field = key();
			if (name != 'isup' && name != 'stats' && name != 'nvram') invalidReply();
			if (!(name in data)) data[name] = Object.create(null);
			target = data[name];
			if (!target || typeof target != 'object' || Object.getPrototypeOf(target) !== null) invalidReply();
		}
		else if (token == '[') {
			next();
			field = next();
			expect(']');
			target = data[name];
			if ((name != 'qrates_in' && name != 'qrates_out') || !Array.isArray(target) || !/^[1-9]\d?$/.test(field)) invalidReply();
		}
		expect('=');
		if (field in target) invalidReply();
		target[field] = value(0);
		expect(';');
	}
	required.split(' ').forEach(function(k) {
		var v = data[k.slice(2)];
		if (k[0] == 'a' && !Array.isArray(v)) invalidReply();
		if (k[0] == 's' && typeof v != 'string') invalidReply();
		if (k[0] == 'o' && (!v || typeof v != 'object' || Array.isArray(v))) invalidReply();
	});
	return data;
}

function decodeArray(text, name) {
	return decodeData(text, 'a:'+name)[name];
}

function XmlHttp() {
	if ((!useAjax()) || ((this.xob = xmlHttpObj()) == null)) return null;
	return this;
}

XmlHttp.prototype = {
	addId: function(vars) {
		if (vars)
			vars += '&';
		else
			vars = '';

		vars += '_http_id='+escapeCGI(nvram.http_id);
		return vars;
	},

	get: function(url, vars) {
		try {
			vars = this.addId(vars);
			url += '?' + vars;

			this.xob.onreadystatechange = THIS(this, this.onReadyStateChange);
			this.xob.open('GET', url, true);
			this.xob.send(null);
		}
		catch (ex) {
			this.onError(ex);
		}
	},

	post: function(url, vars) {
		try {
			vars = this.addId(vars);

			this.xob.onreadystatechange = THIS(this, this.onReadyStateChange);
			this.xob.open('POST', url, true);
			this.xob.send(vars);
		}
		catch (ex) {
			this.onError(ex);
		}
	},

	abort: function() {
		try {
			this.xob.onreadystatechange = function () { }
			this.xob.abort();
		}
		catch (ex) {
		}
	},

	onReadyStateChange: function() {
		try {
			if (typeof(E) == 'undefined') return; /* oddly late? testing for bug... */

			if (this.xob.readyState == 4) {
				if (this.xob.status == 200)
					this.onCompleted(this.xob.responseText, this.xob.responseXML);
				else
					this.onError(''+(this.xob.status || 'unknown'));
			}
		}
		catch (ex) {
			this.onError(ex);
		}
	},

	onCompleted: function(text, xml) { },
	onError: function(ex) { }
}


// -----------------------------------------------------------------------------


function TomatoTimer(func, ms) {
	this.tid = null;
	this.onTimer = func;
	if (ms) this.start(ms);
	return this;
}

TomatoTimer.prototype = {
	start: function(ms) {
		this.stop();
		this.tid = setTimeout(THIS(this, this._onTimer), ms);
	},
	stop: function() {
		if (this.tid) {
			clearTimeout(this.tid);
			this.tid = null;
		}
	},

	isRunning: function() {
		return (this.tid != null);
	},

	_onTimer: function() {
		this.tid = null;
		this.onTimer();
	},

	onTimer: function() {
	}
}


// -----------------------------------------------------------------------------


function TomatoRefresh(actionURL, postData, refreshTime, cookieTag, dontuseButton) {
	this.setup(actionURL, postData, refreshTime, cookieTag, dontuseButton);
	this.timer = new TomatoTimer(THIS(this, this.start));
}

TomatoRefresh.prototype = {
	running: 0,

	setup: function(actionURL, postData, refreshTime, cookieTag, dontuseButton) {
		var e, v;

		this.actionURL = actionURL;
		this.postData = postData;
		this.refreshTime = refreshTime * 1000;
		this.cookieTag = cookieTag;
		this.dontuseButton = dontuseButton;
	},

	start: function() {
		var e;

		if ((e = E('refresh-time')) != null) {
			if (this.cookieTag)
				cookie.set(this.cookieTag, e.value);

			if (this.dontuseButton != 1)
				this.refreshTime = e.value * 1000;
		}

		this.updateUI('start');

		if ((e = E('refresh-button')) != null) {
			if (e.value == 'Refresh')
				this.once = 1;
		}

		e = undefined;

		this.running = 1;
		if ((this.http = new XmlHttp()) == null) {
			reloadPage();
			return;
		}

		this.http.parent = this;

		this.http.onCompleted = function(text, xml) {
			var p = this.parent;

			if (p.cookieTag)
				cookie.unset(p.cookieTag + '-error');
			if (!p.running) {
				p.stop();
				return;
			}

			p.refresh(text);

			if ((p.refreshTime > 0) && (!p.once)) {
				p.updateUI('wait');
				p.timer.start(Math.round(p.refreshTime));
			}
			else
				p.stop();

			p.errors = 0;
		}

		this.http.onError = function(ex) {
			var p = this.parent;
			if ((!p) || (!p.running))
				return;

			p.timer.stop();

			if (++p.errors <= 3) {
				p.updateUI('wait');
				p.timer.start(3000);
				return;
			}

			if (p.cookieTag) {
				var e = cookie.get(p.cookieTag + '-error') * 1;
				if (isNaN(e))
					e = 0;
				else
					++e;

				cookie.unset(p.cookieTag);
				cookie.set(p.cookieTag + '-error', e, 1);
				if (e >= 3) {
					alert('XMLHTTP: ' + ex);
					return;
				}
			}

			setTimeout(reloadPage, 2000);
		}

		this.errors = 0;
		this.http.post(this.actionURL, this.postData);
	},

	stop: function() {
		if (this.cookieTag)
			cookie.set(this.cookieTag, -(this.refreshTime / 1000));

		this.running = 0;
		this.updateUI('stop');
		this.timer.stop();
		this.http = null;
		this.once = undefined;
	},

	toggle: function(delay) {
		if (this.running)
			this.stop();
		else
			this.start(delay);
	},

	updateUI: function(mode) {
		var e, b;

		if (typeof(E) == 'undefined') /* for a bizzare bug... */
			return;

		if (this.dontuseButton != 1) {
			b = (mode != 'stop') && (this.refreshTime > 0);

			if ((e = E('refresh-button')) != null) {
				e.value = b ? 'Stop' : 'Refresh';
				((mode == 'start') && (!b) ? e.setAttribute('disabled', 'disabled') : e.removeAttribute('disabled'));
			}

			if ((e = E('refresh-time')) != null)
				((!b) ? e.removeAttribute('disabled') : e.setAttribute('disabled', 'disabled'));
			if ((e = E('refresh-spinner')) != null)
				e.style.display = (b ? 'inline-block' : 'none');
		}
	},

	initPage: function(delay, refresh) {
		var e, v;

		e = E('refresh-time');
		if (((this.cookieTag) && (e != null)) && ((v = cookie.get(this.cookieTag)) != null) && (!isNaN(v *= 1))) {
			e.value = Math.abs(v);
			if (v > 0)
				v = v * 1000;
		}
		else if (refresh) {
			v = refresh * 1000;
			if ((e != null) && (this.dontuseButton != 1))
				e.value = refresh;
		}
		else
			v = 0;

		if (delay < 0) {
			v = -delay;
			this.once = 1;
		}

		if (v > 0) {
			this.running = 1;
			this.refreshTime = v;
			this.timer.start(delay);
			this.updateUI('wait');
		}
	}
}

function genStdTimeList(id, zero, min) {
	var b = [];
	var t = [1,2,3,4,5,6,7,8,9,10,12,15,20,30,60,2*60,3*60,4*60,5*60];
	var i, v;

	if (min >= 0) {
		b.push('<select id="'+id+'"><option value="0">' + zero);
		for (i = 0; i < t.length; ++i) {
			v = t[i];
			if (v < min) continue;
			b.push('<option value='+v+'>');
			if (v == 60)
				b.push('1 minute');
			else if (v > 60)
				b.push((v / 60)+' minutes');
			else if (v == 1)
				b.push(v +' second');
			else
				b.push(v +' seconds');
		}
		b.push('</select> ');
	}
	W(b.join(''));
}

function genStdRefresh(spin, min, exec) {
	W('<div style="text-align:right">');
	if (spin) W('<img src="spin.svg" id="refresh-spinner" alt=""> ');
	genStdTimeList('refresh-time', 'One off', min);
	W('<input type="button" value="Refresh" onclick="'+(exec ? exec : 'refreshClick()')+'" id="refresh-button"></div>');
}


// -----------------------------------------------------------------------------


function _tabCreate(tabs) {
	var buf = [];
	buf.push('<ul id="tabs">');
	for (var i = 0; i < arguments.length; ++i)
		buf.push('<li><a href="javascript:tabSelect(\''+arguments[i][0]+'\')" id="'+arguments[i][0]+'">'+arguments[i][1]+'</a>');
	buf.push('</ul><div id="tabs-bottom"></div>');
	return buf.join('');
}

function tabCreate(tabs) {
	W(_tabCreate.apply(this, arguments));
}

function tabHigh(id) {
	var a = E('tabs').getElementsByTagName('A');
	for (var i = 0; i < a.length; ++i) {
		if (id != a[i].id) elem.removeClass(a[i], 'active');
	}
	elem.addClass(id, 'active');
}

// -----------------------------------------------------------------------------

var cookie = {
/*
	The value 2147483647000 is ((2^31)-1)*1000, which is the number of
	milliseconds (minus 1 second) which correlates with the year 2038 counter
	rollover. This effectively makes the cookie never expire.
*/
	set: function(key, value, days) {
		document.cookie = 'tomato_'+encodeURIComponent(key)+'='+encodeURIComponent(value)+'; expires='+new Date(2147483647000).toUTCString()+'; path=/; SameSite=Lax';
	},
	get: function(key) {
		var r = ('; '+document.cookie+';').match('; tomato_'+encodeURIComponent(key)+'=(.*?);');
		return r ? decodeURIComponent(r[1]) : null;
	},
	unset: function(key) {
		document.cookie = 'tomato_'+encodeURIComponent(key)+'=; expires='+(new Date(1)).toUTCString()+'; path=/; SameSite=Lax';
	}
};

// -----------------------------------------------------------------------------

function checkEvent(evt) {
	if (typeof(evt) == 'undefined') {
		/* IE */
		evt = event;
		evt.target = evt.srcElement;
		evt.relatedTarget = evt.toElement;
	}
	return evt;
}

function W(s) {
	document.write(s);
}

function writeFooter() {
	W('<div id="footer"><span id="footer-msg"></span><input type="button" value="Save" id="save-button" onclick="save()"><input type="button" value="Cancel" id="cancel-button" onclick="reloadPage();"></div>');
}

function E(e) {
	return (typeof(e) == 'string') ? document.getElementById(e) : e;
}

function filePicker(id, name, accept, change) {
	var update = change || "E('"+id+"-name').textContent = fixFile(this.value) || 'No file chosen'";
	return '<input type="file" id="'+id+'" name="'+name+'" style="display:none"'+(accept ? ' accept="'+accept+'"' : '')+' onchange="'+update+'">'+
		'<input type="button" class="file-picker-button" value="Choose File" onclick="E(\''+id+'\').click()">'+
		(change ? '' : '<span class="file-picker-name" id="'+id+'-name">No file chosen</span>');
}

function PR(e) {
	return elem.parentElem(e, 'TR');
}

function THIS(obj, func) {
	return function() { return func.apply(obj, arguments); }
}

function UT(v) {
	return (typeof(v) == 'undefined') ? '' : ''+v;
}

function escapeText(s) {
	function esc(c) {
		return '&#'+c.charCodeAt(0)+';';
	}

	return s.replace(/[&"'<>]/g, esc).replace(/\n/g, '<br>').replace(/ /g, '&nbsp;');
}

function escapeHTML(s) {
	function esc(c) {
		return '&#'+c.charCodeAt(0)+';';
	}
	return s.replace(/[&"'<>\r\n]/g, esc);
}

function escapeCGI(s) {
	return encodeURIComponent(s);
}

function escapeD(s) {
	function esc(c) {
		return '%' + c.charCodeAt(0).hex(2);
	}
	return s.replace(/[<>|%]/g, esc);
}

function ellipsis(s, max) {
	return (s.length <= max) ? s : s.substr(0, max - 3)+'...';
}

function MIN(a, b) {
	return (a < b) ? a : b;
}

function MAX(a, b) {
	return (a > b) ? a : b;
}

function fixInt(n, min, max, def) {
	if (n === null) return def;
	n *= 1;
	if (isNaN(n)) return def;
	if (n < min) return min;
	if (n > max) return max;
	return n;
}

function comma(n) {
	n = '' + n;
	var p = n;
	while ((n = n.replace(/(\d+)(\d{3})/g, '$1,$2')) != p) p = n;
	return n;
}

function doScaleSize(n, sm) {
	if (isNaN(n *= 1)) return '-';
	if (n <= 9999) return '' + n + '<small> B</small>';
	var s = -1;
	do {
		n /= 1024;
		++s;
	} while ((n > 9999) && (s < 2));
	return comma(n.toFixed(2))+(sm ? '<small> ' : ' ')+(['KB', 'MB', 'GB'])[s]+(sm ? '</small>' : '');
}

function scaleSize(n) {
	return doScaleSize(n, 1);
}

function timeString(mins) {
	var h = Math.floor(mins / 60);
	if ((new Date(2000, 0, 1, 23, 0, 0, 0)).toLocaleString().indexOf('23') != -1)
		return h+':'+(mins % 60).pad(2);
	return ((h == 0) ? 12 : ((h > 12) ? h - 12 : h))+':'+(mins % 60).pad(2)+((h >= 12) ? ' PM' : ' AM');
}

function features(s) {
	var features = ['ses','brau','aoss','wham','hpamp','!nve','11n','1000et','11ac','11acwave2'];
	var i;

	for (i = features.length - 1; i >= 0; --i) {
		if (features[i] == s) return (parseInt(nvram.t_features) & (1 << i)) != 0;
	}
	return 0;
}

function get_config(name, def) {
	return ((typeof(nvram) != 'undefined') && (typeof(nvram[name]) != 'undefined')) ? nvram[name] : def;
}

function nothing() {
}

// -----------------------------------------------------------------------------

function getColor(classname) {
	var styleSheets = document.styleSheets;
	for (var i = 0; i < styleSheets.length; i++) {
		if (styleSheets[i].rules)
			var classes = styleSheets[i].rules;
		else {
			try {
				if (!styleSheets[i].cssRules)
					continue;
			}

			catch(e) {
				if (e.name == 'SecurityError')
					continue;
			}
			var classes = styleSheets[i].cssRules;
		}
		for (var x = 0; x < classes.length; x++) {
			if (classes[x].selectorText == classname)
				return classes[x].style.color;
		}
	}
}

function checkSVG() {
	var i, e, d, w;

	try {
		for (i = 2; i >= 0; --i) {
			e = E('svg'+i);
			d = e.getSVGDocument();

			if (d.defaultView)
				w = d.defaultView;
			else
				w = e.getWindow();

			if (!w.ready)
				break;

			switch (i) {
				case 0: {
					updateCD = w.updateSVG;
					break;
				}
				case 1: {
					updateBI = w.updateSVG;
					break;
				}
				case 2: {
					updateBO = w.updateSVG;
					break;
				}
			}
		}
	}
	catch (ex) {
	}

	if (i < 0) {
		svgReady = 1;
		updateCD(nfmarks, abc);
		updateBI(irates, abc);
		updateBO(orates, abc);
	}
	else if (--svgReady > -5)
		setTimeout(checkSVG, 500);
}

function _ethstates(port) {
	var fn, state1, state2;

	if (port == null) {
		fn = 'eth_off';
		state2 = 'NOSUPPORT';
	}
	else if (port == 'DOWN') {
		fn = 'eth_off';
		state2 = port.replace('DOWN','Unplugged');
	}
/* TOMATO64-BEGIN */
	else if (port == '10000FD') {
		fn = 'eth_10000_fd';
		state1 = port.replace('HD','Mbps Half');
		state2 = state1.replace('FD','Mbps Full');
	}
	else if (port == '10000HD') {
		fn = 'eth_10000_hd';
		state1 = port.replace('HD','Mbps Half');
		state2 = state1.replace('FD','Mbps Full');
	}
	else if (port == '5000FD') {
		fn = 'eth_5000_fd';
		state1 = port.replace('HD','Mbps Half');
		state2 = state1.replace('FD','Mbps Full');
	}
	else if (port == '5000HD') {
		fn = 'eth_2500_hd';
		state1 = port.replace('HD','Mbps Half');
		state2 = state1.replace('FD','Mbps Full');
	}
	else if (port == '2500FD') {
		fn = 'eth_2500_fd';
		state1 = port.replace('HD','Mbps Half');
		state2 = state1.replace('FD','Mbps Full');
	}
	else if (port == '2500HD') {
		fn = 'eth_2500_hd';
		state1 = port.replace('HD','Mbps Half');
		state2 = state1.replace('FD','Mbps Full');
	}
/* TOMATO64-END */
	else if (port == '1000FD') {
		fn = 'eth_1000_fd';
		state1 = port.replace('HD','Mbps Half');
		state2 = state1.replace('FD','Mbps Full');
	}
	else if (port == '1000HD') {
		fn = 'eth_1000_hd';
		state1 = port.replace('HD','Mbps Half');
		state2 = state1.replace('FD','Mbps Full');
	}
	else if (port == '100FD') {
		fn = 'eth_100_fd';
		state1 = port.replace('HD','Mbps Half');
		state2 = state1.replace('FD','Mbps Full');
	}
	else if (port == '100HD') {
		fn = 'eth_100_hd';
		state1 = port.replace('HD','Mbps Half');
		state2 = state1.replace('FD','Mbps Full');
	}
	else if (port == '10FD') {
		fn = 'eth_10_fd';
		state1 = port.replace('HD','Mbps Half');
		state2 = state1.replace('FD','Mbps Full');
	}
	else if (port == '10HD') {
		fn = 'eth_10_hd';
		state1 = port.replace('HD','Mbps Half');
		state2 = state1.replace('FD','Mbps Full');
	}
	else {
		fn = 'eth_1000_fd';
		state2 = 'AUTO';
	}

	return [fn, state2];
}

function myName() {
	var name, i;

	name = document.location.pathname;
	name = name.replace(/\\/g, '/'); /* IE local testing */
	if ((i = name.lastIndexOf('/')) != -1) name = name.substring(i + 1, name.length);
	if (name == '') name = 'status-overview.asp';
	return name;
}

function navi() {
	var menu = [
		['<span class="arrow">›</span> Status', 			'status', 0, [
			['Overview',			'overview.asp'],
			['Device List',			'devices.asp'],
			['Web Usage',			'webmon.asp'],
/* TOMATO64-BEGIN */
			['Storage',			'storage.asp'],
/* TOMATO64-END */
			['Logs',			'log.asp'],
		]],
		['<span class="arrow">›</span> Bandwidth', 			'bwm', 0, [
			['Real-Time',			'realtime.asp'],
			['Last 24 Hours',		'24.asp'],
			['Daily',			'daily.asp'],
			['Weekly',			'weekly.asp'],
			['Monthly',			'monthly.asp'],
		]],
		['<span class="arrow">›</span> IP Traffic',			'ipt', 0, [
			['Real-Time',			'realtime.asp'],
			['Last 24 Hours',		'24.asp'],
			['View Graphs',			'graphs.asp'],
			['Transfer Rates',		'details.asp'],
			['Daily',			'daily.asp'],
			['Monthly',			'monthly.asp'],
		]],
		['<span class="arrow">›</span> Tools', 			'tools', 0, [
			['Ping',			'ping.asp'],
			['Traceroute',			'trace.asp'],
			['System Commands',		'shell.asp'],
/* TOMATO64-WIFI-BEGIN */
			['Wireless Survey',		'survey.asp'],
/* TOMATO64-MT7996APP-BEGIN */
			['Wireless Monitor',		'wmonitor.asp'],
/* TOMATO64-MT7996APP-END */
/* QRCODE-BEGIN */
			['WiFi QR Codes',		'qr.asp'],
/* QRCODE-END */
/* TOMATO64-WIFI-END */
/* IPERF-BEGIN */
			['iPerf',			'iperf.asp'],
/* IPERF-END */
			['Wake on LAN',			'wol.asp'],
		]],
		null,
		['<span class="arrow">›</span> Basic', 			'basic', 0, [
			['Network',			'network.asp'],
/* TOMATO64-WIFI-BEGIN */
			['Wireless',			'wireless.asp'],
/* TOMATO64-WIFI-END */
/* IPV6-BEGIN */
			['IPv6',			'ipv6.asp'],
/* IPV6-END */
			['Identification',		'ident.asp'],
			['Time',			'time.asp'],
			['DDNS',			'ddns.asp'],
			['DHCP Reservation',		'static.asp'],
/* BCM53XX-BEGIN */
			['Wireless Filter',		'wfilter.asp'],
/* BCM53XX-END */
		]],
		['<span class="arrow">›</span> Advanced', 			'advanced', 0, [
			['Conntrack/Netfilter',		'ctnf.asp'],
			['DHCP/DNS/TFTP',		'dhcpdns.asp'],
			['Firewall',			'firewall.asp'],
/* HTTPS-BEGIN */
/* ADBLOCK-BEGIN */
			['Adblock',			'adblock.asp'],
/* ADBLOCK-END */
/* HTTPS-END */
			['MAC Addresses',		'mac.asp'],
			['Miscellaneous',		'misc.asp'],
			['Routing',			'routing.asp'],
			['MultiWAN Routing',		'pbr.asp'],
/* TOR-BEGIN */
			['Tor',				'tor.asp'],
/* TOR-END */
			['VLAN',			'vlan.asp'],
/* TOMATO64-BEGIN */
/* TOMATO64-BONDING-BEGIN */
			['Bonding',		'bonding.asp'],
/* TOMATO64-BONDING-END */
/* TOMATO64-END */
			['LAN Access',			'access.asp'],
/* BCM53XX-BEGIN */
			['Virtual Wireless',		'wlanvifs.asp'],
			['Wireless',			'wireless.asp'],
/* BCM53XX-END */
		]],
		['<span class="arrow">›</span> Port Forwarding', 		'forward', 0, [
			['Basic',			'basic.asp'],
/* IPV6-BEGIN */
			['Basic IPv6',			'basic-ipv6.asp'],
/* IPV6-END */
			['DMZ',				'dmz.asp'],
			['Triggered',			'triggered.asp'],
/* UPNP-BEGIN */
			['UPnP IGD & PCP',		'upnp.asp'],
/* UPNP-END */
		]],
		['<span class="arrow">›</span> QoS',				'qos', 0, [
			['Basic Settings',		'settings.asp'],
			['Classification',		'classify.asp'],
			['View Graphs',			'graphs.asp'],
			['View Details',		'detailed.asp'],
			['Transfer Rates',		'ctrate.asp'],
		]],
/* QUOTAS-BEGIN */
		['<span class="arrow">›</span> Quotas',			'quota', 0, [
			['Settings',			'settings.asp'],
			['Usage',			'usage.asp'],
		]],
/* QUOTAS-END */
		['<span class="arrow">›</span> Misc',			'misc', 0, [
			['Access Restriction',		'restrict.asp'],
			['Bandwidth Limiter',		'bwlimit.asp'],
/* NOCAT-BEGIN */
			['Captive Portal',		'splashd.asp'],
/* NOCAT-END */
		]],
/* NGINX-BEGIN */
		null,
		['<span class="arrow">›</span> Web Server',			'web', 0, [
			['Nginx & PHP',			'nginx.asp'],
			['MySQL Server',		'mysql.asp'],
		]],
/* NGINX-END */
/* USB-BEGIN */
		['<span class="arrow">›</span> USB and NAS',			'nas', 0, [
			['USB Support',			'usb.asp'],
/* FTP-BEGIN */
			['FTP Server',			'ftp.asp'],
/* FTP-END */
/* SAMBA-BEGIN */
			['File Sharing',		'samba.asp'],
/* SAMBA-END */
/* MEDIA-SRV-BEGIN */
			['Media Server',		'media.asp'],
/* MEDIA-SRV-END */
/* UPS-BEGIN */
			['UPS Monitor',			'ups.asp'],
/* UPS-END */
/* BT-BEGIN */
			['BitTorrent Client',		'bittorrent.asp'],
/* BT-END */
		]],
/* USB-END */
/* VPN-BEGIN */
		['<span class="arrow">›</span> VPN',					'vpn', 0, [
/* OPENVPN-BEGIN */
			['OpenVPN Server',		'server.asp'],
			['OpenVPN Client',		'client.asp'],
/* OPENVPN-END */
/* PPTPD-BEGIN */
			['PPTP Server',			'pptp-server.asp'],
			['PPTP Online',			'pptp-online.asp'],
			['PPTP Client',			'pptp.asp'],
/* PPTPD-END */
/* WIREGUARD-BEGIN */
			['Wireguard',			'wireguard.asp'],
/* WIREGUARD-END */
/* TINC-BEGIN */
			['Tinc',			'tinc.asp'],
/* TINC-END */
		]],
/* VPN-END */
/* TOMATO64-BEGIN */
/* DOCKER-BEGIN */
		['<span class="arrow">›</span> Docker',			'docker', 0, [
			['Stacks',			'stacks.asp'],
			['Containers',			'containers.asp'],
			['Access',			'access.asp'],
			['Images',			'images.asp'],
			['Apps',			'apps.asp'],
			['Settings',			'settings.asp'],
		]],
/* DOCKER-END */
/* TOMATO64-END */
		null,
		['<span class="arrow">›</span> Administration',		'admin', 0, [
			['Admin Access',		'access.asp'],
			['TomatoAnon',			'tomatoanon.asp'],
			['Bandwidth Monitoring',	'bwm.asp'],
			['IP Traffic Monitoring',	'iptraffic.asp'],
/* TOMATO64-BEGIN */
			['Port Labels',			'port-labels.asp'],
/* TOMATO64-BE14000-NO-BEGIN */
			['LEDs',			'leds.asp'],
/* TOMATO64-BE14000-NO-END */
/* TOMATO64-BE14000-BEGIN */
			['Screen',			'screen.asp'],
/* TOMATO64-BE14000-END */
/* TOMATO64-FAN-BEGIN */
			['Fans',			'fans.asp'],
/* TOMATO64-FAN-END */
/* TOMATO64-END */
/* TOMATO64-REMOVE-BEGIN */
			['Buttons/LED',			'buttons.asp'],
/* TOMATO64-REMOVE-END */
/* CIFS-BEGIN */
			['CIFS Client',			'cifs.asp'],
/* CIFS-END */
			['Configuration',		'config.asp'],
			['Debugging',			'debug.asp'],
/* JFFS2-BEGIN */
			['JFFS',			'jffs2.asp'],
/* JFFS2-END */
/* NFS-BEGIN */
			['NFS Server',			'nfs.asp'],
/* NFS-END */
/* SNMP-BEGIN */
			['SNMP',			'snmp.asp'],
/* SNMP-END */
			['Logging',			'log.asp'],
			['Scheduler',			'sched.asp'],
			['Scripts',			'scripts.asp'],
			['Upgrade',			'upgrade.asp'],
		]],
		null,
		['About',			'about.asp'],
		['Reboot...',			'javascript:reboot()'],
/* TOMATO64-X86_64-BEGIN */
		['Fast Reboot...',		'javascript:fastreboot()'],
/* TOMATO64-X86_64-END */
/* TOMATO64-REMOVE-BEGIN */
		['Halt...',			'javascript:halt()'],
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
		['Shutdown...',			'javascript:halt()'],
/* TOMATO64-END */
		['Logout',			'javascript:logout()']
	];
/* BCM53XX-BEGIN */
	/* pages that only configure wl.ko; the router sets B43_NEXT when b43-next is running */
	if (typeof(B43_NEXT) != 'undefined') {
		var wlOnly = { basic: ['wfilter.asp'], advanced: ['wlanvifs.asp', 'wireless.asp'] };
		menu.forEach(function(m) {
			if (m && m.length > 2 && wlOnly[m[1]])
				m[3] = m[3].filter(function(e) { return wlOnly[m[1]].indexOf(e[1]) < 0; });
		});
	}
/* BCM53XX-END */
	var name, base;
	var a, b, c, i, j;
	var buf = [];
	var sm, on1;
	var cexp = get_config('web_mx', '').toLowerCase();

	name = myName();
	if (name == 'restrict-edit.asp') name = 'restrict.asp';
	if ((i = name.indexOf('-')) != -1) {
		base = name.substring(0, i);
		name = name.substring(i + 1, name.length);
	}
	else base = '';

	var lastOpenCategory = null;
	var isMiscActive = false;

	for (i = 0; i < menu.length; ++i) {
		var m = menu[i];
		if (!m) {
			buf.push("<br>");
			continue;
		}
		if (m.length == 2)
			buf.push('<a href="'+m[1]+'" class="indent1'+(((base == '') && (name == m[1])) ? ' active' : '')+'">'+m[0]+'</a>');
		else {
			if (base == m[1]) {
				b = name;
				lastOpenCategory = i;
			} else {
				a = cookie.get('menu_'+m[1]);
				b = m[3][0][1];
				for (j = 0; j < m[3].length; ++j) {
					if (m[3][j][1] == a) {
						b = a;
						break;
					}
				}
			}
			a = m[1]+'-'+b;
			if (a == 'status-overview.asp') a = '/';
			on1 = (base == m[1]);

			var shouldExpand = cexp.indexOf(m[1]) !== -1;
			buf.push('<a href="javascript:void(0);" class="indent1'+(on1 ? ' active' : '')+'" onclick="toggleMenu('+i+')" name="menu_'+m[1]+'">'+m[0]+'</a>');

			var isExpanded = on1 || shouldExpand;
			if (m[1] === 'misc') {
				for (j = 0; j < m[3].length; ++j) {
					if (name === m[3][j][1]) {
						isExpanded = true;
						isMiscActive = true;
						break;
					}
				}
			}
			buf.push('<div id="menu_'+i+'" style="display:'+(isExpanded ? 'block' : 'none')+'">');

			for (j = 0; j < m[3].length; ++j) {
				sm = m[3][j];
				a = m[1] === 'misc' ? sm[1] : m[1]+'-'+sm[1];
				if (a == 'status-overview.asp') a = '/';
				var isActive = (m[1] === 'misc' && name === sm[1]) || ((on1) && (name == sm[1]));
				buf.push('<a href="'+a+'" class="indent2'+(isActive ? ' active' : '')+'">'+sm[0]+'</a>');
			}
			buf.push('</div>');
		}
	}

	if (lastOpenCategory !== null) {
		for (i = 0; i < menu.length; ++i) {
			if (i !== lastOpenCategory && menu[i] && menu[i].length > 2 && cexp.indexOf(menu[i][1]) === -1 && !(menu[i][1] === 'misc' && isMiscActive))
				buf.push('<script>E("menu_'+i+'").style.display = "none";</script>');
		}
	}
	W(buf.join(''));
	
	for (var i=0;i<menu.length;i++){var e=E('menu_'+i);if(e&&e.style.display==='block'){var a=e.previousElementSibling;if(a)a.classList.add('open');}}

	if (base.length) {
		if ((base == 'qos') && (name == 'detailed.asp')) name = 'view.asp';
		cookie.set('menu_'+base, name);
	}
}

function toggleMenu(id) {
	var submenu = E('menu_'+id);
	if (submenu) {
		var open = submenu.style.display !== 'block';
		submenu.style.display = open ? 'block' : 'none';
		var a = submenu.previousElementSibling; if (a) a.classList.toggle('open', open);

		var links = submenu.getElementsByTagName('a');
		for (var k = 0; k < links.length; k++) {
			if (!links[k].classList.contains('active'))
				links[k].classList.remove('active');
		}
	}
}

function createFieldTable(flags, desc) {
	var common, i, n, name, id, fields, placeholder, onclick, f, a, buf2, id1, tr;
	var buf = [];

	if (flags.indexOf('noopen') == -1) buf.push('<table class="fields">');
	for (var desci = 0; desci < desc.length; ++desci) {
		var v = desc[desci];

		if (!v) {
			buf.push('<tr><td colspan="2" class="spacer">&nbsp;</td></tr>');
			continue;
		}

		if (v.ignore) continue;

		buf.push('<tr');
		if (v.rid) buf.push(' id="'+v.rid+'"');
		if (v.hidden) buf.push(' style="display:none"');
		buf.push('>');

		if (v.text) {
			if (v.title)
				buf.push('<td class="title indent'+(v.indent || 1)+'">'+v.title+'</td><td class="content">'+v.text+'</td></tr>');
			else
				buf.push('<td colspan="2">'+v.text+'</td></tr>');

			continue;
		}

		id1 = '';
		buf2 = [];
		buf2.push('<td class="content">');

		if (v.multi)
			fields = v.multi;
		else
			fields = [v];

		for (n = 0; n < fields.length; ++n) {
			f = fields[n];
			if (f.prefix) buf2.push(f.prefix);

			if ((f.type == 'radio') && (!f.id))
				id = '_'+f.name+'_'+i;
			else
				id = (f.id ? f.id : ('_'+f.name));

			if (id1 == '') id1 = id;

			common = ' onchange="verifyFields(this, 1)" id="'+id+'"';
			if (f.attrib) common += ' '+f.attrib;
			name = f.name ? (' name="'+f.name+'"') : '';
			placeholder = f.placeholder ? (' placeholder="'+f.placeholder+'"') : '';
			onclick = f.onclick ? (';'+f.onclick+'') : '';

			switch (f.type) {
				case 'checkbox':
					buf2.push('<input type="checkbox"'+name+(f.value ? ' checked="checked"' : '')+' onclick="verifyFields(this, 1)"'+common+'>');
				break;
				case 'radio':
					buf2.push('<input type="radio"'+name+(f.value ? ' checked="checked"' : '')+' onclick="verifyFields(this, 1)"'+common+'>');
				break;
				case 'password':
					if (f.peekaboo) {
						switch (get_config('web_pb', '1')) {
							case '0':
								f.type = 'text';
							case '2':
								f.peekaboo = 0;
							break;
						}
					}
					if (f.type == 'password') {
						common += ' autocomplete="off"';
						if (f.peekaboo) common += ' onfocus="peekaboo(\''+id+'\',1)"';
					}
					/* drop */
				case 'text':
					buf2.push('<input type="'+f.type+'"'+name+placeholder+' value="'+escapeHTML(UT(f.value))+'" maxlength='+f.maxlen+(f.size ? (' size='+f.size) : '')+common+'>');
				break;
				case 'select':
					buf2.push('<select'+name+common+'>');
					for (i = 0; i < f.options.length; ++i) {
						a = f.options[i];
						if (a.length == 1) a.push(a[0]);
						buf2.push('<option value="'+a[0]+'"'+((a[0] == f.value) ? ' selected="selected"' : '')+'>'+a[1]+'</option>');
					}
					buf2.push('</select>');
				break;
				case 'textarea':
					buf2.push('<textarea'+name+common+placeholder+(f.wrap ? (' style="white-space:'+f.wrap+';overflow-wrap:normal;overflow-x:scroll"') : '')+'>'+escapeHTML(UT(f.value))+'</textarea>');
				break;
				case 'button':
					buf2.push('<input type="button" name="'+name+'" value="'+f.value+'" onclick="'+f.action+'"'+(f.size ? (' style="width:'+f.size+'"') : '')+common+'>');
				break;
				default:
					if (f.custom) buf2.push(f.custom);
				break;
			}
			if (f.suffix) buf2.push(f.suffix);
		}
		buf2.push('</td>');

		buf.push('<td class="title indent'+(v.indent ? v.indent : 1)+'">');
		if (id1 != '')
			buf.push('<label'+((id && id != '_undefined') ? ' for="'+id+'"' : '')+'>'+(v.title ? v.title : '&nbsp;')+'</label></td>');
		else
			buf.push(+v.title+'</td>');

		buf.push(buf2.join(''));
		buf.push('</tr>');
	}
	if ((!flags) || (flags.indexOf('noclose') == -1)) buf.push('</table>');
	W(buf.join(''));
}

function peekaboo(id, show) {
	try {
		var o = document.createElement('INPUT');
		var e = E(id);
		var name = e.name;
		o.type = show ? 'text' : 'password';
		o.value = e.value;
		/* preserve placeholder when swapping input types */
		try { o.placeholder = e.placeholder; } catch (ex) {}
		o.size = e.size;
		o.maxLength = e.maxLength;
		o.autocomplete = e.autocomplete;
		o.title = e.title;
		o.disabled = e.disabled;
		o.onchange = e.onchange;
		e.parentNode.replaceChild(o, e);
		e = null;
		o.id = id;
		o.name = name;

		if (show) {
			o.onblur = function(ev) { setTimeout('peekaboo("'+this.id+'", 0)', 0) };
			setTimeout('try { E("'+id+'").focus() } catch (ex) { }', 0)
		}
		else
			o.onfocus = function(ev) { peekaboo(this.id, 1); };
	}
	catch (ex) {
/*		alert(ex); */
	}

/* REMOVE-BEGIN
notes:
 - e.type= doesn't work in IE, ok in FF
 - may mess keyboard tabing (bad: IE; ok: FF, Opera)... setTimeout() delay seems to help a little.
REMOVE-END */
}

// -----------------------------------------------------------------------------

function isLocal() {
	return location.href.search('file://') == 0;
}

function reloadPage() {
	document.location.reload(1);
}

function reboot() {
	if (confirm("Reboot?")) form.submitHidden('tomato.cgi', { _reboot: 1, _commit: 0, _nvset: 0 });
}

/* TOMATO64-X86_64-BEGIN */
function fastreboot() {
	if (confirm("Fast Reboot?\nRun locally the first time to ensure correct functionality")) form.submitHidden('tomato.cgi', { _fastreboot: 1, _commit: 0, _nvset: 0 });
}
/* TOMATO64-X86_64-END */

function halt() {
/* TOMATO64-REMOVE-BEGIN */
	if (!confirm("Halt?")) return;
	if (confirm("Are you really sure you want to halt the router??\nThis will require a manual power cycle to boot again.")) form.submitHidden('shutdown.cgi', { });
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
	if (!confirm("Shutdown?")) return;
	if (confirm("Are you really sure you want to shutdown the router??\nThis will require a manual power cycle to boot again.")) form.submitHidden('shutdown.cgi', { });
/* TOMATO64-END */
}

function logout() {
	form.submitHidden('logout.asp', { });
}

function toggleVisibility(where, whichone) {
	var content = E('sesdiv_'+whichone);
	var span = E('sesdiv_'+whichone+'_showhide');
	var tag = E('toggleLink-'+whichone);

	if (content.style.display != 'none') {
		content.style.display = 'none';
		span.innerHTML = '(Show)';
		tag.classList.remove('hide');
		tag.classList.add('show');
		cookie.set(where+'_'+whichone+'_vis', 0);
	}
	else {
		content.style.display = 'block';
		span.innerHTML = '(Hide)';
		tag.classList.remove('show');
		tag.classList.add('hide');
		cookie.set(where+'_'+whichone+'_vis', 1);
	}
}

function restoreVisibility(where, whichone) {
	if (cookie.get(where+'_'+whichone+'_vis') == '1')
		toggleVisibility(where, whichone);
}

function writeToggleSectionTitle(title, whichone, id) {
	W('<div class="section-title"'+(id ? ' id="'+id+'"' : '')+'>'+title+' <small><i><a href="javascript:toggleVisibility(cprefix,\''+whichone+'\');" id="toggleLink-'+whichone+'"><span id="sesdiv_'+whichone+'_showhide">(Show)</span></a></i></small></div>');
}

/* OUI-BEGIN */
function spinOUI(x, which) {
	E(which).style.display = (x ? 'inline-block' : 'none');
	if (!x) xoboui = null;
}

function searchOUI(n, i) {
	if (xoboui) return;
	if (!/^[0-9A-Fa-f]{2}(?:-[0-9A-Fa-f]{2}){2}$/.test(n)) return;

	spinOUI(1, 'gW_'+i);

	xoboui = new XmlHttp();
	xoboui.onCompleted = function(text, xml) {
		cmdresult = decodeText(text);
		displayOUI(i);
	}
	xoboui.onError = function(x) {
		cmdresult = 'ERROR: '+x;
		displayOUI(i);
	}
/* STUBBYNO-BEGIN */
	var WGET="/usr/bin/wget --no-check-certificate -T 6 -q "
/* STUBBYNO-END */
/* STUBBY-BEGIN */
	var WGET="/usr/bin/wget -T 6 -q "
/* STUBBY-END */
	var c = WGET+'http://api.macvendors.com/'+n+' -O /tmp/oui.txt \n /bin/cat /tmp/oui.txt';
	xoboui.post('shell.cgi', 'action=execute&command='+escapeCGI(c.replace(/\r/g, '')));
}

function displayOUI(i) {
	spinOUI(0, 'gW_'+i);
	if (cmdresult.indexOf('bad address') != -1)
		cmdresult = 'No Internet! Check your Network/DNS settings!';
	else if (cmdresult.indexOf('Not Found') == -1)
		cmdresult = 'Manufacturer: \n'+escapeHTML(cmdresult);
	else
		cmdresult = 'Manufacturer not found!';

	alert(cmdresult);
	cmdresult = '';
}
/* OUI-END */

function wikiLink() {
	const url = 'https://tomato64.org/wiki';
	var page = myName();
	if (page)
		page = page.replace(/\.asp$/, '');
	else
		page = 'status-overview';

	var res = '<a href="'+url+'/'+page+'" target="_blank" rel="noopener noreferrer" title="Tomato64 Wiki">Wiki</a> | <a onclick="toggleTheme()" href="#" title="Light/Dark mode">◐</a>';

	W(res);
	var alt = cookie.get('gui_themet');
	if (alt == '1') { getTheme(); }
}

function getTheme() {
	var element = document.body;
	element.classList.toggle('alt-mode');
}

function toggleTheme() {
	var themet = cookie.get('gui_themet');
	getTheme();
	themet ^= true;
	cookie.set('gui_themet', themet);

}

function anon_update() {
	var res = '';
	var page = myName();

	var update = anonupdate.update;
	if (update == 'no' || update == '' || !update)
		return;

	/* special case */
	if (page == 'status-overview.asp') {
		res = '<div class="section-title">!! Attention !!</div><div class="section-centered">New version of Tomato64 <b>'+escapeHTML(''+update)+'</b> is now available. <a href="https://tomato64.org/" target="_blank">Click here to download</a>.</div>';
		E('status-nversion').innerHTML = res;
		E('status-nversion').style.display = 'block';
	}
	else {
		res = 'New version ('+escapeHTML(''+update)+') available <a href="https://tomato64.org/"><b>HERE</b></a>!';
		W(res);
	}
}

/* TOMATO64-REMOVE-BEGIN */
function calcWanPortCount() {
	var count = 0;
	var maxWan = parseInt(nvram.mwan_num, 10);
	if (!isFinite(maxWan) || (maxWan < 1))
		maxWan = 1;

	for (var uidx = 1; uidx <= maxWan; ++uidx) {
		var u = (uidx > 1) ? uidx : '';
		var proto = nvram['wan'+u+'_proto'];

		/* A missing NVRAM property must not be treated as an enabled WAN. */
		if (proto && (proto != 'disabled')
/* USB-BEGIN */
		    && (proto != 'lte') && (proto != 'ppp3g')
/* USB-END */
		)
			++count;
	}

	return count;
}

function ethDescClean(s) {
	return (s || '').replace(/[%\r\n]/g, '').substring(0, 8);
}

function mappedWanDescription(i) {
	var idx = parseInt(i, 10);
	if (!isFinite(idx))
		return null;

	/* null/undefined means the backend could not provide a complete map.
	 * An empty object is valid and means there are no active wired WANs.
	 */
	if ((typeof(etherwans) == 'undefined') || (etherwans === null))
		return null;

	var label = etherwans['port'+idx];
	return (typeof(label) == 'string') ? label : '';
}

function portDescription(i) {
	var idx = parseInt(i, 10);
	if (!isFinite(idx))
		return i;

	var mapped = mappedWanDescription(idx);
	if (mapped !== null) {
		if (mapped.length)
			return mapped;

		/*
		 * Preserve the established physical LAN numbering. The dedicated
		 * primary Ethernet WAN occupies display slot 0 when WAN0 is wired;
		 * secondary WANs merely replace the label of whichever LAN jack is
		 * actually assigned to them, without renumbering the other LANs.
		 */
		var primary = mappedWanDescription(0) || '';
		var primaryWired = /(^|\/)WAN0(\/|$)/.test(primary);

		return 'LAN'+(primaryWired ? ((idx < 5) ? (idx - 1) : '4-7') : ((idx < 5) ? idx : '5-8'));
	}

	/* Legacy fallback for old/incomplete backend data. */
	var wanCount = calcWanPortCount();

	if (idx < wanCount)
		return 'WAN'+idx;

	/* Keep labels in sync between Status > Overview and Advanced > VLAN.
	 * On 8-port devices the external switch is represented as a grouped
	 * logical port.
	 */
	return 'LAN'+(wanCount > 0 ? ((idx < 5) ? (idx - 1) : '4-7') : ((idx < 5) ? idx : '5-8'));
}

function displayPortIndex(i) {
	var idx = parseInt(i, 10);
	if (!isFinite(idx))
		return i;

	return idx;
}

function portCaption(i, shorten) {
	var idx = parseInt(i, 10);

	if ((idx === 0) && (nvram.model == 'DSL-AC68U'))
		return 'DLS';

	var orig = portDescription(i);

	if (!shorten)
		return orig;

	/* Multiple tagged WANs may legitimately share one physical trunk. */
	if (orig && (String(orig).indexOf('WAN') == 0))
		return String(orig).replace(/WAN/g, 'W');

	/* Keep captions compact for small VLAN header icons:
	 * "LAN0" -> "L0", "WAN1" -> "W1", "LAN4-7" -> "L7".
	 */
	if (orig && orig.length > 1)
		return String(orig).charAt(0) + String(orig).charAt(orig.length - 1);

	return orig;
}

function insOvl() {
	var ovlDiv, cntDiv;
	var xox = null;

	ovlDiv = document.createElement('div');
	ovlDiv.id = 'overlay';
	ovlDiv.style.display = 'none';
	cntDiv = document.createElement('div');
	cntDiv.id = 'overlay-content';

	if (typeof(nvram) != 'undefined' && nvram.os_updated == 1) {
		cntDiv.innerHTML = '<div id="overlay-top">Thank you for updating to the latest FreshTomato!<br><br>Your router is now secure and up-to-date. ❤️<br><br>'+
		                   'I want to sincerely thank you for the exceptional response in recent months – your donations have increased significantly and this support means the world to me.<br><br>'+
		                   'To keep FreshTomato alive, actively developed and constantly improved, please do not stop supporting the project with regular monthly contributions.<br><br>'+
		                   'In return, I promise to continue delivering outstanding, feature-rich and rock-solid FreshTomato firmware that you can rely on.<br><br>'+
		                   'Thank you for being part of this journey!'+
		                   '</div><div id="overlay-buttons">'+
		                   '<div class="overlay-buttons-in"><input id="overlay-left-btn" type="button" value="Support FreshTomato"></div>'+
		                   '<div class="overlay-buttons-in"><input id="overlay-right-btn" type="button" value="Continue..."></div>'+
		                   '</div>';

		function updateAndRedirect() {
			if (xox) return;

			xox = new XmlHttp();
			xox.onCompleted = xox.onError = function() {
				xox = null;

				var overlay = E('overlay');
				if (overlay) overlay.style.display = 'none';

				setTimeout(function() {
					var p = '/about.asp';
					if (!history.replaceState) {
						location.replace(p);
					}
					else {
						history.replaceState(null, null, p);
						location.reload();
					}
				}, 250);
			};
			xox.post('updatelast.cgi', '');
		}
		addEvent(document, 'click', function(e) {
			var id = e.target ? e.target.id : '';
			if (id === 'overlay-left-btn') {
				window.open('https://freshtomato.org/donations.html', '_blank');
				updateAndRedirect();
			}
			else if (id === 'overlay-right-btn') {
				updateAndRedirect();
			}
		});
		ovlDiv.appendChild(cntDiv);
		document.body.appendChild(ovlDiv);
		addEvent(window, 'load', function() { if (E('overlay')) E('overlay').style.display = 'block'; } );
	}
}
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
function insOvl() {
}
/* TOMATO64-END */

function showNotice(msg) {
	msg = msg.trim();
	elem.setInnerHTML('notice_container', '<div id="notice" style="white-space:pre-line">'+escapeHTML(msg)+'<\/div><br style="clear:both">');
	elem.display('notice_container', msg != '');
}

function checkReplyArray(row, count, type) {
	if (!Array.isArray(row) || row.length != count) invalidReply();
	for (var i = 0; i < count; ++i)
		if (typeof row[i] != type) invalidReply();
}

function checkWanDns(rows) {
	checkReplyArray(rows, MAXWAN_NUM, 'object');
	for (var i = 0; i < rows.length; ++i) {
		if (!Array.isArray(rows[i])) invalidReply();
		checkReplyArray(rows[i], rows[i].length, 'string');
	}
}

function refreshError(ref) {
	if (!ref.invalid) console.warn('Invalid router response: '+ref.actionURL);
	ref.invalid = true;
}

var up = new TomatoRefresh('isup.jsx', '', 5);
up.refresh = function(text) {
	try {
		/* isup.jsx also runs as an initial script. Its two initializer
		 * guards are unnecessary when reading into a fresh record */
		var globals = /^(ddnsx(\d*_wanip|\d+_ip_get|_msg|_last)|etherstates|etherwans|jffs2|brcmnand|cifs[12])$/;
		var data = decodeData(text.replace(/^if \(typeof (nvram|stats) === 'undefined' \|\| \1\.length == 0\) \1 = \{ \};/gm, ''), 'o:isup o:nvram o:stats a:ddnsx_msg a:ddnsx_last', globals);
		if (typeof data.isup.dnsmasq != 'number') invalidReply();
		checkWanDns(data.stats.dns);
		checkReplyArray(data.ddnsx_msg, typeof clients_num == 'number' ? clients_num : data.ddnsx_msg.length, 'string');
		checkReplyArray(data.ddnsx_last, data.ddnsx_msg.length, 'string');
		/* Service states also appear in generated button handlers. */
		for (var key in data.isup)
			if (typeof data.isup[key] != (/^(time|ntp|notice_(ip6?tables|jffs|cifs))$/.test(key) ? 'string' : 'number')) invalidReply();
		isup = data.isup;
		stats.dns = data.stats.dns;
		for (key in data.nvram)
			if (/^wan\d*_(dns|proto)$/.test(key)
/* DNSCRYPT-BEGIN */
			    || key == 'dnscrypt_proxy' || key == 'dnscrypt_priority'
/* DNSCRYPT-END */
/* STUBBY-BEGIN */
			    || key == 'stubby_proxy' || key == 'stubby_priority'
/* STUBBY-END */
/* CTRLD-BEGIN */
			    || key == 'ctrld_proxy' || key == 'ctrld_priority'
/* CTRLD-END */
			) nvram[key] = data.nvram[key];
		for (var name in data)
			if (globals.test(name)) window[name] = data[name];
	}
	catch (ex) {
		return refreshError(this);
	}
	this.invalid = false;
	if (typeof show === 'function') show();
}

function encryptedDnsBackend(settings) {
/* DNSCRYPT-BEGIN */
	if (+settings.dnscrypt_proxy)
		return { name: 'dnscrypt-proxy', priority: +settings.dnscrypt_priority };
/* DNSCRYPT-END */
/* STUBBY-BEGIN */
	if (+settings.stubby_proxy)
		return { name: 'Stubby', priority: +settings.stubby_priority };
/* STUBBY-END */
/* CTRLD-BEGIN */
	if (+settings.ctrld_proxy)
		return { name: 'Ctrld', priority: +settings.ctrld_priority };
/* CTRLD-END */
	return null;
}

/* ENCRYPTEDDNS-BEGIN */
function formatEncryptedDns(backend, servers) {
	var link = '<a href="advanced-dhcpdns.asp">'+backend.name+'</a>';
	if (backend.priority == 2)
		return 'Only: '+link;
	if (backend.priority == 1)
		return 'Failover order: (1) '+link+servers.map(function(server, idx) {
			return ' ➜ ('+(idx+2)+') '+server;
		}).join('');
	return 'Use all: '+[link].concat(servers).join(', ');
}
/* ENCRYPTEDDNS-END */

// -----------------------------------------------------------------------------

// ---- events handler

if (typeof document.getElementsByClassName != 'function') { /* IE */
	document.getElementsByClassName = function(cl) {
		var retnode = new Array(), patt = new RegExp("(^|\\\\s)"+cl+"(\\\\s|$)"), els = this.getElementsByTagName('*');
		for (i = 0, j = 0; i < els.length; i++) {
			if (patt.test(els[i].className)) {
				retnode[j] = els[i];
				j++;
			}
		}
		return retnode;
	};
}

function addEvent(obj, type, fn) {
	if (obj.addEventListener) {
		obj.addEventListener(type, fn, false);
		EventCache.add(obj, type, fn);
	}
	else if (obj.attachEvent) {
		obj['e' + type + fn] = fn;
		obj[type + fn] = function() { obj['e' + type + fn](window.event); }
		obj.attachEvent('on' + type, obj[type + fn]);
		EventCache.add(obj, type, fn);
	}
	else {
		obj['on' + type] = obj['e' + type + fn];
	}
}

var EventCache = function() {
	var listEvents = [];
	return {
		listEvents : listEvents,
		add : function(node, sEventName, fHandler) {
			listEvents.push(arguments);
		},
		flush : function() {
			var i, item;
			for (i = listEvents.length - 1; i >= 0; i = i - 1) {
				item = listEvents[i];
				if (item[0].removeEventListener) item[0].removeEventListener(item[1], item[2], false);
				if (item[1].substring(0, 2) != 'on') item[1] = 'on' + item[1];
				if (item[0].detachEvent) item[0].detachEvent(item[1], item[2]);
				item[0][item[1]] = null;
			};
		}
	};
}();

addEvent(window, 'unload', EventCache.flush);
function cancelDefaultAction(e) {
	var evt = e ? e : window.event;
	if (evt.preventDefault) evt.preventDefault();
	evt.returnValue = false;
	return false;
}

function eventHandler() {
	var elements = document.getElementsByClassName('new_window');
	for (var i = 0; i < elements.length; i++) if (elements[i].nodeName.toLowerCase()==='a')
		addEvent(elements[i], 'click', function(e) { cancelDefaultAction(e); window.open(this,'_blank'); } );
}

/* TOMATO64-BEGIN */
// -----------------------------------------------------------------------------
// Port Naming Utilities
// -----------------------------------------------------------------------------

var PortNames = {
	// Hardware port labels based on device model
	_hardwareLabels: null,
	// VLAN page labels (simplified versions)
	_vlanLabels: null,
	// Draw the ports state grid tightly, for devices with more ports than
	// comfortably fit a page-width row. Stays false on every other device.
	_compactPorts: false,

	// Initialize hardware labels based on t_model_name
	_initHardwareLabels: function() {
		if (this._hardwareLabels !== null)
			return;

		var model = nvram.t_model_name || '';

		if (model === 'GL.iNet GL-MT6000') {
			this._hardwareLabels = {
				0: 'WAN',
				1: 'WAN/LAN1',
				2: 'LAN2',
				3: 'LAN3',
				4: 'LAN4',
				5: 'LAN5'
			};
			this._vlanLabels = {
				0: 'WAN',
				1: '1',
				2: '2',
				3: '3',
				4: '4',
				5: '5'
			};
		}
		else if (model === 'GL.iNet GL-MT3600BE') {
			this._hardwareLabels = {
				0: 'WAN',
				1: 'LAN'
			};
			/* VLAN labels same as hardware labels for this device */
			this._vlanLabels = this._hardwareLabels;
		}
		else if (model === 'Tenda BE12 Pro') {
			/* Labels as silkscreened: port 1 is the 2.5G WAN, port 2 the
			 * SoC's 2.5G LAN, ports 3-5 the AN8855 1G LANs */
			this._hardwareLabels = {
				0: '1/2.5GE',
				1: '2/2.5GE',
				2: '3',
				3: '4',
				4: '5'
			};
			this._vlanLabels = {
				0: '1',
				1: '2',
				2: '3',
				3: '4',
				4: '5'
			};
		}
		else if (model === 'GL.iNet GL-BE14000') {
			this._hardwareLabels = {
				0: 'SFP+',
				1: 'WAN/LAN1',
				2: 'WAN/LAN2',
				3: 'LAN3',
				4: 'LAN4',
				5: 'LAN5',
				6: 'LAN6',
				7: 'LAN7',
				8: 'LAN8',
				9: 'LAN9'
			};
			/* VLAN labels same as hardware labels for this device */
			this._vlanLabels = this._hardwareLabels;
			/* Ten ports at the table's normal per-port width overflow the
			   page and squeeze the sidebar */
			this._compactPorts = true;
		}
		else if (model === 'Banana Pi BPI-R3') {
			this._hardwareLabels = {
				0: 'SFP1',
				1: 'SFP2',
				2: 'WAN',
				3: 'LAN1',
				4: 'LAN2',
				5: 'LAN3',
				6: 'LAN4'
			};
			this._vlanLabels = {
				0: 'SFP1',
				1: 'SFP2',
				2: 'WAN',
				3: '1',
				4: '2',
				5: '3',
				6: '4'
			};
		}
		else if (model === 'Banana Pi BPI-R3 Mini') {
			this._hardwareLabels = {
				0: 'WAN',
				1: 'LAN'
			};
			/* VLAN labels same as hardware labels for this device */
			this._vlanLabels = this._hardwareLabels;
		}
		else if (model === 'Raspberry Pi 4 Model B') {
			this._hardwareLabels = {
				0: 'WAN',
				1: 'LAN1',
				2: 'LAN2',
				3: 'LAN3',
				4: 'LAN4'
			};
			this._vlanLabels = {
				0: 'WAN',
				1: '1',
				2: '2',
				3: '3',
				4: '4'
			};
		}
		else if (model === 'FriendlyElec NanoPi R6S') {
			this._hardwareLabels = {
				0: 'WAN',
				1: 'LAN1',
				2: 'LAN2'
			};
			this._vlanLabels = {
				0: 'WAN',
				1: '1',
				2: '2'
			};
		}
		else if (model === 'FriendlyElec NanoPi R5S') {
			this._hardwareLabels = {
				0: 'WAN',
				1: 'LAN1',
				2: 'LAN2'
			};
			this._vlanLabels = {
				0: 'WAN',
				1: '1',
				2: '2'
			};
		}
		else if (model === 'FriendlyElec NanoPi R76S') {
			this._hardwareLabels = {
				0: 'WAN',
				1: 'LAN'
			};
			this._vlanLabels = {
				0: 'WAN',
				1: '1'
			};
		}
		else if (/BCM47|BCM53|RT-AC56U|RT-AC68U|WZR-1750DHP|EA6300|EA6500|EA6900|RT-N18U|WZR-600DHP2|WZR-900DHP|RT-AC3200|RT-AC87U|WXR-1900DHP|EA9200|R6400|R6900|R7000|R7900|R8000|Archer C9|RT-AC3100|RT-AC5300|RT-AC88U|DIR-885L|DIR-890L|EA9500|R8500|Phicomm K3|DWL-8610AP/i.test(model)) {
			/* BCM53XX devices: standard 4 LAN + 1 WAN */
			this._hardwareLabels = {
				0: 'WAN',
				1: 'LAN1',
				2: 'LAN2',
				3: 'LAN3',
				4: 'LAN4'
			};
			this._vlanLabels = {
				0: 'WAN',
				1: '1',
				2: '2',
				3: '3',
				4: '4'
			};
		}
		else { /* x86_64 or device not yet configured */
			this._hardwareLabels = {
				0: 'eth0',
				1: 'eth1',
				2: 'eth2',
				3: 'eth3',
				4: 'eth4',
				5: 'eth5',
				6: 'eth6',
				7: 'eth7',
				8: 'eth8'
			};
			this._vlanLabels = {
				0: '0',
				1: '1',
				2: '2',
				3: '3',
				4: '4',
				5: '5',
				6: '6',
				7: '7',
				8: '8'
			};
		}
	},

	// Get hardware label for a port (physical label on device)
	getHardwareLabel: function(port) {
		this._initHardwareLabels();
		return this._hardwareLabels[port] || ('eth'+port);
	},

	// Get VLAN page label for a port (simplified version)
	getVlanLabel: function(port) {
		this._initHardwareLabels();
		return this._vlanLabels[port] || port.toString();
	},

	// Get custom label from NVRAM (returns empty string if not set)
	getCustomLabel: function(port) {
		var label = nvram['port'+port+'_label'];
		return (label && label.length > 0) ? label : '';
	},

	// Get both labels for display
	getBothLabels: function(port) {
		return {
			hardware: this.getHardwareLabel(port),
			custom: this.getCustomLabel(port)
		};
	},

	// True if this device's ports state grid should be drawn compactly
	// (BE14000 only; every other device keeps the roomy default layout)
	usesCompactPorts: function() {
		this._initHardwareLabels();
		return this._compactPorts;
	},

	// Get display name (custom label if set, otherwise hardware label)
	getDisplayName: function(port) {
		var custom = this.getCustomLabel(port);
		return custom || this.getHardwareLabel(port);
	}
};
/* TOMATO64-END */

/* TOMATO64-BEGIN */
/* TOMATO64-BONDING-BEGIN */
// -----------------------------------------------------------------------------
// Link aggregation (Advanced > Bonding)
// -----------------------------------------------------------------------------
// bond_list holds one record per bond (bond0, bond1, ...), records split by
// '>', fields by '<':  ports<mode<hash<lacp_rate<miimon<min_links<primary
// An empty record is a bond number that isn't used; it parses to a bond
// without ports, so that the ones after it keep their number.
//
// A bond stands in for its members in every derived interface list (the
// lan*_ifnames, wan*_ifnameX and vlan*hwname values the VLAN page writes):
// the lowest member's ethN / ethN.VID become bondK / bondK.VID and the other
// members' names are dropped. That is only reversible because the members
// must share one VLAN layout, which both pages check before saving.
var Bonds = {
	MAX: 4,
	MODES: [['802.3ad','802.3ad (LACP)'],['balance-xor','Static (balance-xor)'],['active-backup','Active-backup (failover)']],
	HASHES: [['layer2','Layer 2 (MAC)'],['layer2+3','Layer 2+3 (MAC + IP)'],['layer3+4','Layer 3+4 (IP + port)']],

	parse: function(s) {
		var out = [], recs = (s || '').split('>');
		for (var i = 0; i < recs.length; ++i) {
			var f = recs[i].split('<'), ports = [], p = (f[0] || '').split(' ');
			for (var j = 0; j < p.length; ++j)
				if (p[j].match(/^\d+$/))
					ports.push(parseInt(p[j], 10));
			ports.sort(function(a, b) { return a - b; });
			out.push({ ports: ports, mode: f[1] || '802.3ad', hash: f[2] || 'layer2+3', lacp: f[3] || 'fast',
			           miimon: f[4] || '100', minlinks: f[5] || '0', primary: (f[6] || '') });
		}
		return this.trim(out);
	},

	/* drop the unused bond numbers at the end */
	trim: function(bonds) {
		while (bonds.length && !bonds[bonds.length - 1].ports.length)
			bonds.pop();
		return bonds;
	},

	format: function(bonds) {
		var r = [];
		for (var i = 0; i < bonds.length; ++i) {
			var b = bonds[i];
			r.push(b.ports.length ? [b.ports.join(' '), b.mode, b.hash, b.lacp, b.miimon, b.minlinks, b.primary].join('<') : '');
		}
		return r.join('>');
	},

	/* bond index a port belongs to, or -1 */
	portBond: function(bonds, port) {
		for (var i = 0; i < bonds.length; ++i)
			if (bonds[i].ports.indexOf(port) >= 0)
				return i;
		return -1;
	},

	/* bondable ports, one group per switch or stand-alone MAC
	 * ("0,2,3 6,7" -> [[0,2,3],[6,7]]); ports beyond nvram nics (NICs
	 * that this machine doesn't have) are left out */
	groups: function() {
		var out = [], g = (nvram.bond_portgroups || '').split(' ');
		var nics = parseInt(nvram.nics || '', 10);
		for (var i = 0; i < g.length; ++i) {
			if (g[i] == '')
				continue;
			var p = g[i].split(','), grp = [];
			for (var j = 0; j < p.length; ++j)
				if (p[j] != '' && !(nics > 0 && parseInt(p[j], 10) >= nics))
					grp.push(parseInt(p[j], 10));
			if (grp.length)
				out.push(grp);
		}
		return out;
	},

	groupOf: function(port) {
		var g = this.groups();
		for (var i = 0; i < g.length; ++i)
			if (g[i].indexOf(port) >= 0)
				return i;
		return -1;
	},

	/* forwarded in the switch: balance-xor, every member a hwxor port */
	hwOffload: function(b) {
		if (b.mode != 'balance-xor')
			return 0;
		var hw = (nvram.bond_hwxor || '').split(',');
		for (var i = 0; i < b.ports.length; ++i)
			if (hw.indexOf(b.ports[i].toString()) < 0)
				return 0;
		return 1;
	},

	_dedup: function(l) {
		var out = [];
		for (var i = 0; i < l.length; ++i)
			if (l[i] != '' && out.indexOf(l[i]) < 0)
				out.push(l[i]);
		return out.join(' ');
	},

	/* ethN[.VID] of bond members -> bondK[.VID] */
	collapse: function(s, bonds) {
		var t = (s || '').split(' '), out = [];
		for (var i = 0; i < t.length; ++i) {
			var m = t[i].match(/^eth(\d+)(\.\d+)?$/), k;
			if (m && (k = this.portBond(bonds, parseInt(m[1], 10))) >= 0) {
				if (bonds[k].ports[0] == parseInt(m[1], 10))
					out.push('bond'+k+(m[2] || ''));
				continue;
			}
			out.push(t[i]);
		}
		return this._dedup(out);
	},

	/* bondK[.VID] -> every member's ethN[.VID] */
	expand: function(s, bonds) {
		var t = (s || '').split(' '), out = [];
		for (var i = 0; i < t.length; ++i) {
			var m = t[i].match(/^bond(\d+)(\.\d+)?$/);
			if (m && bonds[parseInt(m[1], 10)]) {
				var b = bonds[parseInt(m[1], 10)];
				for (var j = 0; j < b.ports.length; ++j)
					out.push('eth'+b.ports[j]+(m[2] || ''));
				continue;
			}
			out.push(t[i]);
		}
		return this._dedup(out);
	},

	/* the nvram variables holding derived interface names */
	ifnameVars: function() {
		var v = [], i;
		for (i = 0; i <= MAX_BRIDGE_ID; ++i)
			v.push('lan'+(i ? i : '')+'_ifnames');
		for (i = 0; i < MAXWAN_NUM; ++i)
			v.push('wan'+((i > 0) ? (i + 1) : '')+'_ifnameX');
		for (i = 0; i <= MAX_VLAN_ID; ++i)
			v.push('vlan'+i+'hwname');
		return v;
	},

	/* port -> 'u'ntagged / 't'agged / '' for one vlanNports value */
	_vlanMembership: function(ports, port) {
		var t = (ports || '').split(' ');
		for (var i = 0; i < t.length; ++i) {
			var m = t[i].match(/^(\d+)(t?)\*?$/);
			if (m && parseInt(m[1], 10) == port)
				return m[2] ? 't' : 'u';
		}
		return '';
	},

	/* The next three work on a layout: { ifs: { <each of ifnameVars()>: its
	 * value in the members' ethN form }, ports: [ vlan0ports, ... ] } */

	/* does this port carry a WAN, tagged or not? */
	carriesWan: function(layout, port) {
		for (var v in layout.ifs)
			if (v.match(/^wan\d*_ifnameX$/) && layout.ifs[v].match(new RegExp('(^| )eth'+port+'(\\.\\d+)?( |$)')))
				return 1;
		return 0;
	},

	/* take a port out of every VLAN; with <like>, then put it in that port's */
	_placePort: function(layout, port, like) {
		var i, j, t, m, out;
		for (var v in layout.ifs) {
			t = layout.ifs[v].split(' ');
			out = [];
			for (j = 0; j < t.length; ++j) {
				m = t[j].match(/^eth(\d+)(\.\d+)?$/);
				if (m && parseInt(m[1], 10) == port)
					continue;
				out.push(t[j]);
				if (m && like != null && parseInt(m[1], 10) == like)
					out.push('eth'+port+(m[2] || ''));
			}
			layout.ifs[v] = out.join(' ');
		}
		for (i = 0; i < layout.ports.length; ++i) {
			t = layout.ports[i].split(' ');
			out = [];
			for (j = 0; j < t.length; ++j)
				if (t[j] != '' && !t[j].match(new RegExp('^'+port+'t?$')))
					out.push(t[j]);
			m = (like != null) ? this._vlanMembership(layout.ports[i], like) : '';
			if (m)
				out.push(port+(m == 't' ? 't' : ''));
			out.sort(function(a, b) { return parseInt(a, 10) - parseInt(b, 10); });
			layout.ports[i] = out.join(' ');
		}
	},

	/* Change the layout to suit bonds that carry a WAN. Ports bonded with a
	 * WAN port join its VLANs. Ports that leave a WAN's bond end up in no
	 * VLAN: in the LAN they would connect the ISP's cable to it, and next to
	 * the remaining WAN port they could form a loop. Returns the ports that
	 * did either: { joined: [], left: [] } */
	arrangeWan: function(layout, oldBonds, newBonds) {
		var self = this, moved = { joined: [], left: [] }, i, j, k;
		var isWan = function(p) { return self.carriesWan(layout, p); };
		var place = function(p) {
			var r = [];
			for (var n = 0; n < layout.ports.length; ++n)
				r.push(self._vlanMembership(layout.ports[n], p));
			return r.join();
		};

		for (i = 0; i < oldBonds.length; ++i) {
			var m = oldBonds[i].ports;
			if (!m.length || !isWan(m[0]))
				continue;
			/* the WAN stays with the first of them that is still bonded */
			for (k = -1, j = 0; j < m.length && k < 0; ++j)
				k = this.portBond(newBonds, m[j]);
			for (j = 0; j < m.length; ++j)
				if ((k < 0) ? (j > 0) : (this.portBond(newBonds, m[j]) != k)) {
					this._placePort(layout, m[j], null);
					moved.left.push(m[j]);
				}
		}

		for (i = 0; i < newBonds.length; ++i) {
			var wan = newBonds[i].ports.filter(isWan);
			if (!wan.length)
				continue;
			for (j = 0; j < newBonds[i].ports.length; ++j) {
				var p = newBonds[i].ports[j];
				/* a port of another WAN stays put: checkLayout() reports it */
				if (wan.indexOf(p) >= 0 || place(p) == place(wan[0]))
					continue;
				this._placePort(layout, p, wan[0]);
				moved.joined.push(p);
			}
		}
		moved.left = moved.left.filter(function(p) { return moved.joined.indexOf(p) < 0; });
		return moved;
	},

	/* '' if every bond's members share one VLAN layout, else a message.
	 * vlanPorts(i) returns vlan<i>ports. */
	checkLayout: function(bonds, vlanPorts) {
		for (var k = 0; k < bonds.length; ++k) {
			var b = bonds[k], names = [];
			for (var j = 0; j < b.ports.length; ++j)
				names.push(PortNames.getHardwareLabel(b.ports[j]));
			for (var i = 0; i <= MAX_VLAN_ID; ++i) {
				var v = vlanPorts(i), first = this._vlanMembership(v, b.ports[0]);
				for (var j = 1; j < b.ports.length; ++j)
					if (this._vlanMembership(v, b.ports[j]) != first)
						return 'bond'+k+': ports '+names.join(', ')+' must be in the same VLANs, tagged the same way (Advanced: VLAN).';
			}
		}
		return '';
	}
};
/* TOMATO64-BONDING-END */
/* TOMATO64-END */
