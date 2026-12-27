/*
	Tomato GUI
	http://www.polarcloud.com/tomato/

	For use with Tomato Firmware only.
	No part of this file may be used without permission.
*/

//	<% wlifaces(1); %>
//	<% wlbands(1); %>
//	<% nvram("wl_nband"); %>

/* BCM53XX-BEGIN */
/* 1: wl_ifaces and friends describe b43-next's mac80211 radios, 0: wl.ko's */
var mac80211 = (typeof(B43_NEXT) != 'undefined');
/* These pages only know wl.ko's radios, so with b43-next there are none to show */
if (mac80211 && /^(basic-network|basic-wfilter|advanced-(mac|vlan|wireless|wlanvifs))\.asp$/.test(myName()))
	wl_ifaces = [];
/* BCM53XX-END */
/* BCM53XX-NO-BEGIN */
var mac80211 = true;
/* BCM53XX-NO-END */

function wl_fface(uidx) {
	return wl_ifaces[uidx][1];
}

function wl_unit(uidx) {
	return wl_ifaces[uidx][2];
}

function wl_sunit(uidx) {
	return wl_ifaces[uidx][3];
}

function wl_uidx(unit) {
	for (var u = 0; u < wl_ifaces.length; ++u) {
		if (wl_ifaces[u][2] == unit) return u;
	}
	return -1;
}

function wl_ifidx(ifname) {
	for (var u = 0; u < wl_ifaces.length; ++u) {
		if (wl_ifaces[u][0] == ifname) return u;
	}
	return -1;
}

function wl_ifidxx(ifname) {
	for (var u = 0; u < wl_ifaces.length; ++u) {
		if (wl_ifaces[u][1] == ifname) return u;
	}
	return -1;
}

/* TOMATO64-BEGIN */
/* Logical phy (radio) a row reports on. An MLO access point has a row per link,
   all with the same ifname and unit, each on the radio of that link. */
function wl_radio(uidx) {
	return (wl_ifaces[uidx].length > 10) ? wl_ifaces[uidx][10] : wl_ifaces[uidx][2];
}
/* TOMATO64-END */

/* BCM53XX-BEGIN */
function wl_display_ifname(uidx) {
	if (mac80211)
		return wl_display_ifname_mac80211(uidx);
	return wl_ifaces[uidx][0]+(wl_sunit(uidx) < 0 ?
	       ' (wl'+wl_fface(uidx)+')' : '')+((wl_bands[uidx].length == 1) ?
	       ((wl_bands[uidx][0] == '1') ? ' / 5 GHz' : ' / 2.4 GHz') : ((nvram['wl'+wl_unit(uidx)+'_nband'] == 1) ?
	       ' / 5 GHz' : ' / 2.4 GHz'));
}
/* BCM53XX-END */

/* BCM53XX-NO-BEGIN */
function wl_display_ifname(uidx) {
	return wl_display_ifname_mac80211(uidx);
}
/* BCM53XX-NO-END */

/* TOMATO64-BEGIN */
function wl_display_ifname_mac80211(uidx) {
	let result = wl_ifaces[uidx][0];

	if (wl_sunit(uidx) == 0) {
		result += ' (wl' + wl_fface(uidx) + ')';
	}

	if (wl_bands[uidx].length == 1) {
		if (wl_bands[uidx][0] == '1') {
			result += ' / 5 GHz';
		} else if (wl_bands[uidx][0] == '2') {
			result += ' / 2.4 GHz';
		} else if (wl_bands[uidx][0] == '3') {
			result += ' / 6 GHz';
		}
	} else {
		if (nvram['wl' + wl_unit(uidx) + '_nband'] == 1) {
			result += ' / 5 GHz';
		} else {
			result += ' / 2.4 GHz';
		}
	}

	return result;
}
/* TOMATO64-END */
