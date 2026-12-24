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
<title>[<% ident(); %>] Admin: Upgrade</title>
<link rel="stylesheet" type="text/css" href="tomato.css">
<% css(); %>
<script src="tomato.js?r=@GIT_HASH@"></script>

<script>

/* TOMATO64-REMOVE-BEGIN */
//	<% nvram("jffs2_on,jffs2_auto_unmount,remote_upgrade"); %>
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
//	<% nvram("jffs2_on,jffs2_auto_unmount,remote_upgrade,t_model_name,t_boot_type"); %>
/* TOMATO64-END */

//	<% sysinfo(); %>

var cmdresult = '';
var xob = null;
var currentFilename = '';

/* TOMATO64-BEGIN */
// BCM53XX devices: t_model_name comes from the device tree; map model -> update
// filename slug. Defined once at module scope so both upgrade() (filename
// validation) and the firmware-hint text below stay in sync. These devices ship
// a bare ".trx" sysupgrade image (the native Broadcom firmware container), not a
// ".tzst" wrapper.
var bcm53xxDevices = {
	'Asus RT-AC56U (BCM4708)': 'asus-rt-ac56u',
	'Asus RT-AC68U (BCM4708)': 'asus-rt-ac68u',
	'Buffalo WZR-1750DHP (BCM4708)': 'buffalo-wzr-1750dhp',
	'Linksys EA6300 V1': 'linksys-ea6300-v1',
	'Linksys EA6500 V2': 'linksys-ea6500-v2',
	'Linksys EA6900': 'linksys-ea6900',
	'Netgear R6250 V1 (BCM4708)': 'netgear-r6250',
	'Netgear R6300 V2 (BCM4708)': 'netgear-r6300-v2',
	'Netgear R6400': 'netgear-r6400',
	'Asus RT-N18U (BCM47081)': 'asus-rt-n18u',
	'Buffalo WZR-600DHP2 (BCM47081)': 'buffalo-wzr-600dhp2',
	'Buffalo WZR-900DHP (BCM47081)': 'buffalo-wzr-900dhp',
	'ASUS RT-AC3200': 'asus-rt-ac3200',
	'Asus RT-AC87U': 'asus-rt-ac87u',
	'Buffalo WXR-1900DHP': 'buffalo-wxr-1900dhp',
	'Linksys EA9200': 'linksys-ea9200',
	'Netgear R6900': 'netgear-r6900',
	'Netgear R7000': 'netgear-r7000',
	'Netgear R7900': 'netgear-r7900',
	'Netgear R8000 (BCM4709)': 'netgear-r8000',
	'TP-LINK Archer C9 V1': 'tplink-archer-c9-v1',
	'ASUS RT-AC3100': 'asus-rt-ac3100',
	'ASUS RT-AC5300': 'asus-rt-ac5300',
	'ASUS RT-AC88U': 'asus-rt-ac88u',
	'D-Link DIR-885L': 'dlink-dir-885l',
	'D-Link DIR-890L': 'dlink-dir-890l',
	'Linksys EA9500': 'linksys-panamera',
	'Netgear R8500': 'netgear-r8500',
	'Phicomm K3': 'phicomm-k3',
	'D-Link DWL-8610AP': 'dlink-dwl-8610ap'
};

// Expected update-file extension for the current model:
//   MT3600BE, BE12 Pro -> OpenWrt sysupgrade tar (-sysupgrade.bin)
//   BCM53XX  -> bare Broadcom TRX (.trx)
//   others   -> Tomato64 update archive (.tzst)
function fwExpectedExt(model) {
	if (model == 'GL.iNet GL-MT3600BE' || model == 'Tenda BE12 Pro')
		return { re: /-sysupgrade\.bin$/i, msg: '-sysupgrade.bin' };
	if (model in bcm53xxDevices)
		return { re: /\.trx$/i, msg: '.trx' };
	return { re: /\.tzst$/i, msg: '.tzst' };
}
/* TOMATO64-END */

function clock() {
	var t = ((new Date()).getTime() - startTime) / 1000;
	elem.setInnerHTML('afu-time', Math.floor(t / 60)+':'+Number(Math.floor(t % 60)).pad(2));
}

function displayFilename() {
	var afu_fname = E('afu-fname');

	currentFilename = cmdresult || '';
	if (currentFilename) {
		elem.setInnerHTML(afu_fname, escapeText(currentFilename));
		afu_fname.style.display = 'inline';
	}
	else
		afu_fname.style.display = 'none';

	cmdresult = '';
	updateFilenameDiff();
}

