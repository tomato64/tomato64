<!DOCTYPE html>
<!--
	Tomato GUI
	USB Support - !!TB

	For use with Tomato Firmware only.
	No part of this file may be used without permission.
-->
<html lang="en-GB">
<head>
<meta http-equiv="content-type" content="text/html;charset=utf-8">
<meta name="robots" content="noindex,nofollow">
<title>[<% ident(); %>] NAS: USB Support</title>
<link rel="stylesheet" type="text/css" href="tomato.css?r=@GIT_HASH@">
<% css(); %>
<script src="tomato.js?r=@GIT_HASH@"></script>

<script>

//	<% nvram("usb_enable,usb_uhci,usb_ohci,usb_usb2,usb_usb3,usb_mmc,usb_storage,usb_printer,usb_printer_bidirect,usb_automount,usb_fs_ext3,usb_fs_ext4,usb_fs_fat,usb_fs_exfat,usb_fs_zfs,usb_fs_zfs_automount,zfs_mount_script,usb_fs_ntfs,usb_ntfs_driver,usb_fs_hfs,usb_hfs_driver,script_usbmount,script_usbumount,script_usbhotplug,idle_enable,usb_apcupsd,usb_apcupsd_custom"); %>

//	<% usbdevices(); %>

list = [];

var xob = null;

function _umountHost(host) {
	form.submitHidden('usbcmd.cgi', { remove: host });
}

function _mountHost(host) {
	form.submitHidden('usbcmd.cgi', { mount: host });
}

function _forceRefresh() {
	if (!ref.running) ref.once = 1;
	ref.start();
}

function umountHost(a, host) {
	if (xob) return;

	if ((xob = new XmlHttp()) == null) {
		_umountHost(host);
		return;
	}

	a = E(a);
	a.innerHTML = 'Please wait...';

	xob.onCompleted = function(text, xml) {
		var usb = decodeArray(text, 'usb');
		if (usb.length == 1) {
			if (usb[0] != 0)
				ferror.set(a, 'The device is busy. Please make sure no applications are using it, and try again.', 0);
		}
		xob = null;
		_forceRefresh();
	}

	xob.onError = function() {
		xob = null;
		_forceRefresh();
	}

	xob.post('usbcmd.cgi', 'remove='+escapeCGI(host));
}

function mountHost(a, host) {
	if (xob) return;

	if ((xob = new XmlHttp()) == null) {
		_mountHost(host);
		return;
	}

	a = E(a);
	a.innerHTML = 'Please wait...';

	xob.onCompleted = function(text, xml) {
		var usb = decodeArray(text, 'usb');
		if (usb.length == 1) {
			if (usb[0] == 0)
				ferror.set(a, 'Failed to mount. Verify the device is plugged in, and try again.', 0);
		}
		xob = null;
		_forceRefresh();
	}

	xob.onError = function() {
		xob = null;
		_forceRefresh();
	}

	xob.post('usbcmd.cgi', 'mount='+escapeCGI(host));
}

var ref = new TomatoRefresh('update.cgi', 'exec=usbdevices', 5);

ref.refresh = function(text) {
	try {
		usbdev = decodeArray(text, 'usbdev');
	}
	catch (ex) {
		return;
	}
	dg.removeAllData();
	dg.populate();
	dg.resort();
}

var dg = new TomatoGrid();

dg.setup = function() {
	this.init('usb-grid', 'sort');
	this.headerSet(['Type', 'Host', 'Description', 'Mounted?']);
	this.populate();
	this.sort(1);
}

