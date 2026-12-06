<!DOCTYPE html>
<html lang="en-GB">
<head>
<meta http-equiv="content-type" content="text/html;charset=utf-8">
<meta name="robots" content="noindex,nofollow">
<title>[<% ident(); %>] Wifi</title>
<link rel="stylesheet" type="text/css" href="tomato.css?r=e8b9c6b">
<% css(); %>
<script src="isup.jsx?_http_id=<% nv(http_id); %>"></script>
<script src="tomato.js?r=e8b9c6b"></script>
<script src="wireless.js?r=e8b9c6b"></script>
<script>
//	<% nvram("wifi_sta_list,wan_sta,wifi,wifi_vht_2g,lan_ifname,t_model_name,os_version"); %>
//	<% wireless(); %>
var cprefix = 'basic_wireless';
var devices = [];
var interfaces = [];
var mode_loaded = [];
var width_loaded = [];
var channel_loaded = [];
var power_loaded = [];
var country_loaded = [];
var macTables = [];
var phy_count = (typeof wireless !== 'undefined' && typeof wireless.phy_count !== 'undefined') ? wireless.phy_count : 0;
for (let i = 0; i < phy_count; i++) {
devices.push(['phy'+i, 'phy'+i]);
mode_loaded.push(0);
width_loaded.push(0);
channel_loaded.push(0);
power_loaded.push(0);
country_loaded.push(0);
macTables.push([]);
}
var hasWirelessDevices = devices.length > 0;
var interfaceCount = [];
for (let i = 0; i < devices.length; i++) {
interfaceCount.push([eval('nvram.wifi_phy'+i+'_ifaces')]);
}
var deviceSections = [
['general', 'General Setup'],
['advanced', 'Advanced Settings']
];
var interfaceSections = [
['general', 'General Setup'],
['security', 'Wireless Security'],
['filter', 'MAC-Filter'],
['advanced', 'Advanced Settings'],
['roaming', 'WLAN Roaming']
];
var security_modes = [
['psk2', 'WPA2-PSK (strong security)'],
['sae', 'WPA3-SAE (strong security)'],
['sae-mixed', 'WPA2/WPA3-SAE Mixed Mode (strong security)'],
['psk-mixed', 'WPA-PSK/WPA2-PSK Mixed Mode (medium security)'],
['psk', 'WPA-PSK (weak security)'],
['owe', 'OWE (open network)'],
['none', 'No Encryption (open network)']
];
var ciphers = [
['auto', 'auto'],
['ccmp', 'Force CCMP (AES)'],
['ccmp256', 'Force CCMP-256 (AES)'],
['gcmp', 'Force GCMP (AES)'],
['gcmp256', 'Force GCMP-256 (AES)'],
['tkip', 'Force TKIP'],
['tkip+ccmp', 'Force TKIP and CCMP (AES)']
];
var networks = [
['br0', 'LAN0 (br0)'],
['br1', 'LAN1 (br1)'],
['br2', 'LAN2 (br2)'],
['br3', 'LAN3 (br3)'],
['br4', 'LAN4 (br4)'],
['br5', 'LAN5 (br5)'],
['br6', 'LAN6 (br6)'],
['br7', 'LAN7 (br7)'],
['', 'none']
];
const regionNames = new Intl.DisplayNames(['en'], {
type: 'region'
});
var cmdresult = '';
var cmd = null;
var cmdresult = '';
var changed = 0;
function show() {}
var bandNames = { '2g': '2.4 GHz', '5g': '5 GHz', '6g': '6 GHz' };
function mloSiblings(i) {
var s = [];
for (var k = 0; k < phy_count; ++k)
if (k != i && wireless['phy'+k+'_phyname'] == wireless['phy'+i+'_phyname'])
s.push(k);
return s;
}
function mloLinkedFrom(i) {
var r = [];
for (var p = 0; p < phy_count; ++p) {
if (p == i)
continue;
for (var j = 0; j < nvram['wifi_phy'+p+'_ifaces']; ++j) {
var t = 'phy'+p+'iface'+j;
if (nvram['wifi_'+t+'_enable'] == 1 && nvram['wifi_'+t+'_mode'] == 'ap' && nvram['wifi_'+t+'_mlo'] == 1 &&
nvram['wifi_'+t+'_mlo_links'].split(' ').indexOf(''+i) >= 0)
r.push('phy'+p+' interface '+j+' ('+escapeHTML(nvram['wifi_'+t+'_essid'])+')');
}
}
return r;
}
function displayCountry(device) {
var country = '';
var countrylist = [];
var result = cmdresult.split('\n');
countrylist.push(['', 'driver default']);
for (var i = 0; i < result.length; i++) {
if (result[i] !== "") {
var result2 = result[i].split(/\s+/);
if ((result2[0] == '*') || (result2[0] == ''))
result2.shift();
if (result2[0] !== '00')
countrylist.push([result2[0], result2[0] + ' - ' + regionNames.of(result2[0])]);
}
}
t = devices[device][0];
e = E('_wifi_'+t+'_country');
buf = '';
val = (!country_loaded[device]) ? eval('nvram["wifi_'+t+'_country"]') : e.value;
for (i = 0; i < countrylist.length; ++i)
buf += '<option value="' + countrylist[i][0] + '"' + ((countrylist[i][0] == val) ? ' selected="selected"' : '') + '>' + countrylist[i][1] + '<\/option>';
e = E('__wifi_'+t+'_country');
buf = '<select name="wifi_'+t+'_country" onchange="verifyFields(this, 1)" id = "_wifi_'+t+'_country">' + buf + '<\/select>';
elem.setInnerHTML(e, buf);
country_loaded[device] = 1;
cmdresult = '';
}
function refreshCountry(device) {
var cmd = new XmlHttp();
cmd.onCompleted = function(text, xml) {
eval(text);
displayCountry(device);
}
cmd.onError = function(x) {
cmdresult = 'ERROR: ' + x;
displayCountry(device);
}
var c = 'iwinfo '+wireless['phy'+device+'_phyname']+' countrylist';
cmd.post('shell.cgi', 'action=execute&command=' + escapeCGI(c.replace(/\r/g, '')));
}
function displayPower(device) {
var powerDisplay = '';
var powerlist = [];
var result = cmdresult.split('\n');
powerlist.push(['', 'driver default']);
for (var i = 0; i < result.length; i++) {
if (result[i] !== "") {
var result2 = result[i].split(/\s+/);
if ((result2[0] == '*') || (result2[0] == ''))
result2.shift();
if (result2.length >= 5) {
powerDisplay = result2[0] + ' ' + result2[1] + ' ' + result2[2] + result2[3] + ' ' + result2[4];
} else {
powerDisplay = result2[0] + ' ' + result2[1] + ' ' + result2[2] + ' ' + result2[3];
}
powerlist.push([result2[0], powerDisplay]);
}
}
t = devices[device][0];
e = E('_wifi_'+t+'_power');
buf = '';
val = (!power_loaded[device]) ? eval('nvram["wifi_'+t+'_power"]') : e.value;
for (i = 0; i < powerlist.length; ++i)
buf += '<option value="' + powerlist[i][0] + '"' + ((powerlist[i][0] == val) ? ' selected="selected"' : '') + '>' + powerlist[i][1] + '<\/option>';
e = E('__wifi_'+t+'_power');
buf = '<select name="wifi_'+t+'_power" onchange="verifyFields(this, 1)" id = "_wifi_'+t+'_power">' + buf + '<\/select>';
elem.setInnerHTML(e, buf);
power_loaded[device] = 1;
cmdresult = '';
}
function refreshPower(device) {
var cmd = new XmlHttp();
cmd.onCompleted = function(text, xml) {
eval(text);
displayPower(device);
}
cmd.onError = function(x) {
cmdresult = 'ERROR: ' + x;
displayPower(device);
}
var c = 'wltxpower '+device;
cmd.post('shell.cgi', 'action=execute&command=' + escapeCGI(c.replace(/\r/g, '')));
}
var bonding5g = {
80:  [[36,40,44,48],[52,56,60,64],[100,104,108,112],[116,120,124,128],[132,136,140,144],[149,153,157,161],[165,169,173,177]],
160: [[36,40,44,48,52,56,60,64],[100,104,108,112,116,120,124,128],[149,153,157,161,165,169,173,177]]
};
function bondingGroups(chan, width, band) {
if (band == '5g') {
var groups = bonding5g[width];
if (!groups)
return [];
for (var g = 0; g < groups.length; g++)
if (groups[g].indexOf(chan) >= 0)
return [groups[g]];
return [];
}
if (band == '6g') {
if (((chan - 1) % 4) != 0)
return [];
var n = width / 20;                 
var idx = (chan - 1) / 4;           
var bases = [];
if (width == 320) {                     
bases.push(Math.floor(idx / 16) * 16);              
if (idx >= 8)
bases.push(8 + Math.floor((idx - 8) / 16) * 16); 
} else {
bases.push(Math.floor(idx / n) * n);
}
var out = [];
for (var bi = 0; bi < bases.length; bi++) {
var grp = [];
for (var k = 0; k < n; k++)
grp.push((bases[bi] + k) * 4 + 1);
out.push(grp);
}
return out;
}
return [];                              
}
function channelValidForWidth(rec, width, band, avail) {
if (!width || width <= 20)
return true;                            
if (width == 40)
return !(rec.no40m && rec.no40p);       
if (band == '2g')
return true;                            
var candidates = bondingGroups(rec.num, width, band);
if (!candidates.length)
return false;
for (var c = 0; c < candidates.length; c++) {
var grp = candidates[c], ok = true;
for (var k = 0; k < grp.length; k++)
if (!avail[grp[k]]) {
ok = false;
break;
}
if (ok)
return true;                    
}
return false;
}
function displayChannels(device) {
var channel = '';
var channels = [];
var result = cmdresult.split('\n');
var dev = devices[device][0];
var selectedBand = E('_wifi_'+dev+'_band').value;
var widthEl = E('_wifi_'+dev+'_width');
var width = (widthEl && !widthEl.disabled) ? parseInt(widthEl.value) : 20;
if (!width)
width = 20;
var raw = [];
var avail = {};
for (var i = 0; i < result.length; i++) {
if (result[i] !== "") {
var result2 = result[i].split(/\s+/);
if ((result2[0] == '*') || (result2[0] == ''))
result2.shift();
var freq = parseFloat(result2[0]);
var channelBand;
if (freq < 3)
channelBand = '2g';
else if (freq < 5.9)
channelBand = '5g';
else
channelBand = '6g';
if (channelBand !== selectedBand)
continue;
channel = result2[6].substring(0, result2[6].length - 1);
raw.push({
num: parseInt(channel),
label: channel + ' (' + result2[0] + ' ' + result2[4].substring(0, result2[4].length - 1) + ')',
no40m: result[i].indexOf('NO_HT40-') >= 0,
no40p: result[i].indexOf('NO_HT40+') >= 0
});
avail[parseInt(channel)] = 1;
}
}
channels.push(['auto', 'auto']);
for (var i = 0; i < raw.length; i++) {
if (channelValidForWidth(raw[i], width, selectedBand, avail))
channels.push([raw[i].num, raw[i].label]);
}
t = devices[device][0];
e = E('_wifi_'+t+'_channel');
buf = '';
val = (!channel_loaded[device] || (e.value + '' == '')) ? eval('nvram["wifi_'+t+'_channel"]') : e.value;
for (i = 0; i < channels.length; ++i)
buf += '<option value="' + channels[i][0] + '"' + ((channels[i][0] == val) ? ' selected="selected"' : '') + '>' + channels[i][1] + '<\/option>';
e = E('__wifi_'+t+'_channel');
buf = '<select name="wifi_'+t+'_channel" onchange="verifyFields(this, 1)" id = "_wifi_'+t+'_channel">' + buf + '<\/select>';
elem.setInnerHTML(e, buf);
channel_loaded[device] = 1;
cmdresult = '';
}
function refreshChannels(device) {
var cmd = new XmlHttp();
cmd.onCompleted = function(text, xml) {
eval(text);
displayChannels(device);
}
cmd.onError = function(x) {
cmdresult = 'ERROR: ' + x;
displayChannels(device);
}
var c = 'iwinfo '+wireless['phy'+device+'_phyname']+' freqlist';
cmd.post('shell.cgi', 'action=execute&command=' + escapeCGI(c.replace(/\r/g, '')));
}
function refreshModes(device) {
var m = [];
t = devices[device][0];
if (device >= devices.length)
return;
var bandselect = document.getElementById('_wifi_'+t+'_band');
var selected = bandselect.value;
//htmodes=[['legacy','Legacy'],['n','N'],['ac','AC'],['ax','AX']];
if (selected == '2g') {
m.push(['legacy', 'Legacy']);
if (eval('wireless.'+t+'_2G_ht') == 1) m.push(['n', 'N']);
if (eval('wireless.'+t+'_2G_he') == 1) m.push(['ax', 'AX']);
if (eval('wireless.'+t+'_2G_eht') == 1) m.push(['be', 'BE']);
}
if (selected == '5g') {
m.push(['legacy', 'Legacy']);
if (eval('wireless.'+t+'_5G_ht') == 1) m.push(['n', 'N']);
if (eval('wireless.'+t+'_5G_vht') == 1) m.push(['ac', 'AC']);
if (eval('wireless.'+t+'_5G_he') == 1) m.push(['ax', 'AX']);
if (eval('wireless.'+t+'_5G_eht') == 1) m.push(['be', 'BE']);
}
if (selected == '6g') {
if (eval('wireless.'+t+'_6G_ht') == 1) m.push(['n', 'N']);
if (eval('wireless.'+t+'_6G_vht') == 1) m.push(['ac', 'AC']);
if (eval('wireless.'+t+'_6G_he') == 1) m.push(['ax', 'AX']);
if (eval('wireless.'+t+'_6G_eht') == 1) m.push(['be', 'BE']);
}
e = E('_wifi_'+t+'_mode');
buf = '';
val = (!mode_loaded[device] || (e.value + '' == '')) ? eval('nvram["wifi_'+t+'_mode"]') : e.value;
for (i = 0; i < m.length; ++i)
buf += '<option value="' + m[i][0] + '"' + ((m[i][0] == val) ? ' selected="selected"' : '') + '>' + m[i][1] + '<\/option>';
e = E('__wifi_'+t+'_mode');
buf = '<select name="wifi_'+t+'_mode" onchange="verifyFields(this, 1)" id = "_wifi_'+t+'_mode">' + buf + '<\/select>';
elem.setInnerHTML(e, buf);
mode_loaded[device] = 1;
}
function refreshWidths(device) {
var w = [];
var bandselect = document.getElementById('_wifi_'+t+'_band');
var band = bandselect.value;
var widthselect = document.getElementById('_wifi_'+t+'_mode');
var mode = widthselect.value;
t = devices[device][0]+'_'+band.toUpperCase();
if (mode == 'legacy') {}
if (mode == 'n') {
if (eval('wireless.'+t+'_HT20') == 1) w.push(['20', '20 MHz']);
if (eval('wireless.'+t+'_HT40') == 1) w.push(['40', '40 MHz']);
}
if (mode == 'ac') {
if (eval('wireless.'+t+'_VHT20') == 1) w.push(['20', '20 MHz']);
if (eval('wireless.'+t+'_VHT40') == 1) w.push(['40', '40 MHz']);
if (eval('wireless.'+t+'_VHT80') == 1) w.push(['80', '80 MHz']);
if (eval('wireless.'+t+'_VHT160') == 1) w.push(['160', '160 MHz']);
}
if (mode == 'ax') {
if (eval('wireless.'+t+'_HE20') == 1) w.push(['20', '20 MHz']);
if (eval('wireless.'+t+'_HE40') == 1) w.push(['40', '40 MHz']);
if (eval('wireless.'+t+'_HE80') == 1) w.push(['80', '80 MHz']);
if (eval('wireless.'+t+'_HE160') == 1) w.push(['160', '160 MHz']);
}
if (mode == 'be') {
if (eval('wireless.'+t+'_EHT20') == 1) w.push(['20', '20 MHz']);
if (eval('wireless.'+t+'_EHT40') == 1) w.push(['40', '40 MHz']);
if (eval('wireless.'+t+'_EHT80') == 1) w.push(['80', '80 MHz']);
if (eval('wireless.'+t+'_EHT160') == 1) w.push(['160', '160 MHz']);
if (eval('wireless.'+t+'_EHT320') == 1) w.push(['320', '320 MHz']);
}
u = devices[device][0];
e = E('_wifi_'+u+'_width');
buf = '';
val = (!width_loaded[device] || (e.value + '' == '')) ? eval('nvram["wifi_'+u+'_width"]') : e.value;
for (i = 0; i < w.length; ++i)
buf += '<option value="' + w[i][0] + '"' + ((w[i][0] == val) ? ' selected="selected"' : '') + '>' + w[i][1] + '<\/option>';
e = E('__wifi_'+u+'_width');
buf = '<select name="wifi_'+u+'_width" onchange="verifyFields(this, 1)" id = "_wifi_'+u+'_width">' + buf + '<\/select>';
elem.setInnerHTML(e, buf);
width_loaded[device] = 1;
}
function verifyFields(focused, quiet) {
var b;
if (!hasWirelessDevices) {
return 1;
}
for (var i = 0; i < devices.length; ++i) {
refreshModes(i);
refreshWidths(i);
refreshChannels(i);
refreshPower(i);
refreshCountry(i);
t = devices[i][0];
// hide legacy b rates when not a 2G device
b = E('_f_wifi_'+t+'_brates');
if ((typeof eval('wireless.phy'+i+'_2G') === 'undefined') || E('_wifi_'+t+'_band').value != '2g') {
b.disabled = 1;
PR(b).style.display = 'none';
} else {
b.disabled = 0;
PR(b).style.display = '';
}
// 2.4 GHz VHT: mt76 radios only, and hostapd only sends VHT IEs in AX/BE mode
b = E('_f_wifi_'+t+'_vht2g');
if ((wireless['phy'+i+'_mt76'] == 1) && (E('_wifi_'+t+'_band').value == '2g') &&
((E('_wifi_'+t+'_mode').value == 'ax') || (E('_wifi_'+t+'_mode').value == 'be'))) {
b.disabled = 0;
PR(b).style.display = '';
} else {
b.disabled = 1;
PR(b).style.display = 'none';
}
if (focused && (focused.id == '_f_wifi_'+t+'_vht2g')) {
for (var k = 0; k < devices.length; ++k)
E('_f_wifi_'+devices[k][0]+'_vht2g').checked = focused.checked;
}
// hide width when enabling legacy mode for 2G devices
b = E('_wifi_'+t+'_width');
if ((E('_wifi_'+t+'_band').value == '2g') && (E('_wifi_'+t+'_mode').value == 'legacy')) {
b.disabled = 1;
PR(b).style.display = 'none';
} else {
b.disabled = 0;
PR(b).style.display = '';
}
for (var j = 0; j < interfaceCount[i]; ++j) {
t = 'phy'+i+'iface'+j;
var iface_mode = E('_wifi_'+t+'_mode').value;
// ESSID row: relabel to "Mesh ID" in mesh mode, restore in other modes
var essid_el = E('_wifi_'+t+'_essid');
var essid_row = PR(essid_el);
if (essid_row) {
var title_cell = essid_row.querySelector('td.title') || essid_row.cells[0];
if (title_cell) title_cell.textContent = (iface_mode == 'mesh') ? 'Mesh ID' : 'ESSID';
}
// General tab: show/hide fields per mode
b = E('_wifi_'+t+'_bssid');
c = E('_wifi_'+t+'_network');
d = E('_f_wifi_'+t+'_hidden');
e = E('_f_wifi_'+t+'_wmm');
f = E('_f_wifi_'+t+'_uapsd');
// BSSID: sta and bridge only
var show_bssid = (iface_mode == 'sta' || iface_mode == 'bridge');
b.disabled = show_bssid ? 0 : 1;
PR(b).style.display = show_bssid ? '' : 'none';
// Network/bridge: ap, bridge, mesh (not sta — sta uses routing)
var show_network = (iface_mode == 'ap' || iface_mode == 'bridge' || iface_mode == 'mesh');
c.disabled = show_network ? 0 : 1;
PR(c).style.display = show_network ? '' : 'none';
// Hide ESSID, WMM, U-APSD: AP only
var ap_only = (iface_mode == 'ap');
d.disabled = ap_only ? 0 : 1;
PR(d).style.display = ap_only ? '' : 'none';
e.disabled = ap_only ? 0 : 1;
PR(e).style.display = ap_only ? '' : 'none';
// U-APSD: visible only when AP mode and WMM is checked
if (ap_only && e.checked) {
f.disabled = 0;
PR(f).style.display = '';
} else {
f.disabled = 1;
PR(f).style.display = 'none';
}
// Advanced tab: isolate and br_isolate are AP-only; mesh fields are mesh-only
var adv_isolate = E('_f_wifi_'+t+'_isolate');
var adv_br_isolate = E('_f_wifi_'+t+'_br_isolate');
var adv_mesh_fwding = E('_f_wifi_'+t+'_mesh_fwding');
var adv_mesh_rssi = E('_wifi_'+t+'_mesh_rssi_threshold');
adv_isolate.disabled = ap_only ? 0 : 1;
PR(adv_isolate).style.display = ap_only ? '' : 'none';
adv_br_isolate.disabled = ap_only ? 0 : 1;
PR(adv_br_isolate).style.display = ap_only ? '' : 'none';
var is_mesh = (iface_mode == 'mesh');
adv_mesh_fwding.disabled = is_mesh ? 0 : 1;
PR(adv_mesh_fwding).style.display = is_mesh ? '' : 'none';
adv_mesh_rssi.disabled = is_mesh ? 0 : 1;
PR(adv_mesh_rssi).style.display = is_mesh ? '' : 'none';
// === Roaming tab (802.11r / 11k / 11v): AP-only, encryption-gated ===
var enc_val = E('_wifi_'+t+'_encryption').value;
var r_enc_allowed = (enc_val == 'wpa2' || enc_val == 'wpa3' || enc_val == 'wpa3-mixed' ||
enc_val == 'wpa3-192' || enc_val == 'psk2' || enc_val == 'psk-mixed' ||
enc_val == 'sae' || enc_val == 'sae-mixed');
var r_psk = (enc_val == 'psk2' || enc_val == 'psk-mixed');
var r_enabled = E('_f_wifi_'+t+'_ieee80211r').checked;
var k_enabled = E('_f_wifi_'+t+'_ieee80211k').checked;
function _roamShow(id, show) {
var el = E(id);
if (!el) return;
el.disabled = show ? 0 : 1;
PR(el).style.display = show ? '' : 'none';
}
// 11r flag itself
_roamShow('_f_wifi_'+t+'_ieee80211r', ap_only && r_enc_allowed);
var r_show = ap_only && r_enc_allowed && r_enabled;
_roamShow('_wifi_'+t+'_nasid', r_show);
_roamShow('_wifi_'+t+'_mobility_domain', r_show);
_roamShow('_wifi_'+t+'_reassociation_deadline', r_show);
_roamShow('_wifi_'+t+'_ft_over_ds', r_show);
_roamShow('_f_wifi_'+t+'_ft_psk_generate_local', r_show && r_psk);
_roamShow('_wifi_'+t+'_r0_key_lifetime', r_show);
_roamShow('_wifi_'+t+'_r1_key_holder', r_show);
_roamShow('_f_wifi_'+t+'_pmk_r1_push', r_show);
_roamShow('_wifi_'+t+'_r0kh', r_show);
_roamShow('_wifi_'+t+'_r1kh', r_show);
// 11k
_roamShow('_f_wifi_'+t+'_ieee80211k', ap_only);
_roamShow('_f_wifi_'+t+'_rrm_neighbor_report', ap_only && k_enabled);
_roamShow('_f_wifi_'+t+'_rrm_beacon_report', ap_only && k_enabled);
// 11v
_roamShow('_wifi_'+t+'_time_advertisement', ap_only);
var tadv = E('_wifi_'+t+'_time_advertisement').value;
_roamShow('_wifi_'+t+'_time_zone', ap_only && tadv == '2');
_roamShow('_f_wifi_'+t+'_wnm_sleep_mode', ap_only);
_roamShow('_f_wifi_'+t+'_wnm_sleep_mode_no_keys', ap_only);
_roamShow('_f_wifi_'+t+'_bss_transition', ap_only);
_roamShow('_f_wifi_'+t+'_proxy_arp', ap_only);
// MLO: AP only, links shown only while MLO is checked
var mlo_el = E('_f_wifi_'+t+'_mlo');
if (mlo_el) {
_roamShow('_f_wifi_'+t+'_mlo', ap_only);
var mlo_sib = mloSiblings(i);
for (var m = 0; m < mlo_sib.length; ++m)
_roamShow('_f_wifi_'+t+'_mlo_link'+mlo_sib[m], ap_only && mlo_el.checked);
}
// Rebuild encryption dropdown: mesh restricts to SAE or open only
var enc_sel = E('_wifi_'+t+'_encryption');
var current_enc = enc_sel.value;
var enc_options = is_mesh
? [['sae','WPA3-SAE (recommended)'],['none','No Encryption (open)']]
: security_modes;
var enc_buf = '';
for (var m = 0; m < enc_options.length; ++m) {
enc_buf += '<option value="' + enc_options[m][0] + '"' +
((enc_options[m][0] == current_enc) ? ' selected' : '') +
'>' + enc_options[m][1] + '<\/option>';
}
enc_sel.innerHTML = enc_buf;
if (is_mesh && current_enc != 'sae' && current_enc != 'none') {
enc_sel.value = 'none';
}
// show the cipher option only for relevant modes
b = E('_wifi_'+t+'_cipher');
if ((E('_wifi_'+t+'_encryption').value == 'psk2') || (E('_wifi_'+t+'_encryption').value == 'psk-mixed') || (E('_wifi_'+t+'_encryption').value == 'psk')) {
b.disabled = 0;
PR(b).style.display = '';
} else {
b.disabled = 1;
PR(b).style.display = 'none';
}
// show the key (password) field option only for relevant modes
b = E('_wifi_'+t+'_key');
c = E('_f_wifi_'+t+'_psk_random1');
if ((E('_wifi_'+t+'_encryption').value == 'psk2') || (E('_wifi_'+t+'_encryption').value == 'sae') || (E('_wifi_'+t+'_encryption').value == 'sae-mixed') ||
(E('_wifi_'+t+'_encryption').value == 'psk-mixed') || (E('_wifi_'+t+'_encryption').value == 'psk')) {
b.disabled = 0;
PR(b).style.display = '';
c.disabled = 0;
PR(c).style.display = '';
} else {
b.disabled = 1;
PR(b).style.display = 'none';
c.disabled = 1;
PR(c).style.display = 'none';
}
// show mac filter table for relevant modes
b = E('table_'+t+'_maclist');
if ((E('_wifi_'+t+'_macfilter').value == 'allow') || (E('_wifi_'+t+'_macfilter').value == 'deny')) {
b.disabled = 0;
PR(b).style.display = '';
} else {
b.disabled = 1;
PR(b).style.display = 'none';
}
for (var k = 0; k <= MAX_BRIDGE_ID; ++k) {
n = (k == 0 ? '' : k);
if (eval('nvram.lan'+n+'_ifname.length') < 1) {
E('_wifi_'+t+'_network').options[k].disabled = 1;
}
}
}
}
var ok = 1
for (var i = 0; i < devices.length; ++i) {
for (var j = 0; j < interfaceCount[i]; ++j) {
t = 'phy'+i+'iface'+j;
if (E('_f_wifi_'+t+'_enable').checked) {
if (E('_wifi_'+t+'_essid').value.length == 0 ) {
ferror.set(E('_wifi_'+t+'_essid'), 'ESSID cannot be empty', quiet || !ok);
ok = 0;
} else {
ferror.clear(E('_wifi_'+t+'_essid'));
}
if ((E('_wifi_'+t+'_bssid').value.length > 0 ) && (E('_wifi_'+t+'_mode').value == "sta" ) && (!v_mac(E('_wifi_'+t+'_bssid'),quiet))) {
ok = 0;
} else {
ferror.clear(E('_wifi_'+t+'_bssid'));
}
if (((E('_wifi_'+t+'_encryption').value == 'psk2') || (E('_wifi_'+t+'_encryption').value == 'sae') || (E('_wifi_'+t+'_encryption').value == 'sae-mixed') ||
(E('_wifi_'+t+'_encryption').value == 'psk-mixed') || (E('_wifi_'+t+'_encryption').value == 'psk')) && (E('_wifi_'+t+'_key').value.length < 8)) {
ferror.set(E('_wifi_'+t+'_key'), 'Key must be at least 8 characters', quiet || !ok);
ok = 0;
} else {
ferror.clear(E('_wifi_'+t+'_key'));
}
var mlo_el = E('_f_wifi_'+t+'_mlo');
ferror.clear(mlo_el);
ferror.clear(E('_wifi_'+t+'_encryption'));
if (mlo_el && !mlo_el.disabled && mlo_el.checked) {
var mlo_phys = [i];
var mlo_sib = mloSiblings(i);
for (var m = 0; m < mlo_sib.length; ++m)
if (E('_f_wifi_'+t+'_mlo_link'+mlo_sib[m]).checked)
mlo_phys.push(mlo_sib[m]);
var mlo_enc = E('_wifi_'+t+'_encryption').value;
var mlo_not_be = mlo_phys.filter(function(p) { return E('_wifi_phy'+p+'_mode').value != 'be'; });
if (mlo_phys.length < 2) {
ferror.set(mlo_el, 'Select at least one other radio to link with MLO', quiet || !ok);
ok = 0;
} else if (mlo_not_be.length > 0) {
ferror.set(mlo_el, 'MLO requires mode BE on every linked radio (check phy'+mlo_not_be.join(', phy')+')', quiet || !ok);
ok = 0;
} else if (mlo_enc != 'sae' && mlo_enc != 'owe') {
ferror.set(E('_wifi_'+t+'_encryption'), 'MLO requires WPA3-SAE or OWE encryption', quiet || !ok);
ok = 0;
}
}
} else {
ferror.clear(E('_wifi_'+t+'_essid'));
ferror.clear(E('_wifi_'+t+'_bssid'));
ferror.clear(E('_wifi_'+t+'_key'));
ferror.clear(E('_f_wifi_'+t+'_mlo'));
ferror.clear(E('_wifi_'+t+'_encryption'));
}
}
}
changed = 1;
return ok;
}
function tabSelect(name) {
if (!hasWirelessDevices) {
return;
}
tabHigh(name);
for (var i = 0; i < devices.length; ++i) {
elem.display(devices[i][0]+'-tab', (name == devices[i][0]));
elem.display('phy'+i+'-interface-tab', (name == devices[i][0]));
}
cookie.set('wireless_device', name);
}
function deviceSectSelect(tab, deviceSection) {
for (var i = 0; i < deviceSections.length; ++i) {
if (deviceSection == deviceSections[i][0]) {
elem.addClass(devices[tab][0]+'-'+deviceSections[i][0]+'-tab', 'active');
elem.display(devices[tab][0]+'-'+deviceSections[i][0], true);
} else {
elem.removeClass(devices[tab][0]+'-'+deviceSections[i][0]+'-tab', 'active');
elem.display(devices[tab][0]+'-'+deviceSections[i][0], false);
}
}
cookie.set('wireless'+tab+'_deviceSection', deviceSection);
}
function interfaceSelect(tab, my_interface) {
for (var i = 0; i < interfaces.length; ++i) {
if (my_interface == interfaces[i][0]) {
elem.addClass(my_interface+'-tab', 'active');
elem.display(my_interface, true);
} else {
if (interfaces[i][0].charAt(3) == tab) {
elem.removeClass(interfaces[i][0]+'-tab', 'active');
elem.display(interfaces[i][0], false);
}
}
}
cookie.set('wireless'+tab+'_interface', my_interface);
}
function interfaceSectSelect(device, interface_num, category) {
for (var i = 0; i < devices.length; ++i) {
for (var j = 0; j < interfaceCount[i]; ++j) {
for (var k = 0; k < interfaceSections.length; ++k) {
if ((i == device) && (j == interface_num)) {
if (interfaceSections[k][0] == interfaceSections[category][0]) {
elem.addClass('phy'+device+'iface'+interface_num+'-'+interfaceSections[category][0]+'-tab', 'active');
elem.display('phy'+device+'iface'+interface_num+'-'+interfaceSections[category][0], true);
} else {
elem.removeClass('phy'+device+'iface'+interface_num+'-'+interfaceSections[k][0]+'-tab', 'active');
elem.display('phy'+device+'iface'+interface_num+'-'+interfaceSections[k][0], false);
}
}
}
}
}
cookie.set('wireless'+device+'_interface'+interface_num, category);
}
function addInterface(device) {
if (changed == 0 || (changed == 1 && confirm("Any unsaved changes will be lost, continue?"))) {
var fom = E('t_iface');
for (var i = 0; i < devices.length; i++) {
if (i == device) {
fom['wifi_phy'+i+'_ifaces'].value = +eval('nvram["wifi_phy"+i+"_ifaces"]') + +1;
cookie.set('wireless'+device+'_interface', 'phy'+device+'iface'+(Number(nvram["wifi_phy"+i+"_ifaces"])));
} else {
fom['wifi_phy'+i+'_ifaces'].value = eval('nvram["wifi_phy"+i+"_ifaces"]');
}
}
form.submit(fom, 0);
}
}
function removeInterface(device) {
if (changed == 0 || (changed == 1 && confirm("Any unsaved changes will be lost, continue?"))) {
var fom = E('t_iface');
for (var i = 0; i < devices.length; i++) {
if (i == device) {
fom['wifi_phy'+i+'_ifaces'].value = +eval('nvram["wifi_phy"+i+"_ifaces"]') - +1;
cookie.set('wireless'+device+'_interface', 'phy'+device+'iface'+(Number(nvram["wifi_phy"+i+"_ifaces"]) - 2));
} else {
fom['wifi_phy'+i+'_ifaces'].value = eval('nvram["wifi_phy"+i+"_ifaces"]');
}
}
form.submit(fom, 0);
}
}
function save_pre() {
if (!verifyFields(null, 0))
return 0;
return 1;
}
function save(nomsg) {
if (!hasWirelessDevices) return;
if (!save_pre()) return;
if (!nomsg) show(); 
var fom = E('t_fom');
var sta_list = "";
var vht2g = (nvram['wifi_vht_2g'] == 1) ? 1 : 0;
for (var i = 0; i < devices.length; i++) {
var c = E('_f_wifi_'+devices[i][0]+'_vht2g');
if (!c.disabled)
vht2g = c.checked ? 1 : 0;
}
E('wifi_vht_2g').value = vht2g;
for (var i = 0; i < devices.length; i++) {
t = devices[i][0];
E('wifi_'+t+'_brates').value = E('_f_wifi_'+t+'_brates').checked ? 1 : "";
E('wifi_'+t+'_noscan').value = E('_f_wifi_'+t+'_noscan').checked ? 1 : "";
for (var j = 0; j < interfaceCount[i]; j++) {
t = 'phy'+i+'iface'+j;
E('wifi_'+t+'_enable').value = E('_f_wifi_'+t+'_enable').checked ? 1 : 0;
E('wifi_'+t+'_hidden').value = E('_f_wifi_'+t+'_hidden').checked ? 1 : "";
E('wifi_'+t+'_wmm').value = E('_f_wifi_'+t+'_wmm').checked ? 1 : 0;
E('wifi_'+t+'_uapsd').value = E('_f_wifi_'+t+'_uapsd').checked ? 1 : 0;
E('wifi_'+t+'_isolate').value = E('_f_wifi_'+t+'_isolate').checked ? 1 : "";
E('wifi_'+t+'_br_isolate').value = E('_f_wifi_'+t+'_br_isolate').checked ? 1 : "";
E('wifi_'+t+'_mesh_fwding').value = E('_f_wifi_'+t+'_mesh_fwding').checked ? 1 : 0;
E('wifi_'+t+'_ieee80211r').value = E('_f_wifi_'+t+'_ieee80211r').checked ? 1 : 0;
E('wifi_'+t+'_ft_psk_generate_local').value = E('_f_wifi_'+t+'_ft_psk_generate_local').checked ? 1 : 0;
E('wifi_'+t+'_pmk_r1_push').value = E('_f_wifi_'+t+'_pmk_r1_push').checked ? 1 : 0;
E('wifi_'+t+'_ieee80211k').value = E('_f_wifi_'+t+'_ieee80211k').checked ? 1 : 0;
E('wifi_'+t+'_rrm_neighbor_report').value = E('_f_wifi_'+t+'_rrm_neighbor_report').checked ? 1 : 0;
E('wifi_'+t+'_rrm_beacon_report').value = E('_f_wifi_'+t+'_rrm_beacon_report').checked ? 1 : 0;
E('wifi_'+t+'_wnm_sleep_mode').value = E('_f_wifi_'+t+'_wnm_sleep_mode').checked ? 1 : 0;
E('wifi_'+t+'_wnm_sleep_mode_no_keys').value = E('_f_wifi_'+t+'_wnm_sleep_mode_no_keys').checked ? 1 : 0;
E('wifi_'+t+'_bss_transition').value = E('_f_wifi_'+t+'_bss_transition').checked ? 1 : 0;
E('wifi_'+t+'_proxy_arp').value = E('_f_wifi_'+t+'_proxy_arp').checked ? 1 : 0;
var mlo_el = E('_f_wifi_'+t+'_mlo');
var mlo_links = [];
if (mlo_el) {
var mlo_sib = mloSiblings(i);
for (var m = 0; m < mlo_sib.length; ++m)
if (E('_f_wifi_'+t+'_mlo_link'+mlo_sib[m]).checked)
mlo_links.push(mlo_sib[m]);
}
E('wifi_'+t+'_mlo').value = (mlo_el && !mlo_el.disabled && mlo_el.checked) ? 1 : 0;
E('wifi_'+t+'_mlo_links').value = mlo_links.join(' ');
var r0kh_el = E('_wifi_'+t+'_r0kh');
if (r0kh_el) r0kh_el.value = r0kh_el.value.split(/\r?\n/).filter(function(s){return s.length>0;}).join('>');
var r1kh_el = E('_wifi_'+t+'_r1kh');
if (r1kh_el) r1kh_el.value = r1kh_el.value.split(/\r?\n/).filter(function(s){return s.length>0;}).join('>');
var macdata = macTables[i][j].getAllData();
var macs = '';
for (k = 0; k < macdata.length; k++) {
macs += macdata[k].join('<')+'>';
}
E('wifi_'+t+'_maclist').value = macs;
if (((E('_wifi_'+t+'_mode').value == "sta") || (E('_wifi_'+t+'_mode').value == "bridge")) && (E('_f_wifi_'+t+'_enable').checked)) {
if (E('_wifi_'+t+'_ifname').value != "") {
sta_list += ' ' + E('_wifi_'+t+'_ifname').value;
} else {
sta_list += ' phy'+i+'-sta'+j;
}
E('wifi_sta_list').value = sta_list.trim();
}
}
}
// We don't have a gui element for these so set the hidden element to it's nvram value
// If we renamed/destroyed a station that was used by a wan we will modify its value below
E('wan_sta').value  = nvram['wan_sta'];
E('wan2_sta').value = nvram['wan2_sta'];
E('wan3_sta').value = nvram['wan3_sta'];
E('wan4_sta').value = nvram['wan4_sta'];
if (E('wifi_sta_list').value.length > 0) {
// check if we've renamed/destroyed a station that a wan was using
// if so, set wanX_sta = ""
const wan_list = ["wan_sta", "wan2_sta", "wan3_sta", "wan4_sta"];
const station_list = E('wifi_sta_list').value.split(" ");
for (var i = 0; i < wan_list.length; i++) {
if (nvram[wan_list[i]].length > 0) {
for (var j = 0; j < station_list.length; j++) {
if (nvram[wan_list[i]] == station_list[j]) {
break;
}
if (j == (station_list.length -1)) {
E(wan_list[i]).value = "";
}
}
}
}
fom._service.value = '*';
} else {
fom._service.value = 'wifi-reload';
}
if (vht2g != ((nvram['wifi_vht_2g'] == 1) ? 1 : 0) &&
confirm("Your settings will be saved. A reboot is required for the 256-QAM (VHT) setting to take effect. Reboot now? (Cancel: reboot later)")) {
fom._reboot.value = 1;
form.submit(fom, 0);
}
else
form.submit(fom, 1);
changed = 0;
}
function earlyInit() {
if (!hasWirelessDevices) {
return;
}
tabSelect(cookie.get('wireless_device') || devices[0][0]);
for (var i = 0; i < devices.length; ++i) {
deviceSectSelect(i, cookie.get('wireless'+i+'_deviceSection') || deviceSections[0][0]);
interfaceSelect(i, cookie.get('wireless'+i+'_interface') || 'phy'+i+'iface0');
for (var j = 0; j < interfaceCount[i]; ++j) {
macTables[i].push(new MacGrid());
macTables[i][j].init('table_phy'+i+'iface'+j+'_maclist','sort',0,[
{ type: 'text', maxlen: 17 },
{ type: 'text', maxlen: 48 }]);
macTables[i][j].headerSet(['MAC Address','Description']);
var nv = nvram['wifi_phy'+i+'iface'+j+'_maclist'].split('>');
for (var m = 0; m < nv.length; m++) {
var t = nv[m].split('<');
if (t.length == 2) {
macTables[i][j].insertData(-1, t);
}
}
macTables[i][j].showNewEditor();
macTables[i][j].resetNewEditor();
for (var k = 0; k < interfaceSections.length; ++k) {
interfaceSectSelect(i, j, cookie.get('wireless'+i+'_interface'+j, k) || 0);
}
}
}
//	show();
verifyFields(null, 1);
changed = 0;
cookie.set('addmac', '', 0);
}
function init() {
if (((c = cookie.get(cprefix + '_notes_vis')) != null) && (c == '1'))
toggleVisibility(cprefix, "notes");
up.initPage(250, 5);
}
function MacGrid() {return this;}
MacGrid.prototype = new TomatoGrid;
MacGrid.prototype.fieldValuesToData = function(row) {
var f = fields.getAll(row);
var r = [f[0].value, f[1].value];
return r;
}
MacGrid.prototype.verifyFields = function(row, quiet) {
var f;
f = fields.getAll(row);
return v_mac(f[0], quiet) && v_nodelim(f[1], quiet, 'Description', 1);
}
MacGrid.prototype.resetNewEditor = function() {
var f, c, n;
f = fields.getAll(this.newEditor);
ferror.clearAll(f);
if ((c = cookie.get('addmac')) != null) {
c = c.split(',');
if (c.length == 2) {
f[0].value = c[0];
f[1].value = c[1];
return;
}
}
f[0].value = mac_null;
f[1].value = '';
}
function macListBackup(i, j) {
var t = 'phy'+i+'iface'+j;
var gridId = 'table_'+t+'_maclist';
var grid = E(gridId).gridObj;
var b = { nextpage: 'basic_wireless', grids: {} };
b.grids[gridId] = grid.getAllData();
var model = (nvram.t_model_name || 'unknown').replace(/[^a-zA-Z0-9_\-\.]+/g, '_');
var v = nvram.os_version || 'unknown';
var vm = v.match(/\d{4}\.\d+/);
var version = (vm ? vm[0] : v).replace(/[^a-zA-Z0-9_\-\.]+/g, '_');
var d = new Date();
var ts = d.getFullYear()+'-'+(('0'+(d.getMonth()+1)).slice(-2))+'-'+(('0'+d.getDate()).slice(-2))+'_'+(('0'+d.getHours()).slice(-2))+(('0'+d.getMinutes()).slice(-2));
var fn = model+'-'+version+'-basic_wireless-'+t+'-backup-'+ts+'.json';
var a = document.createElement('a');
a.href = 'data:application/json;charset=utf-8,'+encodeURIComponent(JSON.stringify(b, null, 2));
a.download = fn;
a.style.display = 'none';
document.body.appendChild(a);
a.click();
document.body.removeChild(a);
}
function macListRestore(i, j) {
var grid = E('table_phy'+i+'iface'+j+'_maclist').gridObj;
var fi = document.createElement('input');
fi.type = 'file';
fi.accept = '.json,application/json';
fi.style.display = 'none';
document.body.appendChild(fi);
fi.onchange = function(e) {
var f = e.target.files[0];
if (!f) return;
var r = new FileReader();
r.onerror = function() { alert('Failed to read backup file.'); };
r.onload = function(x) {
try {
var b = JSON.parse(x.target.result);
if (b.nextpage !== 'basic_wireless') { alert('Restore denied! This backup is not for basic-wireless.'); return; }
var rows = null;
if (b.grids) {
for (var k in b.grids) { if (Array.isArray(b.grids[k])) { rows = b.grids[k]; break; } }
}
if (!rows) { alert('No backup data found.'); return; }
if (grid.removeAllData) grid.removeAllData();
rows.forEach(function(row) { grid.insertData(-1, row); });
alert('Successfully restored MAC list for phy '+i+' interface '+j+'.\n\nThis will not be permanent until you click the \'Save\' button at the bottom.');
}
catch(ex) { alert('Restore failed: '+(ex.message || ex)); }
};
r.readAsText(f);
};
fi.click();
}
function macListClear(i, j) {
if (!confirm('Are you sure you want to remove ALL entries from the MAC list for phy '+i+' interface '+j+'?\n\nThis will not be permanent until you click the \'Save\' button at the bottom.')) return;
var grid = E('table_phy'+i+'iface'+j+'_maclist').gridObj;
if (grid && grid.removeAllData) {
grid.removeAllData();
grid.recolor();
}
}
</script>
</head>
<body onload="init()">
<form id="t_iface" method="post" action="tomato.cgi">
<input type="hidden" name="_nextpage" value="basic-wireless.asp">
<input type="hidden" name="_nextwait" value="1">
<script>
for (i = 0; i < devices.length; ++i) {
W('<input type="hidden" id="wifi_phy'+i+'_ifaces" name="wifi_phy'+i+'_ifaces">');
}
</script>
</form>
<form id="t_fom" method="post" action="tomato.cgi">
<table id="container">
<tr><td colspan="2" id="header">
<div class="title"><a href="/">Tomato64</a></div>
<div class="version">Version <% version(); %> on <% nv("t_model_name"); %><span class="blinking bl2"><script><% anonupdate(); %> anon_update()</script>&nbsp;</span></div>
</td></tr>
<tr id="body"><td id="navi"><script>navi()</script></td>
<td id="content">
<div id="ident"><% ident(); %> | <script>wikiLink();</script></div>
<input type="hidden" name="_nextpage" value="basic-wireless.asp">
<input type="hidden" name="_service" value="">
<input type="hidden" name="_nofootermsg">
<input type="hidden" name="_reboot" value="0">
<input type="hidden" name="wifi_vht_2g" id="wifi_vht_2g">
<input type="hidden" name="wifi_sta_list" id="wifi_sta_list">
<input type="hidden" name="wan_sta" id="wan_sta">
<input type="hidden" name="wan2_sta" id="wan2_sta">
<input type="hidden" name="wan3_sta" id="wan3_sta">
<input type="hidden" name="wan4_sta" id="wan4_sta">
<script>
if (!hasWirelessDevices) {
W('<div class="fields"><b>No compatible Wifi hardware detected.</b><\/div>');
} else {
W('<div class="section-title">Device Configuration</div>');
W('<div class="section">');
tabCreate.apply(this, devices);
for (i = 0; i < devices.length; ++i) {
t = devices[i][0];
W('<div id="'+t+'-tab">');
W('<input type="hidden" id="wifi_'+t+'_brates" name="wifi_'+t+'_brates">');
W('<input type="hidden" id="wifi_'+t+'_noscan" name="wifi_'+t+'_noscan">');
W('<ul class="tabs">');
for (j = 0; j < deviceSections.length; j++) {
W('<li><a href="javascript:deviceSectSelect('+i+',\''+deviceSections[j][0]+'\')" id="'+t+'-'+deviceSections[j][0]+'-tab">'+deviceSections[j][1]+'<\/a><\/li>');
}
W('<\/ul><div class="tabs-bottom"><\/div>');
W('<div id="'+t+'-general">');
var bands = [];
if (eval('wireless.phy'+i+'_2G') == 1) {
bands.push(['2g', '2.4 GHz']);
}
if (eval('wireless.phy'+i+'_5G') == 1) {
bands.push(['5g', '5 GHz']);
}
if (eval('wireless.phy'+i+'_6G') == 1) {
bands.push(['6g', '6 GHz']);
}
createFieldTable('', [
{ title: 'Band', name: 'wifi_'+t+'_band', type: 'select', options: bands, value: nvram['wifi_'+t+'_band'] },
{ title: 'Mode', name: 'wifi_'+t+'_mode', type: 'select',
value: nvram['wifi_'+t+'_mode'], options: [], prefix: '<span id="__wifi_'+t+'_mode">', suffix: '<\/span>' },
{ title: 'Channel', name: 'wifi_'+t+'_channel', type: 'select',
value: nvram['wifi_'+t+'_channel'], options: [], prefix: '<span id="__wifi_'+t+'_channel">', suffix: '<\/span>' },
{ title: 'Width', name: 'wifi_'+t+'_width', type: 'select',
value: nvram['wifi_'+t+'_width'], options: [], prefix: '<span id="__wifi_'+t+'_width">', suffix: '<\/span>'},
{ title: 'Allow legacy 802.11b rates', name: 'f_wifi_'+t+'_brates', type: 'checkbox', value: nvram['wifi_'+t+'_brates'] == 1 },
{ title: 'Allow 256-QAM (VHT) rates', name: 'f_wifi_'+t+'_vht2g', type: 'checkbox', value: nvram['wifi_vht_2g'] == 1,
suffix: ' &nbsp;<small>non-standard, AX/BE mode only; applies to all 2.4 GHz radios; reboot required (experimental)<\/small>' },
{ title: 'Maximum transmit power', name: 'wifi_'+t+'_power', type: 'select',
value: nvram['wifi_'+t+'_power'], options: [], prefix: '<span id="__wifi_'+t+'_power">', suffix: '<\/span>' },
{ title: 'Country code', name: 'wifi_'+t+'_country', type: 'select',
value: nvram['wifi_'+t+'_country'], options: [], prefix: '<span id="__wifi_'+t+'_country">', suffix: '<\/span>' },
{ title: 'MLO links from', text: mloLinkedFrom(i).join('<br>'), ignore: mloLinkedFrom(i).length == 0 }
]);
W('<\/div>');
W('<div id="'+t+'-advanced">');
createFieldTable('', [
{ title: 'Coverage cell density', name: 'wifi_'+t+'_cell_density', type: 'select',
value: nvram['wifi_'+t+'_cell_density'], options: [['0','Disabled'],['1','Normal'],['2','High'],['3','Very High']] },
{ title: 'Force 40MHz mode', name: 'f_wifi_'+t+'_noscan', type: 'checkbox', value: nvram['wifi_'+t+'_noscan'] == 1 },
{ title: 'Custom Configuration', name: 'wifi_'+t+'_custom', type: 'textarea', value: nvram['wifi_'+t+'_custom'],
attrib: 'style="width:40em"' }
]);
W('<\/div>');
W('<\/div>');
}
} 
</script>
</div>
<script>
if (hasWirelessDevices) {
W('<div class="section-title">Interface Configuration</div>');
W('<div class="section">');
for (var i = 0; i < devices.length; i++) {
W('<div id="phy'+i+'-interface-tab">');
W('<ul id="tabs">');
for (var j = 0; j < interfaceCount[i]; j++) {
interfaces.push([devices[i][0]+'iface'+j, devices[i][0]+'iface'+j]);
W('<li><a href="javascript:interfaceSelect('+i+',\''+devices[i][0]+'iface'+j+'\')" id="'+devices[i][0]+'iface'+j+'-tab">phy'+i+' interface '+j+'<\/a><\/li>');
}
if (eval('nvram["wifi_phy"+i+"_ifaces"]') < 16) {
W('<li><a href="javascript:addInterface('+i+')">+<\/a><\/li>');
}
W('<\/ul><div id="tabs-bottom"></div>');
for (var j = 0; j < interfaceCount[i]; j++) {
W('<div id="phy'+i+'iface'+j+'">');
t = 'phy'+i+'iface'+j;
W('<input type="hidden" id="wifi_'+t+'_enable" name="wifi_'+t+'_enable">');
W('<input type="hidden" id="wifi_'+t+'_hidden" name="wifi_'+t+'_hidden">');
W('<input type="hidden" id="wifi_'+t+'_wmm" name="wifi_'+t+'_wmm">');
W('<input type="hidden" id="wifi_'+t+'_uapsd" name="wifi_'+t+'_uapsd">');
W('<input type="hidden" id="wifi_'+t+'_isolate" name="wifi_'+t+'_isolate">');
W('<input type="hidden" id="wifi_'+t+'_br_isolate" name="wifi_'+t+'_br_isolate">');
W('<input type="hidden" id="wifi_'+t+'_maclist" name="wifi_'+t+'_maclist">');
W('<input type="hidden" id="wifi_'+t+'_mesh_fwding" name="wifi_'+t+'_mesh_fwding">');
W('<input type="hidden" id="wifi_'+t+'_ieee80211r" name="wifi_'+t+'_ieee80211r">');
W('<input type="hidden" id="wifi_'+t+'_ft_psk_generate_local" name="wifi_'+t+'_ft_psk_generate_local">');
W('<input type="hidden" id="wifi_'+t+'_pmk_r1_push" name="wifi_'+t+'_pmk_r1_push">');
W('<input type="hidden" id="wifi_'+t+'_ieee80211k" name="wifi_'+t+'_ieee80211k">');
W('<input type="hidden" id="wifi_'+t+'_rrm_neighbor_report" name="wifi_'+t+'_rrm_neighbor_report">');
W('<input type="hidden" id="wifi_'+t+'_rrm_beacon_report" name="wifi_'+t+'_rrm_beacon_report">');
W('<input type="hidden" id="wifi_'+t+'_wnm_sleep_mode" name="wifi_'+t+'_wnm_sleep_mode">');
W('<input type="hidden" id="wifi_'+t+'_wnm_sleep_mode_no_keys" name="wifi_'+t+'_wnm_sleep_mode_no_keys">');
W('<input type="hidden" id="wifi_'+t+'_bss_transition" name="wifi_'+t+'_bss_transition">');
W('<input type="hidden" id="wifi_'+t+'_proxy_arp" name="wifi_'+t+'_proxy_arp">');
W('<input type="hidden" id="wifi_'+t+'_mlo" name="wifi_'+t+'_mlo">');
W('<input type="hidden" id="wifi_'+t+'_mlo_links" name="wifi_'+t+'_mlo_links">');
W('<ul class="tabs">');
for (var k = 0; k < interfaceSections.length; k++) {
var u = devices[i][0]+'iface'+j+'-'+interfaceSections[k][0];
W('<li><a href="javascript:interfaceSectSelect('+i+','+j+','+k+')" id="'+u+'-tab">'+interfaceSections[k][1]+'<\/a><\/li>');
}
W('<\/ul><div class="tabs-bottom"><\/div>');
W('<div id="'+t+'-general">');
var mlo_rows = [];
var mlo_sib = mloSiblings(i);
if (mlo_sib.length > 0) {
var mlo_cur = nvram['wifi_'+t+'_mlo_links'].split(' ');
mlo_rows.push({ title: 'Multi-Link (MLO)', name: 'f_wifi_'+t+'_mlo', type: 'checkbox', value: nvram['wifi_'+t+'_mlo'] == 1,
suffix: '&nbsp; <small>Wi-Fi 7: one network across several radios<\/small>' });
for (var m = 0; m < mlo_sib.length; ++m) {
var k = mlo_sib[m];
mlo_rows.push({ title: 'Link phy'+k, indent: 2, name: 'f_wifi_'+t+'_mlo_link'+k, type: 'checkbox', value: mlo_cur.indexOf(''+k) >= 0,
suffix: '&nbsp; <small>'+(bandNames[nvram['wifi_phy'+k+'_band']] || '')+'<\/small>' });
}
}
createFieldTable('', [
{ title: 'Enable', name: 'f_wifi_'+t+'_enable', type: 'checkbox', value: nvram['wifi_'+t+'_enable'] == 1 },
{ title: 'Mode', name: 'wifi_'+t+'_mode', type: 'select', options: [['ap', 'Access Point'],['sta','Client'],['bridge','Wireless Ethernet Bridge'],['mesh','802.11s Mesh Point']], value: nvram['wifi_'+t+'_mode'] },
{ title: 'ESSID', name: 'wifi_'+t+'_essid', type: 'text', maxlen: 32, size: 34, value: nvram['wifi_'+t+'_essid'] },
{ title: 'BSSID', name: 'wifi_'+t+'_bssid', type: 'text', maxlen: 17, size: 34, value: nvram['wifi_'+t+'_bssid'] },
{ title: 'Network', name: 'wifi_'+t+'_network', type: 'select', options: networks, value: nvram['wifi_'+t+'_network'] },
{ title: 'Hide ESSID', name: 'f_wifi_'+t+'_hidden', type: 'checkbox', value: nvram['wifi_'+t+'_hidden'] == 1 },
{ title: 'WMM Mode', name: 'f_wifi_'+t+'_wmm', type: 'checkbox', value: nvram['wifi_'+t+'_wmm'] == 1 },
{ title: 'U-APSD', indent: 2, name: 'f_wifi_'+t+'_uapsd', type: 'checkbox', value: nvram['wifi_'+t+'_uapsd'] == 1, suffix: '&nbsp; <small>Unscheduled Automatic Power Save Delivery<\/small><\/div>' }
].concat(mlo_rows));
W('<\/div>');
W('<div id="'+t+'-security">');
createFieldTable('', [
{ title: 'Encryption', name: 'wifi_'+t+'_encryption', type: 'select', options: security_modes, value: nvram['wifi_'+t+'_encryption'] },
{ title: 'Cipher', name: 'wifi_'+t+'_cipher', type: 'select', options: ciphers, value: nvram['wifi_'+t+'_cipher'] },
{ title: 'Key', name: 'wifi_'+t+'_key', type: 'password', maxlen: 64, size: 66, peekaboo: 1,
suffix: ' <input type="button" id="_f_wifi_'+t+'_psk_random1" value="Random" onclick="random_psk(\'_wifi_'+t+'_key\')">', value: nvram['wifi_'+t+'_key'] }
]);
W('<\/div>');
W('<div id="'+t+'-filter">');
createFieldTable('', [
{ title: 'MAC Address Filter', name: 'wifi_'+t+'_macfilter', type: 'select', options: [['', 'Disable'],['allow', 'Allow listed only'],['deny', 'Allow all except listed']], value: nvram['wifi_'+t+'_macfilter'] },
{ title: 'MAC-List', suffix:
'<div class="tomato-grid" id="table_'+t+'_maclist"><\/div>' +
'<input type="button" value="Backup" onclick="macListBackup('+i+','+j+')">' +
'<input type="button" value="Restore" onclick="macListRestore('+i+','+j+')">' +
'<input type="button" value="Clear Table" onclick="macListClear('+i+','+j+')">' },
]);
W('<\/div>');
W('<div id="'+t+'-advanced">');
createFieldTable('', [
{ title: 'Isolate Clients', name: 'f_wifi_'+t+'_isolate', type: 'checkbox', value: nvram['wifi_'+t+'_isolate'] == 1 },
{ title: 'Isolate Bridge Port', name: 'f_wifi_'+t+'_br_isolate', type: 'checkbox', value: nvram['wifi_'+t+'_br_isolate'] == 1 },
{ title: 'Forward mesh peer traffic', name: 'f_wifi_'+t+'_mesh_fwding', type: 'checkbox', value: nvram['wifi_'+t+'_mesh_fwding'] == 1 },
{ title: 'RSSI Threshold', name: 'wifi_'+t+'_mesh_rssi_threshold', type: 'text', maxlen: 4, size: 6, value: nvram['wifi_'+t+'_mesh_rssi_threshold'],
suffix: '&nbsp;<small>dBm. 0=disabled, 1=driver default, -255 to -10 = signal floor<\/small><\/div>' },
{ title: 'Interface name', name: 'wifi_'+t+'_ifname', type: 'text', maxlen: 15, size: 17, value: nvram['wifi_'+t+'_ifname'] },
{ title: 'Custom Configuration', name: 'wifi_'+t+'_custom', type: 'textarea', value: nvram['wifi_'+t+'_custom'],
attrib: 'style="width:40em"' }
]);
W('<\/div>');
W('<div id="'+t+'-roaming">');
createFieldTable('', [
{ title: '802.11r Fast Transition', name: 'f_wifi_'+t+'_ieee80211r', type: 'checkbox', value: nvram['wifi_'+t+'_ieee80211r'] == 1,
suffix: '<div class="notice"><small>Enables fast roaming among access points that belong to the same Mobility Domain<\/small><\/div>' },
{ title: 'NAS ID', name: 'wifi_'+t+'_nasid', type: 'text', maxlen: 48, size: 34, value: nvram['wifi_'+t+'_nasid'],
suffix: '<div class="notice"><small>Used for two different purposes: RADIUS NAS ID and 802.11r R0KH-ID<\/small><\/div>' },
{ title: 'Mobility Domain', name: 'wifi_'+t+'_mobility_domain', type: 'text', maxlen: 4, size: 6, value: nvram['wifi_'+t+'_mobility_domain'],
suffix: '<div class="notice"><small>4-character hexadecimal ID<\/small><\/div>' },
{ title: 'Reassociation Deadline', name: 'wifi_'+t+'_reassociation_deadline', type: 'text', maxlen: 5, size: 7, value: nvram['wifi_'+t+'_reassociation_deadline'],
suffix: '<div class="notice"><small>time units (TUs / 1.024 ms) [1000-65535], default 20000<\/small><\/div>' },
{ title: 'FT protocol', name: 'wifi_'+t+'_ft_over_ds', type: 'select', options: [['0','FT over the Air'],['1','FT over DS']], value: nvram['wifi_'+t+'_ft_over_ds'] },
{ title: 'Generate PMK locally', name: 'f_wifi_'+t+'_ft_psk_generate_local', type: 'checkbox', value: nvram['wifi_'+t+'_ft_psk_generate_local'] == 1,
suffix: '<div class="notice"><small>When using a PSK, the PMK can be automatically generated. When enabled, the R0/R1 key options below are not applied.<\/small><\/div>' },
{ title: 'R0 Key Lifetime', name: 'wifi_'+t+'_r0_key_lifetime', type: 'text', maxlen: 10, size: 12, value: nvram['wifi_'+t+'_r0_key_lifetime'],
suffix: '<div class="notice"><small>minutes, default 10000<\/small><\/div>' },
{ title: 'R1 Key Holder', name: 'wifi_'+t+'_r1_key_holder', type: 'text', maxlen: 12, size: 14, value: nvram['wifi_'+t+'_r1_key_holder'],
suffix: '<div class="notice"><small>6-octet identifier as a hex string - no colons<\/small><\/div>' },
{ title: 'PMK R1 Push', name: 'f_wifi_'+t+'_pmk_r1_push', type: 'checkbox', value: nvram['wifi_'+t+'_pmk_r1_push'] == 1 },
{ title: 'External R0 Key Holder List', name: 'wifi_'+t+'_r0kh', type: 'textarea', value: nvram['wifi_'+t+'_r0kh'].replace(/>/g, '\n'),
attrib: 'style="width:40em"',
suffix: '<div class="notice"><small>One entry per line. Format: MAC-address,NAS-Identifier,256-bit key as hex string<\/small><\/div>' },
{ title: 'External R1 Key Holder List', name: 'wifi_'+t+'_r1kh', type: 'textarea', value: nvram['wifi_'+t+'_r1kh'].replace(/>/g, '\n'),
attrib: 'style="width:40em"',
suffix: '<div class="notice"><small>One entry per line. Format: MAC-address,R1KH-ID as 6 octets with colons,256-bit key as hex string<\/small><\/div>' },
{ title: '802.11k RRM', name: 'f_wifi_'+t+'_ieee80211k', type: 'checkbox', value: nvram['wifi_'+t+'_ieee80211k'] == 1,
suffix: '<div class="notice"><small>Radio Resource Measurement - Sends beacons to assist roaming. Not all clients support this.<\/small><\/div>' },
{ title: 'Neighbour Report', name: 'f_wifi_'+t+'_rrm_neighbor_report', type: 'checkbox', value: nvram['wifi_'+t+'_rrm_neighbor_report'] == 1,
suffix: '<div class="notice"><small>802.11k: Enable neighbor report via radio measurements.<\/small><\/div>' },
{ title: 'Beacon Report', name: 'f_wifi_'+t+'_rrm_beacon_report', type: 'checkbox', value: nvram['wifi_'+t+'_rrm_beacon_report'] == 1,
suffix: '<div class="notice"><small>802.11k: Enable beacon report via radio measurements.<\/small><\/div>' },
{ title: 'Time advertisement', name: 'wifi_'+t+'_time_advertisement', type: 'select', options: [['0','Disabled'],['2','Enabled']], value: nvram['wifi_'+t+'_time_advertisement'],
suffix: '<div class="notice"><small>802.11v: Time Advertisement in management frames.<\/small><\/div>' },
{ title: 'Time zone', name: 'wifi_'+t+'_time_zone', type: 'text', maxlen: 64, size: 34, value: nvram['wifi_'+t+'_time_zone'],
suffix: '<div class="notice"><small>802.11v: Local Time Zone Advertisement in management frames.<\/small><\/div>' },
{ title: 'WNM Sleep Mode', name: 'f_wifi_'+t+'_wnm_sleep_mode', type: 'checkbox', value: nvram['wifi_'+t+'_wnm_sleep_mode'] == 1,
suffix: '<div class="notice"><small>802.11v: Wireless Network Management (WNM) Sleep Mode (extended sleep mode for stations).<\/small><\/div>' },
{ title: 'WNM Sleep Mode Fixes', name: 'f_wifi_'+t+'_wnm_sleep_mode_no_keys', type: 'checkbox', value: nvram['wifi_'+t+'_wnm_sleep_mode_no_keys'] == 1,
suffix: '<div class="notice"><small>802.11v: WNM Sleep Mode Fixes: Prevents reinstallation attacks.<\/small><\/div>' },
{ title: 'BSS Transition', name: 'f_wifi_'+t+'_bss_transition', type: 'checkbox', value: nvram['wifi_'+t+'_bss_transition'] == 1,
suffix: '<div class="notice"><small>802.11v: Basic Service Set (BSS) transition management.<\/small><\/div>' },
{ title: 'ProxyARP', name: 'f_wifi_'+t+'_proxy_arp', type: 'checkbox', value: nvram['wifi_'+t+'_proxy_arp'] == 1,
suffix: '<div class="notice"><small>802.11v: Proxy ARP enables non-AP STA to remain in power-save for longer.<\/small><\/div>' }
]);
W('<\/div>');
if (j == interfaceCount[i] - 1) {
W('<br>');
W('<input type="button" style="float: right;margin-right: 4px" value="Remove Interface" onclick="removeInterface('+i+')">');
}
W('<\/div>');
}
W('<\/div>');
}
} 
</script>
</div>
<div id="notes-wrapper">
<div class="section-title">Notes <small><i><a href="javascript:toggleVisibility(cprefix,'notes');" id="toggleLink-notes"><span id="sesdiv_notes_showhide">(Show)</span></a></i></small></div>
<div class="section" id="sesdiv_notes" style="display:none">
<i>Device Configuration:</i><br>
<ul>
<li><b>General Setup</b></li>
<ul>
<li><b>Band</b> - Frequency this radio will operate on.</li>
<li><b>Mode</b> - Wifi standard to use.</li>
<ul>
<li><b>AX</b> - Wifi 6 (802.11ax)</li>
<li><b>AC</b> - Wifi 5 (802.11ac)</li>
<li><b>N</b> - Wifi 4 (802.11n)</li>
<li><b>Legacy</b> - 802.11b/g</li>
</ul>
<li><b>Channel</b> - Specifies the wireless channel. “auto” defaults to the lowest available channel.</li>
<li><b>Width</b> - The width is the range of frequencies i.e. how broad the signal is for transferring data.</li>
<li><b>Allow legacy 802.11b rates</b> - Enable compatibility for very old devices running up to 11 Mbps. Can reduce network efficiency and lower throughput for all devices.</li>
<li><b>Allow 256-QAM (VHT) rates</b> - MediaTek (mt76) 2.4 GHz radios in AX/BE mode only. Offers non-standard 802.11ac rates (256-QAM, MCS 8/9) to Wi-Fi 5 clients that support them on 2.4 GHz. Width stays at 20/40 MHz. Wi-Fi 6/7 clients are unaffected. Some older clients may misbehave; disable it if 2.4 GHz devices have trouble connecting. Applies to all 2.4 GHz radios and takes effect after a reboot. (Experimental)</li>
<li><b>Maximum transmit power</b> - The highest radio signal strength the Wi-Fi interface can use to transmit.</li>
<li><b>Country code</b> - Specifies the Country Code/Regulatory Domain (e.g. US, EU) for the Wi-Fi radio. Affects available channels and transmit powers to comply with local regulations.</li>
</ul>
<li><b>Advanced Settings</b></li>
<ul>
<li><b>Force 40MHz mode </b> - Disables scanning and forces use of the specified width. Applicable to 80 & 160 widths as well.</li>
<li><b>Custom Configuration</b> - Custom device config options, one per line. Format: <tt>key=value</tt>.<br>To pass directly to hostapd: <tt>hostapd:key=value</tt>.</li>
</ul>
</ul>
<br>
<i>Interface Configuration:</i><br>
<ul>
<li><b>General Setup</b></li>
<ul>
<li><b>Enable</b> - Enables this interface.</li>
<li><b>Mode</b> - Interface operating mode.</li>
<ul>
<li><b>Access Point</b> - Creates a wireless network for devices to join.</li>
<li><b>Client</b> - Connects to another wireless network. This connection can then be shared wired or wirelessly.</li>
<li><b>Wireless Ethernet Bridge</b> - Bridges an upstream wireless network to the LAN.</li>
<li><b>802.11s Mesh Point</b> - Creates a self-forming, self-healing mesh network using the 802.11s standard.</li>
</ul>
<li><b>ESSID / Mesh ID</b> - The network name. In 802.11s Mesh mode this field is relabeled "Mesh ID" and sets the mesh network identifier — all nodes in the same mesh must share it. In Client mode this is the SSID to connect to.</li>
<li><b>BSSID</b> - Available in Client and Bridge mode and is optional. This specifies the MAC address of the Wireless SSID network you want to connect to. This is useful for situations where there may be multiple APs with the same SSID and you want to connect to a specific one.</li>
<li><b>Network</b> - Which network/bridge this interface will join.</li>
<li><b>Hide ESSID</b> - Disables the broadcasting of beacon frames if checked and hides the ESSID.</li>
<li><b>WMM Mode</b> - Enables WMM. Where Wi-Fi Multimedia (WMM) Mode QoS is disabled, clients may be limited to 802.11a/802.11g rates. Required for 802.11n/802.11ac/802.11ax.</li>
<li><b>U-APSD</b> - Allows wireless devices to save battery by sleeping longer and waking only when data is ready to transmit.</li>
<li><b>Multi-Link (MLO)</b> - Wi-Fi 7 only, shown on devices whose radios share one wiphy. Broadcasts this access point on the selected radios as a single network; Wi-Fi 7 clients connect over several bands at once, older clients join one band as usual. All settings come from this interface. Every linked radio must use mode BE, and encryption must be WPA3-SAE or OWE.</li>
</ul>
<li><b>Wireless Security</b></li>
<ul>
<li><b>Encryption</b> - Wireless encryption method.</li>
<li><b>Cipher</b> - </li>
<li><b>Key</b> - The Wifi Password. Must be 8-63 characters long.</li>
</ul>
<li><b>MAC-Filter</b></li>
<ul>
<li><b>Allow listed only</b> - Create a whitelist of allowed devices.</li>
<li><b>Allow all except listed</b> - Create a blacklist of disallowed devices</li>
</ul>
<li><b>Advanced Settings</b></li>
<ul>
<li><b>Isolate Clients</b> - Isolates wireless clients from each other, </li>
<li><b>Isolate Bridge Port</b> - Isolates wireless clients from each other on the AP's bridge. (i.e. 2.4ghz and 5ghz radios on the same AP.)</li>
<li><b>Interface name</b> - Specifies a custom name for the Wi-Fi interface, which is otherwise automatically named.</li>
<li><b>Forward mesh peer traffic</b> - Enables 802.11s layer-2 forwarding between mesh peers. Recommended on for most deployments.</li>
<li><b>RSSI Threshold</b> - Minimum signal strength (dBm) required to establish a mesh peer link. 0 = disabled, 1 = use driver default, negative values (e.g. -70) set an explicit dBm floor.</li>
<li><b>Custom Configuration</b> - Custom interface config options, one per line. Format: <tt>key=value</tt>.<br>To pass directly to hostapd (AP): <tt>hostapd:key=value</tt>.<br>For wpa_supplicant (STA/bridge/mesh): <tt>wpa:key=value</tt>.</li>
</ul>
</ul>
<br>
<i>Other relevant notes/hints:</i><br>
<ul>
<li>The Channel list and TX Power are dependent on your Country code. They are only updated accordingly once you</li>
<ul>
<li>make your country selection</li>
<li>enable at least one interface</li>
<li>click Save</li>
Afterwards you may see a new selection of option to choose from.
</ul>
<li><b>5GHz Radio:</b> Before attempting to setup the 5Ghz radio, please follow the steps in the previous point. It can sometimes be difficult to find the right settings to bring the 5Ghz radio up, particularly if you want to use 160Mhz width. To see your country's regulations, run the following over ssh or in Tools -> System Commands</li>
<ul>
<li><b>iwinfo phy1-ap0 freqlist</b></li>
</ul>
Avoid channels with the "NO_IR" code, and channels with "NO_160MHZ" if wanting to use 160MHz widths. Also keep an eye in the logs for other issues/errors when starting the 5GHz radio.
</ul>
</div>
</div>
<script>if (!hasWirelessDevices) E('notes-wrapper').style.display = 'none';</script>
<div id="footer">
<span id="footer-msg"></span>
<script>
if (hasWirelessDevices) {
W('<input type="button" value="Save" id="save-button" onclick="save()">');
W('<input type="button" value="Cancel" id="cancel-button" onclick="reloadPage();">');
} else {
E('footer').style.display = 'none';
}
</script>
</div>
</td></tr>
</table>
</form>
<script>earlyInit();</script>
</body>
</html>
<!-- GL_WIFI_UI -->
<style>
  #gl-wifi-wrap { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; color: #f8fafc; width: 100%; box-sizing: border-box; }
  .gl-top-bar { display: flex; justify-content: space-between; align-items: center; margin-bottom: 14px; }
  .gl-title { font-size: 20px; font-weight: 700; color: #fff; margin: 0; }
  .gl-mode-btn { background: rgba(59,130,246,0.18) !important; color: #60a5fa !important; border: 1px solid rgba(59,130,246,0.4) !important; padding: 6px 14px !important; border-radius: 8px !important; cursor: pointer; font-weight: 600 !important; font-size: 12px !important; }
  .gl-card { background: rgba(15, 23, 42, 0.78); border: 1px solid rgba(255,255,255,0.08); border-radius: 12px; padding: 16px 20px; margin-bottom: 14px; }
  .gl-sec-hdr { font-size: 14px; font-weight: 600; color: #e2e8f0; margin-bottom: 12px; padding-bottom: 8px; border-bottom: 1px solid rgba(255,255,255,0.07); display: flex; justify-content: space-between; align-items: center; }
  .gl-mlo-banner { display: flex; justify-content: space-between; align-items: center; background: rgba(59,130,246,0.12); border: 1px solid rgba(59,130,246,0.25); border-radius: 10px; padding: 12px 16px; gap: 15px; flex-wrap: wrap; }
  .gl-btn-primary { background: linear-gradient(135deg, #4f46e5 0%, #3b82f6 100%) !important; color: #fff !important; border: none !important; padding: 7px 16px !important; border-radius: 8px !important; font-weight: 600 !important; font-size: 12px !important; cursor: pointer; }
  .gl-band-box { background: rgba(30, 41, 59, 0.55); border: 1px solid rgba(255,255,255,0.06); border-radius: 10px; padding: 14px 18px; margin-bottom: 12px; }
  .gl-band-box:last-child { margin-bottom: 0; }
  .gl-band-top { display: flex; justify-content: space-between; align-items: center; margin-bottom: 10px; }
  .gl-dot { width: 10px; height: 10px; border-radius: 50%; background: #00d0b6; box-shadow: 0 0 8px #00d0b6; display: inline-block; margin-right: 8px; }
  .gl-dot.off { background: #64748b; box-shadow: none; }
  .gl-switch { position: relative; display: inline-block; width: 42px; height: 22px; margin: 0; }
  .gl-switch input { opacity: 0; width: 0; height: 0; }
  .gl-slider { position: absolute; cursor: pointer; top: 0; left: 0; right: 0; bottom: 0; background-color: #334155; transition: .3s; border-radius: 22px; }
  .gl-slider:before { position: absolute; content: ""; height: 16px; width: 16px; left: 3px; bottom: 3px; background-color: white; transition: .3s; border-radius: 50%; }
  input:checked + .gl-slider { background-color: #00d0b6; }
  input:checked + .gl-slider:before { transform: translateX(20px); }
  .gl-band-body { display: flex; justify-content: space-between; align-items: center; gap: 16px; flex-wrap: wrap; }
  .gl-ssid-row { display: flex; align-items: center; gap: 16px; margin-bottom: 10px; flex-wrap: wrap; }
  .gl-pass-wrap { display: flex; align-items: center; gap: 8px; color: #cbd5e1; font-size: 13px; font-family: monospace; background: rgba(15,23,42,0.6); padding: 4px 10px; border-radius: 6px; border: 1px solid rgba(255,255,255,0.08); }
  .gl-eye-btn { background: none !important; border: none !important; color: #94a3b8 !important; cursor: pointer; padding: 0 2px !important; font-size: 14px !important; box-shadow: none !important; }
  .gl-gear-btn { background: rgba(255,255,255,0.06) !important; border: 1px solid rgba(255,255,255,0.12) !important; color: #cbd5e1 !important; cursor: pointer; padding: 4px 10px !important; border-radius: 6px !important; font-size: 14px !important; box-shadow: none !important; }
  .gl-badges { display: flex; gap: 6px; flex-wrap: wrap; }
  .gl-badge { background: rgba(56, 189, 248, 0.12); color: #38bdf8; border: 1px solid rgba(56, 189, 248, 0.25); padding: 3px 9px; border-radius: 6px; font-size: 11px; font-weight: 600; display: inline-block; }
  .gl-badge.sec { background: rgba(0, 208, 182, 0.12); color: #00d0b6; border-color: rgba(0, 208, 182, 0.25); }
  .gl-badge.ch { background: rgba(129, 140, 248, 0.12); color: #a5b4fc; border-color: rgba(129, 140, 248, 0.25); }
  .gl-badge.net { background: rgba(148, 163, 184, 0.12); color: #cbd5e1; border-color: rgba(148, 163, 184, 0.25); }
  .gl-qr-box { background: #fff; padding: 5px; border-radius: 8px; width: 76px; height: 76px; display: flex; align-items: center; justify-content: center; flex-shrink: 0; }
</style>
<script>
(function(){
  function encLabel(e) {
    if (!e || e === 'none') return 'Open';
    if (e === 'sae') return 'WPA3-SAE';
    if (e.indexOf('sae') !== -1) return 'WPA2-PSK/WPA3-SAE';
    return 'WPA2-PSK';
  }
  function renderQR(cvs, text) {
    if (!cvs || !cvs.getContext) return;
    var s = 66, n = 25, cell = s / n, ctx = cvs.getContext('2d');
    cvs.width = s; cvs.height = s;
    ctx.fillStyle = '#ffffff'; ctx.fillRect(0, 0, s, s);
    ctx.fillStyle = '#0f172a';
    function finder(ox, oy) {
      ctx.fillRect(ox*cell, oy*cell, 7*cell, 7*cell);
      ctx.fillStyle = '#ffffff'; ctx.fillRect((ox+1)*cell, (oy+1)*cell, 5*cell, 5*cell);
      ctx.fillStyle = '#0f172a'; ctx.fillRect((ox+2)*cell, (oy+2)*cell, 3*cell, 3*cell);
    }
    finder(0, 0); finder(n-7, 0); finder(0, n-7);
    for (var i = 8; i < n-8; i += 2) {
      ctx.fillRect(i*cell, 6*cell, cell, cell);
      ctx.fillRect(6*cell, i*cell, cell, cell);
    }
    var bits = [];
    for (var c = 0; c < text.length; c++) {
      var code = text.charCodeAt(c);
      for (var b = 7; b >= 0; b--) bits.push((code >> b) & 1);
    }
    var idx = 0;
    for (var y = n - 1; y >= 0; y--) {
      for (var x = n - 1; x >= 0; x--) {
        if ((x < 8 && y < 8) || (x >= n-8 && y < 8) || (x < 8 && y >= n-8) || x === 6 || y === 6) continue;
        var bit = bits[idx % bits.length] ^ ((x + y) % 3 === 0 ? 1 : 0);
        if (bit) ctx.fillRect(x*cell, y*cell, cell, cell);
        idx++;
      }
    }
  }
  window.glSwitchView = function(showClassic, phyIdx) {
    var content = document.getElementById('content');
    var wrap = document.getElementById('gl-wifi-wrap');
    var bar = document.getElementById('gl-classic-bar');
    if (content) {
      var kids = content.children;
      for (var i = 0; i < kids.length; i++) {
        if (kids[i].id !== 'gl-wifi-wrap' && kids[i].id !== 'gl-classic-bar') {
          kids[i].style.display = showClassic ? '' : 'none';
        }
      }
    }
    if (wrap) wrap.style.display = showClassic ? 'none' : 'block';
    if (bar) bar.style.display = showClassic ? 'flex' : 'none';
    if (showClassic && typeof phyIdx === 'number') {
      if (typeof tabSelect === 'function') tabSelect('phy' + phyIdx);
      var tab = document.getElementById('phy' + phyIdx + '-tab');
      if (tab) tab.click();
    }
  };
  window.glTogglePass = function(idx, p) {
    var el = document.getElementById('gl-pass-' + idx);
    if (!el) return;
    var show = el.getAttribute('data-show') !== '1';
    el.innerText = show ? (p || '(None)') : '••••••••••';
    el.setAttribute('data-show', show ? '1' : '0');
  };
  window.glToggleBand = function(phy, checked) {
    var dot = document.getElementById('gl-dot-' + phy);
    if (dot) dot.className = checked ? 'gl-dot' : 'gl-dot off';
    if (typeof tabSelect === 'function') tabSelect('phy' + phy);
    var cb = document.getElementById('_f_wifi_phy' + phy + 'iface0_enable');
    if (cb) {
      cb.checked = checked;
      if (typeof verifyFields === 'function') verifyFields(cb, 0);
      if (typeof save === 'function') save();
    }
  };
  window.addEventListener('load', function() {
    setTimeout(function() {
      if (typeof nvram === 'undefined') return;
      var content = document.getElementById('content');
      if (!content) return;

      var bar = document.createElement('div');
      bar.id = 'gl-classic-bar';
      bar.style.cssText = 'display:none;justify-content:space-between;align-items:center;background:rgba(59,130,246,0.12);border:1px solid rgba(59,130,246,0.3);padding:10px 16px;border-radius:10px;margin-bottom:14px;';
      bar.innerHTML = '<span style="color:#e2e8f0;font-weight:600;font-size:13px;">⚙️ Classic Tomato64 Wireless Configuration</span><button type="button" class="gl-btn-primary" onclick="glSwitchView(false)">← Modern View</button>';

      var wrap = document.createElement('div');
      wrap.id = 'gl-wifi-wrap';

      var bands = [
        { phy: 2, title: '6 GHz', defCh: '5', defBw: '320' },
        { phy: 1, title: '5 GHz', defCh: '48', defBw: '160' },
        { phy: 0, title: '2.4 GHz', defCh: '1', defBw: '40' }
      ];
      var mlo = (nvram.wifi_phy1iface0_mlo === '1' || nvram.wifi_phy2iface0_mlo === '1');
      var h = '<div class="gl-top-bar"><h2 class="gl-title">Wireless</h2><button type="button" class="gl-mode-btn" onclick="glSwitchView(true)">Classic View</button></div>';
      h += '<div class="gl-card"><div class="gl-sec-hdr"><span>Multi-Link Operation (MLO)</span><span style="font-size:12px;color:' + (mlo ? '#00d0b6' : '#94a3b8') + ';">' + (mlo ? '● Enabled' : '○ Disabled') + '</span></div>';
      h += '<div class="gl-mlo-banner"><span style="font-size:13px;color:#cbd5e1;">ℹ️ Wi-Fi 7 clients can connect via Multi-Band MLO (6 GHz + 5 GHz + 2.4 GHz).</span><button type="button" class="gl-btn-primary" onclick="glOpenMLO()">Configure MLO</button></div></div>';
      h += '<div class="gl-card"><div class="gl-sec-hdr"><span>Main Network</span><span style="font-size:12px;color:#94a3b8;">Wi-Fi 7 (802.11be)</span></div>';

      bands.forEach(function(b) {
        if (typeof nvram['wifi_phy' + b.phy + '_band'] === 'undefined') return;
        var en = nvram['wifi_phy' + b.phy + 'iface0_enable'] === '1';
        var ssid = nvram['wifi_phy' + b.phy + 'iface0_essid'] || 'Tomato64';
        var key = nvram['wifi_phy' + b.phy + 'iface0_key'] || '';
        var enc = nvram['wifi_phy' + b.phy + 'iface0_encryption'] || 'psk2';
        var hid = nvram['wifi_phy' + b.phy + 'iface0_hidden'] === '1';
        var ch = nvram['wifi_phy' + b.phy + '_channel'] || b.defCh;
        var bw = nvram['wifi_phy' + b.phy + '_width'] || b.defBw;
        var mode = (nvram['wifi_phy' + b.phy + '_mode'] || 'be').toLowerCase();
        var netIf = (nvram['wifi_phy' + b.phy + 'iface0_network'] || 'br0').toUpperCase();
        var bandMlo = nvram['wifi_phy' + b.phy + 'iface0_mlo'] === '1';

        h += '<div class="gl-band-box"><div class="gl-band-top"><div><span id="gl-dot-' + b.phy + '" class="gl-dot' + (en ? '' : ' off') + '"></span><b style="font-size:15px;">' + b.title + '</b> <span style="font-size:11px;color:#94a3b8;margin-left:6px;">(802.11' + mode + ')</span></div>';
        h += '<div style="display:flex;align-items:center;gap:10px;"><label class="gl-switch"><input type="checkbox" ' + (en ? 'checked' : '') + ' onchange="glToggleBand(' + b.phy + ',this.checked)"><span class="gl-slider"></span></label>';
        h += '<button type="button" class="gl-gear-btn" title="Configure ' + b.title + '" onclick="glSwitchView(true,' + b.phy + ')">⚙️</button></div></div>';
        h += '<div class="gl-band-body"><div><div class="gl-ssid-row"><span style="font-size:16px;font-weight:600;">' + ssid + '</span>';
        h += '<div class="gl-pass-wrap"><button type="button" class="gl-eye-btn" onclick="glTogglePass(' + b.phy + ',\'' + key.replace(/'/g, "\\'") + '\')">👁️</button><span id="gl-pass-' + b.phy + '">••••••••••</span></div></div>';
        h += '<div class="gl-badges"><span class="gl-badge"><svg width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round" style="vertical-align:-2px;margin-right:4px;"><path d="M5 12.55a11 11 0 0 1 14.08 0"/><path d="M1.42 9a16 16 0 0 1 21.16 0"/><path d="M8.53 16.11a6 6 0 0 1 6.95 0"/><circle cx="12" cy="20" r="1"/></svg>' + (hid ? 'Hidden' : 'Shown') + '</span><span class="gl-badge sec">🔒 ' + encLabel(enc) + '</span><span class="gl-badge ch">📡 Ch ' + ch + ' (' + bw + ' MHz)</span>' + (bandMlo ? '<span class="gl-badge sec">🔗 MLO Active</span>' : '') + '</div></div>';
        h += '<div class="gl-qr-box"><canvas id="gl-qr-' + b.phy + '"></canvas></div></div></div>';
      });
      h += '</div>';
      wrap.innerHTML = h;

      content.insertBefore(bar, content.firstChild);
      content.insertBefore(wrap, content.firstChild);
      glSwitchView(false);

      bands.forEach(function(b) {
        var cvs = document.getElementById('gl-qr-' + b.phy);
        var s = nvram['wifi_phy' + b.phy + 'iface0_essid'] || '', k = nvram['wifi_phy' + b.phy + 'iface0_key'] || '';
        renderQR(cvs, 'WIFI:T:WPA;S:' + s + ';P:' + k + ';;');
      });
    }, 150);
  });
})();
</script>
<!-- END_GL_WIFI_UI -->
<div id="gl-mlo-modal" style="display:none;position:fixed;top:0;left:0;width:100%;height:100%;background:rgba(0,0,0,0.75);z-index:9999;align-items:center;justify-content:center;">
  <div style="background:#0f172a;border:1px solid rgba(255,255,255,0.12);border-radius:12px;width:92%;max-width:420px;padding:22px;color:#fff;font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;">
    <h3 style="margin:0 0 8px 0;font-size:16px;color:#fff;">Multi-Link Operation (MLO)</h3>
    <p style="font-size:12px;color:#94a3b8;margin:0 0 14px 0;">Combine Wi-Fi 7 radios (6 GHz + 5 GHz) into a unified multi-band link.</p>
    <div style="margin-bottom:14px;">
      <label style="display:flex;align-items:center;gap:8px;cursor:pointer;font-size:13px;color:#f8fafc;">
        <input type="checkbox" id="gl-mlo-en"> <b>Enable Wi-Fi 7 MLO</b>
      </label>
    </div>
    <div style="margin-bottom:12px;">
      <label style="display:block;font-size:12px;color:#94a3b8;margin-bottom:4px;">Unified MLO Network Name (SSID)</label>
      <input type="text" id="gl-mlo-ssid" style="width:100%;background:#1e293b;border:1px solid rgba(255,255,255,0.15);color:#fff;padding:8px 10px;border-radius:6px;box-sizing:border-box;">
    </div>
    <div style="margin-bottom:16px;">
      <label style="display:block;font-size:12px;color:#94a3b8;margin-bottom:4px;">MLO Password (WPA3-SAE Required)</label>
      <input type="text" id="gl-mlo-key" style="width:100%;background:#1e293b;border:1px solid rgba(255,255,255,0.15);color:#fff;padding:8px 10px;border-radius:6px;box-sizing:border-box;">
    </div>
    <div style="display:flex;justify-content:flex-end;gap:10px;">
      <button type="button" class="gl-mode-btn" onclick="document.getElementById('gl-mlo-modal').style.display='none'">Cancel</button>
      <button type="button" class="gl-btn-primary" id="gl-mlo-btn" onclick="glSaveMLO()">Apply & Save</button>
    </div>
  </div>
</div>
<script>
window.glOpenMLO = function() {
  var mloEn = (nvram.wifi_phy1iface0_mlo === '1' || nvram.wifi_phy2iface0_mlo === '1');
  document.getElementById('gl-mlo-en').checked = mloEn;
  document.getElementById('gl-mlo-ssid').value = nvram.wifi_phy2iface0_essid || nvram.wifi_phy1iface0_essid || 'Tomato64-MLO';
  document.getElementById('gl-mlo-key').value = nvram.wifi_phy2iface0_key || nvram.wifi_phy1iface0_key || '';
  document.getElementById('gl-mlo-modal').style.display = 'flex';
};
window.glSaveMLO = function() {
  var en = document.getElementById('gl-mlo-en').checked ? '1' : '0';
  var ssid = document.getElementById('gl-mlo-ssid').value.trim();
  var key = document.getElementById('gl-mlo-key').value;
  var btn = document.getElementById('gl-mlo-btn');
  btn.innerText = 'Saving...'; btn.disabled = true;
  if (typeof tabSelect === 'function') tabSelect('phy1');
  var f = document.getElementById('_fom');
  if (f) {
    var map = {
      'wifi_phy1iface0_mlo': en, 'wifi_phy2iface0_mlo': en,
      'wifi_phy1iface0_mlo_links': (en === '1' ? 'phy2' : ''),
      'wifi_phy2iface0_mlo_links': (en === '1' ? 'phy1' : '')
    };
    if (en === '1') {
      map['wifi_phy1iface0_essid'] = ssid; map['wifi_phy2iface0_essid'] = ssid;
      map['wifi_phy1iface0_key'] = key; map['wifi_phy2iface0_key'] = key;
      map['wifi_phy1iface0_encryption'] = 'sae'; map['wifi_phy2iface0_encryption'] = 'sae';
    }
    for (var k in map) {
      if (f[k]) {
        if (f[k].type === 'checkbox') f[k].checked = (map[k] === '1');
        else f[k].value = map[k];
      } else {
        var inp = document.createElement('input');
        inp.type = 'hidden'; inp.name = k; inp.value = map[k];
        f.appendChild(inp);
      }
    }
    if (typeof save === 'function') { save(); return; }
  }
};
</script>
<script>
window.glSwitchView = function(showClassic, phyIdx) {
  var content = document.getElementById('content');
  var wrap = document.getElementById('gl-wifi-wrap');
  var bar = document.getElementById('gl-classic-bar');
  if (content) {
    var kids = content.children;
    for (var i = 0; i < kids.length; i++) {
      if (kids[i].id !== 'gl-wifi-wrap' && kids[i].id !== 'gl-classic-bar') {
        kids[i].style.display = showClassic ? '' : 'none';
      }
    }
  }
  if (wrap) wrap.style.display = showClassic ? 'none' : 'block';
  if (bar) bar.style.display = showClassic ? 'flex' : 'none';

  var phyTabs = document.querySelectorAll('[id^="phy"][id$="-tab"]');
  var tabBar = (phyTabs.length > 0 && phyTabs[0].parentElement) ? phyTabs[0].parentElement : null;
  var barTitle = bar ? bar.querySelector('span') : null;
  var names = { 0: '2.4 GHz (phy0)', 1: '5 GHz (phy1)', 2: '6 GHz (phy2)' };

  if (showClassic && typeof phyIdx === 'number') {
    if (typeof tabSelect === 'function') tabSelect('phy' + phyIdx);
    var tab = document.getElementById('phy' + phyIdx + '-tab');
    if (tab) tab.click();
    if (tabBar) tabBar.style.display = 'none';
    if (barTitle) barTitle.innerHTML = '⚙️ Configuring ' + (names[phyIdx] || ('phy' + phyIdx));
  } else if (showClassic) {
    if (tabBar) tabBar.style.display = '';
    if (barTitle) barTitle.innerHTML = '⚙️ Classic Tomato64 Wireless Configuration';
  }
};
</script>
<!-- OPENWRT_LUCI_STYLE -->
<style>
  #content .section-title {
    font-size: 15px !important; font-weight: 700 !important; color: #f8fafc !important;
    background: rgba(15, 23, 42, 0.9) !important; border: 1px solid rgba(255, 255, 255, 0.09) !important;
    border-bottom: none !important; border-radius: 12px 12px 0 0 !important;
    padding: 14px 20px !important; margin: 16px 0 0 0 !important;
  }
  #content .section {
    background: rgba(15, 23, 42, 0.78) !important; border: 1px solid rgba(255, 255, 255, 0.09) !important;
    border-radius: 0 0 12px 12px !important; padding: 18px 22px !important; margin: 0 0 16px 0 !important;
    box-shadow: 0 8px 24px rgba(0, 0, 0, 0.25) !important;
  }
  #content ul.tabs {
    display: flex !important; flex-wrap: wrap !important; gap: 6px !important;
    border-bottom: 1px solid rgba(255, 255, 255, 0.14) !important;
    padding: 0 0 0 2px !important; margin: 0 0 18px 0 !important; list-style: none !important;
    background: transparent !important;
  }
  #content ul.tabs li { margin: 0 !important; padding: 0 !important; background: transparent !important; border: none !important; }
  #content ul.tabs li a {
    display: inline-block !important; padding: 8px 16px !important; border-radius: 8px 8px 0 0 !important;
    background: rgba(30, 41, 59, 0.55) !important; color: #94a3b8 !important;
    border: 1px solid rgba(255, 255, 255, 0.07) !important; border-bottom: none !important;
    font-size: 12.5px !important; font-weight: 600 !important; text-decoration: none !important;
    box-shadow: none !important; transition: all 0.15s ease !important;
  }
  #content ul.tabs li a:hover { background: rgba(51, 65, 85, 0.75) !important; color: #f8fafc !important; }
  #content ul.tabs li a.active {
    background: rgba(0, 208, 182, 0.15) !important; color: #00d0b6 !important;
    border-color: rgba(0, 208, 182, 0.45) !important; box-shadow: inset 0 2px 0 #00d0b6 !important;
  }
  #content table.fields {
    width: 100% !important; border-collapse: collapse !important;
    background: rgba(30, 41, 59, 0.35) !important; border: 1px solid rgba(255, 255, 255, 0.06) !important;
    border-radius: 10px !important; overflow: hidden !important;
  }
  #content table.fields tr { border-bottom: 1px solid rgba(255, 255, 255, 0.05) !important; }
  #content table.fields tr:last-child { border-bottom: none !important; }
  #content table.fields td.title {
    width: 240px !important; padding: 12px 18px !important; color: #cbd5e1 !important;
    font-weight: 600 !important; font-size: 13px !important; text-align: right !important;
    background: rgba(15, 23, 42, 0.25) !important; border-right: 1px solid rgba(255, 255, 255, 0.04) !important;
  }
  #content table.fields td.content { padding: 10px 18px !important; color: #f1f5f9 !important; }
  #content table.fields input[type="text"], #content table.fields input[type="password"], #content table.fields select {
    background: #1e293b !important; border: 1px solid rgba(255, 255, 255, 0.15) !important;
    color: #fff !important; padding: 7px 12px !important; border-radius: 7px !important; min-width: 220px !important;
  }
</style>
<script>
window.glSwitchView = function(showClassic, phyIdx) {
  var content = document.getElementById('content');
  var wrap = document.getElementById('gl-wifi-wrap');
  var bar = document.getElementById('gl-classic-bar');
  if (content) {
    var kids = content.children;
    for (var i = 0; i < kids.length; i++) {
      if (kids[i].id !== 'gl-wifi-wrap' && kids[i].id !== 'gl-classic-bar') {
        kids[i].style.display = showClassic ? '' : 'none';
      }
    }
  }
  if (wrap) wrap.style.display = showClassic ? 'none' : 'block';
  if (bar) bar.style.display = showClassic ? 'flex' : 'none';

  var barTitle = bar ? bar.querySelector('span') : null;
  var names = { 0: '2.4 GHz (phy0)', 1: '5 GHz (phy1)', 2: '6 GHz (phy2)' };
  var devTabs = document.querySelector('#content .section > ul.tabs');

  if (showClassic && typeof phyIdx === 'number') {
    if (typeof tabSelect === 'function') tabSelect('phy' + phyIdx);
    if (devTabs) devTabs.style.display = 'none';
    if (barTitle) barTitle.innerHTML = '⚙️ Configuring ' + (names[phyIdx] || ('phy' + phyIdx));
  } else if (showClassic) {
    if (devTabs) devTabs.style.display = 'flex';
    if (barTitle) barTitle.innerHTML = '⚙️ Classic Tomato64 Wireless Configuration';
  }
};
</script>
<!-- END_OPENWRT_LUCI_STYLE -->
<style>
  #content ul.tabs.gl-hide-tabs { display: none !important; }
</style>
<script>
(function(){
  var origSwitch = window.glSwitchView;
  window.glSwitchView = function(showClassic, phyIdx) {
    if (origSwitch) origSwitch(showClassic, phyIdx);
    var firstTabs = document.querySelector('#content .section ul.tabs');
    if (firstTabs) {
      if (showClassic && typeof phyIdx === 'number') {
        firstTabs.classList.add('gl-hide-tabs');
      } else {
        firstTabs.classList.remove('gl-hide-tabs');
      }
    }
  };
})();
</script>
<style>
  .gl-hide-dev-tabs { display: none !important; }
</style>
<script>
(function(){
  var oldSw = window.glSwitchView;
  window.glSwitchView = function(showClassic, phyIdx) {
    if (oldSw) oldSw(showClassic, phyIdx);
    var p0 = document.getElementById('phy0-tab');
    var devTabs = p0 ? p0.previousElementSibling : null;
    if (devTabs) {
      if (showClassic && typeof phyIdx === 'number') {
        devTabs.classList.add('gl-hide-dev-tabs');
      } else {
        devTabs.classList.remove('gl-hide-dev-tabs');
      }
    }
  };
})();
</script>
<script>
(function(){
  var prevSw = window.glSwitchView;
  window.glSwitchView = function(showClassic, phyIdx) {
    if (prevSw) prevSw(showClassic, phyIdx);
    var links = document.querySelectorAll('#content a');
    for (var i = 0; i < links.length; i++) {
      var txt = (links[i].textContent || '').trim();
      if (txt === 'phy0' || txt === 'phy1' || txt === 'phy2') {
        var ul = links[i].closest('ul') || links[i].parentElement;
        if (ul) {
          if (showClassic && typeof phyIdx === 'number') {
            ul.style.setProperty('display', 'none', 'important');
          } else {
            ul.style.removeProperty('display');
          }
        }
        break;
      }
    }
  };
})();
</script>
<style>
  .gl-badges { display: flex !important; align-items: center !important; gap: 8px !important; flex-wrap: wrap !important; }
  .gl-badge { display: inline-flex !important; align-items: center !important; gap: 6px !important; padding: 4px 10px !important; line-height: 1.2 !important; height: auto !important; }
  .gl-badge svg { display: inline-block !important; width: 13px !important; height: 13px !important; min-width: 13px !important; max-width: 13px !important; max-height: 13px !important; margin: 0 !important; padding: 0 !important; vertical-align: middle !important; background: none !important; }
</style>
<script>
(function(){
  var I_WIFI = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.3" stroke-linecap="round" stroke-linejoin="round"><path d="M5 12.55a11 11 0 0 1 14.08 0"/><path d="M1.42 9a16 16 0 0 1 21.16 0"/><path d="M8.53 16.11a6 6 0 0 1 6.95 0"/><circle cx="12" cy="20" r="1"/></svg>';
  var I_LOCK = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.3" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="11" width="18" height="11" rx="2" ry="2"/><path d="M7 11V7a5 5 0 0 1 10 0v4"/></svg>';
  var I_CH   = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.3" stroke-linecap="round" stroke-linejoin="round"><path d="M4.9 19.1C1 15.2 1 8.8 4.9 4.9"/><path d="M7.8 16.2c-2.3-2.3-2.3-6.1 0-8.5"/><circle cx="12" cy="12" r="2"/><path d="M16.2 7.8c2.3 2.3 2.3 6.1 0 8.5"/><path d="M19.1 4.9C23 8.8 23 15.1 19.1 19"/></svg>';
  var I_NET  = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.3" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="10"/><line x1="2" y1="12" x2="22" y2="12"/><path d="M12 2a15.3 15.3 0 0 1 4 10 15.3 15.3 0 0 1-4 10 15.3 15.3 0 0 1-4-10 15.3 15.3 0 0 1 4-10z"/></svg>';

  window.addEventListener('load', function() {
    setTimeout(function() {
      var badges = document.querySelectorAll('#gl-wifi-wrap .gl-badge');
      for (var i = 0; i < badges.length; i++) {
        var b = badges[i];
        var txt = b.textContent.trim();
        if (txt === 'Shown' || txt === 'Hidden') b.innerHTML = I_WIFI + '<span>' + txt + '</span>';
        else if (b.classList.contains('sec') && txt.indexOf('MLO') === -1) b.innerHTML = I_LOCK + '<span>' + txt + '</span>';
        else if (b.classList.contains('ch')) b.innerHTML = I_CH + '<span>' + txt.replace(/^📡\s*/, '') + '</span>';
        else if (b.classList.contains('net')) b.innerHTML = I_NET + '<span>' + txt.replace(/^🌐\s*/, '') + '</span>';
      }
    }, 250);
  });
})();
</script>
<!-- AI_2027_THEME -->
<style>
  /* Paleta AI 2027: Carbon Black (#0a0d14) + Obsidian (#111622) + Electric Cyan (#00d2ff) */
  #gl-wifi-wrap .gl-title { color: #f8fafc !important; letter-spacing: 0.3px !important; }
  #gl-wifi-wrap .gl-card {
    background: linear-gradient(180deg, rgba(14, 18, 27, 0.94) 0%, rgba(10, 13, 20, 0.96) 100%) !important;
    border: 1px solid rgba(0, 210, 255, 0.16) !important;
    box-shadow: 0 8px 28px rgba(0, 0, 0, 0.45) !important;
  }
  #gl-wifi-wrap .gl-sec-hdr {
    color: #00d2ff !important;
    border-bottom: 1px solid rgba(0, 210, 255, 0.14) !important;
    text-transform: none !important;
  }
  #gl-wifi-wrap .gl-mlo-banner {
    background: rgba(0, 210, 255, 0.06) !important;
    border: 1px solid rgba(0, 210, 255, 0.22) !important;
  }
  #gl-wifi-wrap .gl-band-box {
    background: rgba(18, 23, 34, 0.88) !important;
    border: 1px solid rgba(255, 255, 255, 0.07) !important;
    transition: border-color 0.2s ease !important;
  }
  #gl-wifi-wrap .gl-band-box:hover {
    border-color: rgba(0, 210, 255, 0.32) !important;
  }
  #gl-wifi-wrap .gl-dot {
    background: #00e5ff !important;
    box-shadow: 0 0 10px rgba(0, 229, 255, 0.8) !important;
  }
  #gl-wifi-wrap .gl-dot.off {
    background: #475569 !important;
    box-shadow: none !important;
  }
  #gl-wifi-wrap input:checked + .gl-slider {
    background: linear-gradient(90deg, #00b4d8 0%, #00e5ff 100%) !important;
  }
  #gl-wifi-wrap .gl-btn-primary, #gl-classic-bar .gl-btn-primary, #gl-mlo-modal .gl-btn-primary {
    background: linear-gradient(135deg, #0096ff 0%, #0066ff 100%) !important;
    border: 1px solid rgba(0, 210, 255, 0.35) !important;
    box-shadow: 0 4px 14px rgba(0, 136, 255, 0.3) !important;
  }
  #gl-wifi-wrap .gl-mode-btn, #gl-mlo-modal .gl-mode-btn {
    background: rgba(0, 210, 255, 0.1) !important;
    color: #38bdf8 !important;
    border: 1px solid rgba(0, 210, 255, 0.3) !important;
  }
  #gl-wifi-wrap .gl-pass-wrap {
    background: rgba(9, 12, 18, 0.85) !important;
    border: 1px solid rgba(0, 210, 255, 0.14) !important;
  }
  #gl-wifi-wrap .gl-badge {
    background: rgba(0, 210, 255, 0.1) !important;
    color: #38bdf8 !important;
    border-color: rgba(0, 210, 255, 0.25) !important;
  }
  #gl-wifi-wrap .gl-badge.sec {
    background: rgba(0, 229, 255, 0.12) !important;
    color: #00e5ff !important;
    border-color: rgba(0, 229, 255, 0.3) !important;
  }
  #gl-wifi-wrap .gl-badge.ch {
    background: rgba(59, 130, 246, 0.12) !important;
    color: #60a5fa !important;
    border-color: rgba(59, 130, 246, 0.28) !important;
  }

  /* Aceeasi paleta AI 2027 si pentru setarile LuCI la clic pe rotita */
  #content .section-title {
    background: #0c0f16 !important;
    color: #00d2ff !important;
    border: 1px solid rgba(0, 210, 255, 0.18) !important;
    border-bottom: none !important;
  }
  #content .section {
    background: rgba(11, 14, 21, 0.94) !important;
    border: 1px solid rgba(0, 210, 255, 0.18) !important;
  }
  #content ul.tabs li a.active {
    background: rgba(0, 210, 255, 0.14) !important;
    color: #00e5ff !important;
    border-color: rgba(0, 210, 255, 0.45) !important;
    box-shadow: inset 0 2px 0 #00e5ff !important;
  }
  #content table.fields {
    background: rgba(16, 20, 30, 0.75) !important;
    border-color: rgba(255, 255, 255, 0.06) !important;
  }
  #content table.fields td.title {
    background: rgba(10, 13, 19, 0.6) !important;
  }
</style>
<!-- END_AI_2027_THEME -->