function fetchFilename() {
	if (xob)
		return;

	xob = new XmlHttp();
	xob.onCompleted = function(text, xml) {
		cmdresult = decodeText(text);
		displayFilename();
		xob = null;
	}
	xob.onError = function(x) {
		xob = null;
	}
	var c = 'ls -1 /rom/filename 2>/dev/null | head -n1';
	xob.post('shell.cgi', 'action=execute&command='+escapeCGI(c.replace(/\r/g, '')));
}

function updateFilenameDiff() {
	var selected = E('afu-selected-fname');
	var file = E('afu-file').value;
	var name = file ? file.replace(/^.*[\\\/]/, '') : '';

	if (!name) {
		selected.innerHTML = '';
		return;
	}

	if (!currentFilename) {
		selected.innerHTML = escapeText(name);
		return;
	}

	var a = name.toLowerCase();
	var b = currentFilename.toLowerCase();
	var html = '';
	var i;

	for (i = 0; i < name.length; i++) {
		var ch = name.charAt(i);
		if (i >= b.length || a.charAt(i) != b.charAt(i))
			html += '<span class="afu-diff">'+escapeText(ch)+'<\/span>';
		else
			html += escapeText(ch);
	}

	selected.innerHTML = html;
}

function upgrade() {
	var name;
	var i;
	var fom = document.form_upgrade;
	var ext;

	name = fixFile(fom.file.value);
/* TOMATO64-REMOVE-BEGIN */
	if (name.search(/\.(bin|trx|chk)$/i) == -1) {
		alert('Expecting a ".bin" or ".trx" file');
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
	var fwExpected = fwExpectedExt(nvram.t_model_name);
	if (name.search(fwExpected.re) == -1) {
		alert('Expecting a "'+fwExpected.msg+'" file');
/* TOMATO64-END */
		return;
	}
/* TOMATO64-REMOVE-BEGIN */
	if (!confirm('Are you sure you want to upgrade using '+name+'?'))
		return;
/* TOMATO64-REMOVE-END */

/* TOMATO64-BEGIN */
	// Device definitions - add new devices here
	var devices = {
		'x86_64': {
			regex: /x86_64/i,
			name: 'x86_64',
			message: 'x86_64'
		},
		'ARM64 SystemReady': {
			regex: /armsr/i,
			name: 'armsr',
			message: 'armsr'
		},
		'GL.iNet GL-MT6000': {
			regex: /gl-mt6000/i,
			name: 'GL-MT6000',
			message: 'gl-mt6000'
		},
		'GL.iNet GL-MT3600BE': {
			regex: /gl-mt3600be/i,
			name: 'GL-MT3600BE',
			message: 'gl-mt3600be'
		},
		'Tenda BE12 Pro': {
			regex: /tenda-be12-pro/i,
			name: 'BE12 Pro',
			message: 'tenda-be12-pro'
		},
		'GL.iNet GL-BE14000': {
			regex: /be14000/i,
			name: 'GL-BE14000',
			message: 'be14000'
		},
		'Banana Pi BPI-R3': {
			regex: /bpi-r3(?!-mini)/i,
			name: 'BPI-R3',
			message: 'bpi-r3 (NOT bpi-r3-mini)'
		},
		'Banana Pi BPI-R3 Mini': {
			regex: /bpi-r3-mini/i,
			name: 'BPI-R3 Mini',
			message: 'bpi-r3-mini'
		},
		'Raspberry Pi 4 Model B': {
			regex: /rpi4(?!\d)/i,
			name: 'RPI4',
			message: 'rpi4'
		},
		'FriendlyElec NanoPi R6S': {
			regex: /r6s(?!\d)/i,
			name: 'R6S',
			message: 'r6s'
		},
		'FriendlyElec NanoPi R5S': {
			regex: /r5s(?!\d)/i,
			name: 'R5S',
			message: 'r5s'
		},
		'FriendlyElec NanoPi R76S': {
			regex: /r76s(?!\d)/i,
			name: 'R76S',
			message: 'r76s'
		}
	};

	// Add BCM53XX devices to the devices object (bcm53xxDevices is defined at
	// module scope above so the firmware-hint text can share it)
	var b43Unsupported = { 'asus-rt-ac87u':1, 'asus-rt-ac3100':1, 'asus-rt-ac5300':1, 'asus-rt-ac88u':1, 'dlink-dir-885l':1, 'dlink-dir-890l':1, 'linksys-panamera':1, 'netgear-r8500':1, 'phicomm-k3':1 };
	for (var bcmModel in bcm53xxDevices) {
		if (!b43Unsupported[bcm53xxDevices[bcmModel]])
			bcm53xxDevices[bcmModel] = 'B43next-' + bcm53xxDevices[bcmModel];
		var slug = bcm53xxDevices[bcmModel];
		var esc = function(s) { return s.replace(/[.*+?^${}()|[\]\\]/g, '\\$&'); };
		var short = slug.replace(/^[^-]+-/, '');
		var re = esc(slug);
		if (short.length >= 4)
			re += '|\\b' + esc(short) + '\\b';
		devices[bcmModel] = {
			regex: new RegExp(re, 'i'),
			name: bcmModel,
			message: slug + (short.length >= 4 ? '" or "' + short : '')
		};
	}

	// Validate filename matches device model
	var model = nvram.t_model_name;
	var device = devices[model];
	var warnings = [];

	if (!device) {
		warnings.push('Unknown device model - cannot validate firmware compatibility');
	}

	// Check if filename contains identifiers for OTHER devices (wrong device check)
	var filenameMatches = false;
	var wrongDevice = false;
	var wrongDeviceName = '';

	if (device) {
		// Loop through all devices and check if any OTHER device pattern matches
		for (var key in devices) {
			if (key !== model && devices[key].regex.test(name)) {
				wrongDevice = true;
				wrongDeviceName = devices[key].name;
				break;
			}
		}
	}

	// If wrong device detected, block the upgrade
	if (wrongDevice) {
		alert('🛑 UPGRADE BLOCKED!\n\n'+
		      'Current device: '+model+'\n'+
		      'Filename appears to be for: '+wrongDeviceName+'\n'+
		      'Filename: '+name+'\n\n'+
		      'This firmware is for a DIFFERENT device!\n'+
		      'Flashing this will BRICK your router!\n'+
		      'Please download the correct firmware for your device.');
		return;
	}

	// Check boot type for x86_64 devices
	if (model === 'x86_64' && nvram.t_boot_type) {
		var bootType = nvram.t_boot_type;
		if (bootType === 'uefi' && /bios/i.test(name)) {
			alert('🛑 UPGRADE BLOCKED!\n\n'+
			      'Current boot type: UEFI\n'+
			      'Filename appears to be for: BIOS\n'+
			      'Filename: '+name+'\n\n'+
			      'This firmware is for a DIFFERENT boot type!\n'+
			      'Flashing this will BRICK your router!\n'+
			      'Please download the UEFI version.');
			return;
		}
		if (bootType === 'bios' && /uefi/i.test(name)) {
			alert('🛑 UPGRADE BLOCKED!\n\n'+
			      'Current boot type: BIOS\n'+
			      'Filename appears to be for: UEFI\n'+
			      'Filename: '+name+'\n\n'+
			      'This firmware is for a DIFFERENT boot type!\n'+
			      'Flashing this will BRICK your router!\n'+
			      'Please download the BIOS version.');
			return;
		}
	}

	// Check if filename matches expected pattern
	if (device) {
		if (!device.regex.test(name)) {
			warnings.push('Filename does not contain "'+device.message+'"');
		} else {
			filenameMatches = true;
		}
	}

	// Build confirmation message
	var message = 'Current device: '+model+'\n';
	message += 'Filename: '+name;
	if (filenameMatches) {
		message += ' ✓';
	}
	message += '\n';

	if (warnings.length > 0) {
		message += '\n⚠️  WARNINGS:\n';
		for (var i = 0; i < warnings.length; i++) {
			message += '  • ' + warnings[i] + '\n';
		}
		message += '\nFlashing the wrong firmware can BRICK your router!\n';
	}

	message += '\nAre you sure you want to upgrade using '+name+'?';

	if (!confirm(message))
		return;
/* TOMATO64-END */

	E('afu-upgrade-button').disabled = 1;

	elem.display('afu-input', 0);
	E('content').style.verticalAlign = 'middle';
	elem.display('afu-progress', 1);
	elem.display('navi', 0)
	elem.display('ident', 0)

	startTime = (new Date()).getTime();
	setInterval('clock()', 800);

	fom.action += '?_reset='+(E('f_reset').checked ? 1 : 0);
/* TOMATO64-X86_64-BEGIN */
	fom.action += '&_fastreboot='+(E('f_fastreboot').checked ? 1 : 0);
/* TOMATO64-X86_64-END */
	form.addIdAction(fom);

	fom.submit();
}

function earlyInit() {
	E('upgradenotice').style.display = (nvram.remote_upgrade == 1 ? 'none' : 'block');
	E('afu-size').innerHTML = scaleSize(sysinfo.totalfreeram)+'&nbsp; <small>(approx. file size that can be buffered in RAM)<\/small>';
/* JFFS2-BEGIN */
	if (nvram.jffs2_on != 0 && nvram.jffs2_auto_unmount == 0) {
		E('afu-warn').style.display = 'block';
		E('afu-input').style.display = 'none';
	}
/* JFFS2-END */
	insOvl();
	fetchFilename();
}
</script>
</head>

<body>
<table id="container">
<tr><td colspan="2" id="header">
	<div class="title"><a href="/">Tomato64</a></div>
	<div class="version">Version <% version(); %> on <% nv("t_model_name"); %><span class="blinking bl2"><script><% anonupdate(); %> anon_update()</script>&nbsp;</span></div>
</td></tr>
<tr id="body"><td id="navi"><script>navi()</script></td>
<td id="content">
<div id="ident"><% ident(); %> | <script>wikiLink();</script></div>

<!-- / / / -->

<div id="afu-input">
	<div class="section-title">Upgrade Firmware</div>
	<div class="section">
<!--USBAP-BEGIN -->
		<div class="fields"><div class="about"><b>WARNING! This router (with wl_high module) requires Wi-Fi to be turned off for the upgrade to work properly, so only update it using a cable connection!</b></div></div>
<!--USBAP-END -->
		<div class="fields" id="upgradenotice" style="display:none"><div class="about"><b>Note: Remote upgrade is disabled. You can enable it (not recommended) <a href="admin-access.asp">here</a>.</b></div></div>
		<div>
			<form name="form_upgrade" method="post" action="upgrade.cgi" enctype="multipart/form-data">
				<script>
/* TOMATO64-REMOVE-BEGIN */
				createFieldTable('', [ { title: 'Current Version:',text: '<% version(1); %>' },
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
				createFieldTable('', [ { title: 'Current Version:',text: '<% version(1); %><% version(4); %>' },
/* TOMATO64-END */
				                       { title: 'Free RAM:',text: '<span id="afu-size"></span>' },
				                       null,
				                       { title: 'Erase NVRAM',text: '<input type="checkbox" id="f_reset"> <small>Restore firmware default settings as part of the upgrade<\/small>' },
/* TOMATO64-X86_64-BEGIN */
				                       { title: 'Fast Reboot',text: '<input type="checkbox" id="f_fastreboot"> <small>Perform a Fast Reboot after flashing (run locally the first time to ensure correct functionality)<\/small>' },
/* TOMATO64-X86_64-END */
				                       null,
/* TOMATO64-REMOVE-BEGIN */
				                       { title: '&nbsp;',text: 'Select a <a href="https://freshtomato.org/downloads/"> valid firmware<\/a> to install (.trx or .bin):' },
				                       { title: 'Current File:',text: '<span id="afu-fname" class="disabled"><\/span>' },
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
				                       { title: '&nbsp;',text: 'Select a <a href="https://tomato64.org/files/"> valid firmware<\/a> to install ('+fwExpectedExt(nvram.t_model_name).msg+'):' },
/* TOMATO64-END */
/* TOMATO64-REMOVE-BEGIN */
				                       { title: 'Upgrade File:',text: '<div id="afu-selected-fname"><\/div>'+filePicker('afu-file', 'file', '', 'updateFilenameDiff()') },
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
				                       { title: 'Upgrade File:',text: filePicker('afu-file', 'file', '', 'updateFilenameDiff()')+'<div id="afu-selected-fname"><\/div>' },
/* TOMATO64-END */
				                       { title: '&nbsp;',text: '<input type="button" id="afu-upgrade-button" value="🛠️ Upgrade" onclick="upgrade()">' }
				]);
				</script>
			</form>
		</div>
	</div>
</div>

<!-- / / / -->

<!--JFFS2-BEGIN -->
<div class="note-warning" id="afu-warn">
	<b>Upgrading firmware with JFFS enabled is not possible. You might now:</b><br><br>
	- <a href="admin-jffs2.asp">Manually unmount the JFFS partition</a> first before re-attempting the upgrade<br><br>
	- <a href="admin-access.asp">Enable the Unmount JFFS during upgrade</a> option<br><br>
	In either cases make sure you have a backup of the content as, due to the operation performed, it is not guaranteed the content of JFFS will be preserved.
</div>
<!--JFFS2-END -->

<!-- / / / -->

<div id="afu-progress" style="display:none;margin:auto">
	<img src="spin.svg" alt="" style="vertical-align:baseline"> &nbsp;<span id="afu-time">0:00</span><br>
	Please wait while the firmware is uploaded &amp; flashed.<br>
	<b>Warning:</b> Do not interrupt this browser or the router!<br>
</div>

<!-- / / / -->

<div id="footer">
	&nbsp;
</div>

</td></tr>
</table>
<script>earlyInit();</script>
</body>
</html>