dg.populate = function() {
	var i, j, k, a, b, c, e, s, desc, d, parts, p;

	list = [];

	for (i = 0; i < list.length; ++i) {
		list[i].type = '';
		list[i].host = '';
		list[i].vendor = '';
		list[i].product = '';
		list[i].serial = '';
		list[i].discs = [];
		list[i].is_mounted = 0;
	}
	
	for (i = usbdev.length - 1; i >= 0; --i) {
		a = usbdev[i];
		e = {
			type: a[0],
			host: a[1],
			vendor: a[2],
			product: a[3],
			serial: a[4],
			discs: a[5],
			is_mounted: a[6]
		};
		list.push(e);
	}

	for (i = list.length - 1; i >= 0; --i) {
		e = list[i];

		if (e.type != 'Storage')
			s = '<br>';
		else {
			if (xob)
				s = ((e.is_mounted == 0) ? 'No' : 'Yes')+'<br><small>Please wait...<\/small>';
			else if (e.is_mounted == 0) {
				var host = escapeHTML((''+e.host).replace(/\\/g, '\\\\').replace(/'/g, "\\'").replace(/[\r\n]/g, ''));
				s = 'No<br><small class="pics"><a href="javascript:mountHost(\'L'+i+'\',\''+host+'\')" title="Mount all Partitions of Storage Device" id="L'+i+'">[ Mount ]<\/a><\/small>';
			}
			else {
				var host = escapeHTML((''+e.host).replace(/\\/g, '\\\\').replace(/'/g, "\\'").replace(/[\r\n]/g, ''));
				s = 'Yes<br><small class="pics"><a href="javascript:umountHost(\'L'+i+'\',\''+host+'\')" title="Safely Remove Storage Device" id="L'+i+'">[ Unmount ]<\/a><\/small>';
			}
		}
		desc = escapeHTML((e.vendor+' '+e.product).trim())+(!e.serial ? '' : ' [Serial No: '+escapeHTML(''+e.serial)+']');
		if (e.discs) {
			for (j = 0; j <= e.discs.length - 1; ++j) {
				d = e.discs[j];
				parts = d[1];
				for (k = 0; k <= parts.length - 1; ++k) {
					p = parts[k];
					if (p) {
						desc = desc+'<small><br>Partition \''+escapeHTML(''+p[0])+'\''+(p[3] != '' ? ' '+escapeHTML(''+p[3]) : '')+
							((p[5] != 0) ? ' ('+doScaleSize(p[5], 0)+
							((p[1] == 1) ? ' / '+doScaleSize(p[6], 0)+' free' : '')+
							')' : '')+' is '+
							((p[1] != 0) ? '' : 'not ')+((p[3] == 'swap') ? 'active' : 'mounted')+
							((p[2] != '') ? ' on '+escapeHTML(''+p[2]) : '');
						desc = desc+'<\/small>';
					}
				}
			}
		}
		this.insert(-1, e, [escapeHTML(''+e.type), escapeHTML(''+e.host), desc, s], false);
	}

	list = [];
}

dg.sortCompare = function(a, b) {
	var col = this.sortColumn;
	var ra = a.getRowData();
	var rb = b.getRowData();
	var r;

	switch (col) {
	case 1:
		if (ra.type == 'Storage' && ra.type == rb.type)
			r = cmpInt(ra.host, rb.host);
		else
			r = cmpText(ra.host, rb.host);
		break;
	default:
		r = cmpText(a.cells[col].innerHTML, b.cells[col].innerHTML);
	}

	return this.sortAscending ? r : -r;
}

function verifyFields(focused, quiet) {

/* TOMATO64-BEGIN */
	E('_f_storage').checked = 1;
	E('_f_ext4').checked = 1;
	E('_f_ntfs').checked = 1;
	E('_f_fat').checked = 1;
	E('_f_exfat').checked = 1;
	E('_f_hfs').checked = 1;
/* TOMATO64-END */

	var b = !E('_f_usb').checked;
	var a = !E('_f_storage').checked;

/* TOMATO64-REMOVE-BEGIN */
	E('_f_uhci').disabled = b || nvram.usb_uhci == -1;
	E('_f_ohci').disabled = b || nvram.usb_ohci == -1;
	E('_f_usb2').disabled = b;
/* TOMATO64-REMOVE-END */
/* BCMARM-BEGIN */
	E('_f_usb3').disabled = b || nvram.usb_usb3 == -1;
/* BCMARM-END */
	E('_f_print').disabled = b;
	E('_f_storage').disabled = b;

/* MICROSD-BEGIN */
	E('_f_mmc').disabled = a || b || nvram.usb_mmc == -1;
	elem.display(PR('_f_mmc'), nvram.usb_mmc != -1);
/* MICROSD-END */

/* BCMARM-BEGIN */
	E('_f_ext4').disabled = b || a;
	E('_f_exfat').disabled = b || a;
/* BCMARM-END */
/* BCMARM-NO-BEGIN */
	E('_f_ext3').disabled = b || a;
/* BCMARM-NO-END */

	E('_f_fat').disabled = b || a;
	E('_f_idle_enable').disabled = b || a;
/* UPS-BEGIN */
	E('_f_usb_apcupsd').disabled = b;
	E('_f_usb_apcupsd_custom').disabled = b || !E('_f_usb_apcupsd').checked;
/* UPS-END */
/* NTFS-BEGIN */
	E('_f_ntfs').disabled = b || a;
/* TOMATO64-REMOVE-BEGIN */
/* BCMARM-BEGIN */
	E('_usb_ntfs_driver').disabled = b || a || !E('_f_ntfs').checked;
/* BCMARM-END */
/* TOMATO64-REMOVE-END */
/* NTFS-END */
/* HFS-BEGIN */
	E('_f_hfs').disabled = b || a;
/* TOMATO64-REMOVE-BEGIN */
/* BCMARM-BEGIN */
	E('_usb_hfs_driver').disabled = b || a || !E('_f_hfs').checked;
/* BCMARM-END */
/* TOMATO64-REMOVE-END */
/* HFS-END */
/* ZFS-BEGIN */
	E('_f_zfs').disabled = b || a;
/* ZFS-END */
	E('_f_automount').disabled = b || a;
	E('_f_bprint').disabled = b || !E('_f_print').checked;

	elem.display(PR('_f_automount'), !b && !a);
	elem.display(PR('_script_usbmount'), PR('_script_usbumount'), !b && !a && E('_f_automount').checked);
	elem.display(PR('_script_usbhotplug'), !b && (!a || E('_f_print').checked));

/* ZFS-BEGIN */
	elem.display(PR('_f_zfs_automount'), !b && !a && E('_f_zfs').checked);
	elem.display(PR('_zfs_mount_script'), !b && !a && E('_f_zfs').checked && !E('_f_zfs_automount').checked);
/* ZFS-END */

	if (!v_length('_script_usbmount', quiet, 0, 2048)) return 0;
	if (!v_length('_script_usbumount', quiet, 0, 2048)) return 0;
	if (!v_length('_script_usbhotplug', quiet, 0, 2048)) return 0;
/* ZFS-BEGIN */
	if (!v_length('_zfs_mount_script', quiet, 0, 2048)) return 0;
/* ZFS-END */

	return 1;
}

function save() {
	var fom;

	if (!verifyFields(null, 0)) return;

	fom = E('t_fom');
	fom.usb_enable.value = E('_f_usb').checked ? 1 : 0;
/* TOMATO64-REMOVE-BEGIN */
	fom.usb_uhci.value = nvram.usb_uhci == -1 ? -1 : (E('_f_uhci').checked ? 1 : 0);
	fom.usb_ohci.value = nvram.usb_ohci == -1 ? -1 : (E('_f_ohci').checked ? 1 : 0);
	fom.usb_usb2.value = E('_f_usb2').checked ? 1 : 0;
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
	fom.usb_uhci.value = -1;
	fom.usb_ohci.value = 1;
	fom.usb_usb2.value = 1;
/* TOMATO64-END */

/* BCMARM-BEGIN */
	if (nvram.usb_usb3 == 0 && E('_f_usb3').checked) {
		alert('Please note that enabling USB 3.0 may adversely affect your 2.4G wireless range');
		nvram.usb_usb3 = 1; /* reset */
	}
	fom.usb_usb3.value = E('_f_usb3').checked ? 1 : 0;
/* BCMARM-END */
	fom.usb_storage.value = E('_f_storage').checked ? 1 : 0;
	fom.usb_printer.value = E('_f_print').checked ? 1 : 0;
	fom.usb_printer_bidirect.value = E('_f_bprint').checked ? 1 : 0;
/* MICROSD-BEGIN */
	fom.usb_mmc.value = nvram.usb_mmc == -1 ? -1 : (E('_f_mmc').checked ? 1 : 0);
/* MICROSD-END */
/* BCMARM-BEGIN */
	fom.usb_fs_ext4.value = E('_f_ext4').checked ? 1 : 0;
	fom.usb_fs_exfat.value = E('_f_exfat').checked ? 1 : 0;
/* BCMARM-END */
/* BCMARM-NO-BEGIN */
	fom.usb_fs_ext3.value = E('_f_ext3').checked ? 1 : 0;
/* BCMARM-NO-END */
	fom.usb_fs_fat.value = E('_f_fat').checked ? 1 : 0;
/* NTFS-BEGIN */
	fom.usb_fs_ntfs.value = E('_f_ntfs').checked ? 1 : 0;
/* NTFS-END */
/* HFS-BEGIN */
	fom.usb_fs_hfs.value = E('_f_hfs').checked ? 1 : 0;
/* HFS-END */
/* ZFS-BEGIN */
	fom.usb_fs_zfs.value = E('_f_zfs').checked ? 1 : 0;
	fom.usb_fs_zfs_automount.value = E('_f_zfs_automount').checked ? 1 : 0;
/* ZFS-END */
	fom.usb_automount.value = E('_f_automount').checked ? 1 : 0;
	fom.idle_enable.value = E('_f_idle_enable').checked ? 1 : 0;
/* UPS-BEGIN */
	fom.usb_apcupsd.value = E('_f_usb_apcupsd').checked ? 1 : 0;
	fom.usb_apcupsd_custom.value = E('_f_usb_apcupsd_custom').checked ? 1 : 0;
/* UPS-END */

	form.submit(fom, 1);
}

function earlyInit() {
	dg.setup();
	verifyFields(null, true);
	insOvl();
}

function init() {
	dg.recolor();
	ref.start();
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

<input type="hidden" name="_nextpage" value="nas-usb.asp">
<input type="hidden" name="_service" value="usb-restart">

<input type="hidden" name="usb_enable">
<input type="hidden" name="usb_uhci">
<input type="hidden" name="usb_ohci">
<input type="hidden" name="usb_usb2">
<!-- BCMARM-BEGIN -->
<input type="hidden" name="usb_usb3">
<!-- BCMARM-END -->
<!-- MICROSD-BEGIN -->
<input type="hidden" name="usb_mmc">
<!-- MICROSD-END -->
<input type="hidden" name="usb_storage">
<input type="hidden" name="usb_printer">
<input type="hidden" name="usb_printer_bidirect">
<!-- BCMARM-BEGIN -->
<input type="hidden" name="usb_fs_ext4">
<input type="hidden" name="usb_fs_exfat">
<!-- BCMARM-END -->
<!-- BCMARM-NO-BEGIN -->
<input type="hidden" name="usb_fs_ext3">
<!-- BCMARM-NO-END -->
<input type="hidden" name="usb_fs_fat">
<!-- NTFS-BEGIN -->
<input type="hidden" name="usb_fs_ntfs">
<!-- NTFS-END -->
<!-- HFS-BEGIN -->
<input type="hidden" name="usb_fs_hfs">
<!-- HFS-END -->
<!-- ZFS-BEGIN -->
<input type="hidden" name="usb_fs_zfs">
<input type="hidden" name="usb_fs_zfs_automount">
<!-- ZFS-END -->
<input type="hidden" name="usb_automount">
<input type="hidden" name="idle_enable">
<!-- UPS-BEGIN -->
<input type="hidden" name="usb_apcupsd">
<input type="hidden" name="usb_apcupsd_custom">
<!-- UPS-END -->

<!-- / / / -->

<div class="section-title">USB Support</div>
<div class="section">
	<script>
		createFieldTable('', [
			{ title: 'Core USB Support', name: 'f_usb', type: 'checkbox', value: nvram.usb_enable == 1 },
/* BCMARM-BEGIN */
				{ title: 'USB 3.0 Support', indent: 2, name: 'f_usb3', type: 'checkbox', value: nvram.usb_usb3 == 1 },
/* BCMARM-END */
/* TOMATO64-REMOVE-BEGIN */
				{ title: 'USB 2.0 Support', indent: 2, name: 'f_usb2', type: 'checkbox', value: nvram.usb_usb2 == 1 },
				{ title: 'USB 1.1 Support', indent: 2, multi: [
					{ suffix: '&nbsp; OHCI &nbsp;&nbsp;&nbsp;', name: 'f_ohci', type: 'checkbox', value: nvram.usb_ohci == 1 },
					{ suffix: '&nbsp; UHCI &nbsp;',	name: 'f_uhci', type: 'checkbox', value: nvram.usb_uhci == 1 }
			] },
/* TOMATO64-REMOVE-END */
			null,
			{ title: 'USB Printer Support', name: 'f_print', type: 'checkbox', value: nvram.usb_printer == 1 },
				{ title: 'Bidirectional copying', indent: 2, name: 'f_bprint', type: 'checkbox', value: nvram.usb_printer_bidirect == 1 },
			null,
			{ title: 'USB Storage Support', name: 'f_storage', type: 'checkbox', value: nvram.usb_storage == 1 },
				{ title: 'File Systems Support', indent: 2, multi: [
/* BCMARM-BEGIN */
					{ suffix: '&nbsp; Ext2 / Ext3 / Ext4 * &nbsp;&nbsp;&nbsp;', name: 'f_ext4', type: 'checkbox', value: nvram.usb_fs_ext4 == 1 },
/* BCMARM-END */
/* BCMARM-NO-BEGIN */
					{ suffix: '&nbsp; Ext2 / Ext3 &nbsp;&nbsp;&nbsp;', name: 'f_ext3', type: 'checkbox', value: nvram.usb_fs_ext3 == 1 },
/* BCMARM-NO-END */
/* NTFS-BEGIN */
					{ suffix: '&nbsp; NTFS &nbsp;&nbsp;&nbsp;', name: 'f_ntfs', type: 'checkbox', value: nvram.usb_fs_ntfs == 1 },
/* NTFS-END */
					{ suffix: '&nbsp; FAT &nbsp;', name: 'f_fat', type: 'checkbox', value: nvram.usb_fs_fat == 1 }
/* BCMARM-BEGIN */
					,{ suffix: '&nbsp; exFAT &nbsp;', name: 'f_exfat', type: 'checkbox', value: nvram.usb_fs_exfat == 1 }
/* BCMARM-END */
/* HFS-BEGIN */
					,{ suffix: '&nbsp; HFS / HFS+ &nbsp;', name: 'f_hfs', type: 'checkbox', value: nvram.usb_fs_hfs == 1 }
/* HFS-END */

/* ZFS-BEGIN */
					,{ suffix: '&nbsp; ZFS &nbsp;', name: 'f_zfs', type: 'checkbox', value: nvram.usb_fs_zfs == 1 }
/* ZFS-END */
				] },
/* TOMATO64-REMOVE-BEGIN */
/* BCMARM-BEGIN */
/* NTFS-BEGIN */
				{ title: 'NTFS Driver', indent: 2, name: 'usb_ntfs_driver', type: 'select', options: [
					['ntfs3g','Open NTFS-3G driver'],
/* TUXERA-BEGIN */
					['tuxera','Tuxera driver'],
/* TUXERA-END */
/* PARAGON-BEGIN */
					['paragon','Paragon driver'],
/* PARAGON-END */
				], value: nvram.usb_ntfs_driver },
/* NTFS-END */
/* HFS-BEGIN */
				{ title: 'HFS/HFS+ Driver', indent: 2, name: 'usb_hfs_driver', type: 'select', options: [
					['kernel','Open HFS/HFS+ driver'],
/* TUXERAHFS-BEGIN */
					['tuxera','Tuxera driver'],
/* TUXERAHFS-END */
				], value: nvram.usb_hfs_driver },
/* HFS-END */
/* BCMARM-END */
/* TOMATO64-REMOVE-END */
/* MICROSD-BEGIN */
				{ title: 'SD/MMC Card Support', indent: 2, name: 'f_mmc', type: 'checkbox', value: nvram.usb_mmc == 1 },
/* MICROSD-END */
				{ title: 'Automount', indent: 2, name: 'f_automount', type: 'checkbox',
					suffix: '&nbsp; <small>Automatically mount all partitions to sub-directories in <i>/mnt<\/i>.<\/small>', value: nvram.usb_automount == 1 },
/* ZFS-BEGIN */
				{ title: 'ZFS Automount', indent: 2, name: 'f_zfs_automount', type: 'checkbox',
					suffix: '&nbsp; <small>Automatically mount all zfs partitions.<\/small>', value: nvram.usb_fs_zfs_automount == 1 },
/* ZFS-END */
				{ title: 'Run after mounting', indent: 2, name: 'script_usbmount', type: 'textarea', value: nvram.script_usbmount },
				{ title: 'Run before unmounting', indent: 2, name: 'script_usbumount', type: 'textarea', value: nvram.script_usbumount },
/* ZFS-BEGIN */
				{ title: 'ZFS Custom Mounting', indent: 2, name: 'zfs_mount_script', type: 'textarea', value: nvram.zfs_mount_script },
/* ZFS-END */
				{ title: 'HDD Spindown', indent: 2, name: 'f_idle_enable', type: 'checkbox', suffix: '&nbsp; <small>Spin down each HDD when idle. No need to use with flash drive.<\/small>', value: nvram.idle_enable == 1 },
			null,
/* UPS-BEGIN */
			{ title: 'Run APCUPSD Daemon', name: 'f_usb_apcupsd', type: 'checkbox',
				suffix: '&nbsp; <small>Required by UPS Monitor (APC Uninterruptible Power Supply)<\/small>', value: nvram.usb_apcupsd == 1 },
				{ title: 'Custom Config File', indent: 2, name: 'f_usb_apcupsd_custom', type: 'checkbox',
					suffix: '&nbsp; <small>(located /etc/apcupsd.conf)<\/small>', value: nvram.usb_apcupsd_custom == 1 },
/* UPS-END */
			{ title: 'Hotplug script<br><small>(called when any USB device is attached or removed)<\/small>', name: 'script_usbhotplug', type: 'textarea', value: nvram.script_usbhotplug },
			null,
/* BCMARM-BEGIN */
			{ text: '<small>* incomplete because of old kernel version: add \'-O^metadata_csum\' when you create ext4 filesystem.<\/small>' },
/* BCMARM-END */
			{ text: '<small>Some of the changes will take effect only after a restart.<\/small>' }
		]);
	</script>
</div>

<!-- / / / -->

<div class="section-title">Attached Devices</div>
<div class="section">
	<div class="tomato-grid" id="usb-grid"></div>
	<div id="usb-controls">
		<img src="spin.svg" id="refresh-spinner" alt="">
	</div>
</div>

<!-- / / / -->

<script>writeFooter();</script>

</td></tr>
</table>
</form>
<script>earlyInit();</script>
</body>
</html>
