function selectedBand(uidx) {
	if (bands[uidx].length > 1) {
		var u = wl_fface(uidx);
		var e = E('_f_wl'+u+'_nband');
		return (e.value + '' == '' ? nvram['wl'+u+'_nband'] : e.value);
	}
	else if (bands[uidx].length > 0) {
		return bands[uidx][0][0] || '0';
	}
	else {
		return '0';
	}
}

function refreshNetModes(uidx) {
	var e, i, buf, val;

	if (uidx >= wl_ifaces.length) return;
	var u = wl_unit(uidx);

	var m = [['mixed','Auto']];
	if (selectedBand(uidx) == '1') {
		m.push(['a-only','A Only']);
		if (nphy) {
			m.push(['n-only','N Only']);
		}
/* RTNPLUS-BEGIN */
		if (acphy) {
			m.push(['nac-mixed','N/AC Mixed']);
			m.push(['ac-only','AC Only']);
		}
/* RTNPLUS-END */
	}
	else {
		m.push(['b-only','B Only']);
		m.push(['g-only','G Only']);
		if (nphy) {
			m.push(['bg-mixed','B/G Mixed']);
			m.push(['n-only','N Only']);
		}
	}

	e = E('_wl'+u+'_net_mode');
	buf = '';
	val = (!nm_loaded[uidx] || (e.value + '' == '')) ? nvram['wl'+u+'_net_mode'] : e.value;
	if (val == 'disabled') val = 'mixed';
	for (i = 0; i < m.length; ++i)
		buf += '<option value="' + m[i][0] + '"' + ((m[i][0] == val) ? ' selected="selected"' : '') + '>' + m[i][1] + '<\/option>';

	e = E('__wl'+u+'_net_mode');
	buf = '<select name="wl'+u+'_net_mode" onchange="verifyFields(this, 1)" id = "_wl'+u+'_net_mode">' + buf + '<\/select>';
	elem.setInnerHTML(e, buf);

	nm_loaded[uidx] = 1;
}

function refreshBandWidth(uidx) {
	var e, i, buf, val;

	if (uidx >= wl_ifaces.length) return;
	var u = wl_unit(uidx);
	var m = [['0','20 MHz']];

	if (nphy || acphy) {
		m.push(['1','40 MHz']);
	}

	if (acphy && selectedBand(uidx) == '1') {
		m.push(['3','80 MHz']);
	}

	e = E('_wl'+u+'_nbw_cap');
	buf = '';
	val = (!nm_loaded[uidx] || (e.value + '' == '')) ? nvram['wl'+u+'_nbw_cap'] : e.value;

	for (i = 0; i < m.length; ++i)
		buf += '<option value="' + m[i][0] + '"' + ((m[i][0] == val) ? ' selected="selected"' : '') + '>' + m[i][1] + '<\/option>';

	e = E('__wl'+u+'_nbw_cap');
	buf = '<select name="wl'+u+'_nbw_cap" onchange="verifyFields(this, 1)" id = "_wl'+u+'_nbw_cap">' + buf + '<\/select>';
	elem.setInnerHTML(e, buf);
	nm_loaded[uidx] = 1;
}

function refreshChannels(uidx) {
	if (refresher[uidx] != null) return;
	if (uidx >= wl_ifaces.length) return;
	var u = wl_unit(uidx);

	refresher[uidx] = new XmlHttp();
	refresher[uidx].onCompleted = function(text, xml) {
		try {
			var e, i, buf, val;

			var wl_channels = decodeArray(text, 'wl_channels');

			ghz[uidx] = [];
			max_channel[uidx] = 0;

			/* sort wl driver result for GUI: provide ascending control channel list (wl driver result is sorted by Control Channel Location (LL, LU, UL, UU) */
			wl_channels.sort((ch1, ch2) => {
				if (ch1[0] > ch2[0]) {
					return 1;
				}
				if (ch1[0] < ch2[0]) {
					return -1;
				}
				return 0;
			});

			for (i = 0; i < wl_channels.length; ++i) {
				ghz[uidx].push([wl_channels[i][0] + '',
					(wl_channels[i][0]) ? ((wl_channels[i][1]) ? wl_channels[i][0] + ' - ' + (wl_channels[i][1] / 1000.0).toFixed(3) + ' GHz' : wl_channels[i][0] + '') : 'Auto (deprecated)']);
				max_channel[uidx] = wl_channels[i][0] * 1;
			}

			e = E('_wl'+u+'_channel');
			buf = '';
			val = (!ch_loaded[uidx] || (e.value + '' == '')) ? nvram['wl'+u+'_channel'] : e.value;
			for (i = 0; i < ghz[uidx].length; ++i)
				buf += '<option value="' + ghz[uidx][i][0] + '"' + ((ghz[uidx][i][0] == val) ? ' selected="selected"' : '') + '>' + ghz[uidx][i][1] + '<\/option>';

			e = E('__wl'+u+'_channel');
			var oldChannel = E('_wl'+u+'_channel');
			if (oldChannel.scanMenu) oldChannel.scanMenu.remove();
			buf = '<select name="wl'+u+'_channel" onchange="verifyFields(this, 1)" id = "_wl'+u+'_channel">' + buf + '<\/select>';
			elem.setInnerHTML(e, buf);
			ch_loaded[uidx] = 1;

			refresher[uidx] = null;
			verifyFields(null, 1);
		}
		catch (x) {
		}
		refresher[uidx] = null;
	}

	var bw, sb, e;

	e = E('_f_wl'+u+'_nctrlsb');
	sb = (e.value + '' == '' ? nvram['wl'+u+'_nctrlsb'] : e.value);

	e = E('_wl'+u+'_nbw_cap');
	switch(e.value + '' == '' ? nvram['wl'+u+'_nbw_cap'] : e.value) {
		case '0':
			bw = '20';
		break;
		case '1':
			bw = '40';
		break;
		case '3':
			bw = '80';
		break;
		default:
			alert("Wrong nbw_cap.");
	}

	refresher[uidx].onError = function(ex) { alert(ex); refresher[uidx] = null; reloadPage(); }
	refresher[uidx].post('update.cgi', 'exec=wlchannels&arg0=' + u + '&arg1=' + (nphy || acphy ? '1' : '0') + '&arg2=' + bw + '&arg3=' + selectedBand(uidx) + '&arg4=' + sb);
}

/* One scan at a time; cancelling ignores the result while the router finishes scanning. */
var wirelessScan = null;
var wirelessScanBars = [];

function updateWirelessScanButtons() {
	var buttons = document.querySelectorAll('input[id^="_f_wl"][id$="_ssidscan"]');
	Array.prototype.forEach.call(buttons, function(button) {
		var match = button.id.match(/^_f_wl([0-9.]+)_ssidscan$/);
		if (match) scanNetworkState(match[1]);
	});
}

function wirelessScanMenu(list, channels) {
	if (list.scanMenu) list.scanMenu.remove();
	var menu = document.createElement('div');
	var style = window.getComputedStyle(list.options[0]);
	menu.setAttribute('role', 'listbox');
	menu.style.cssText = 'display:none;position:absolute;top:100%;left:0;z-index:10;box-sizing:border-box;min-width:100%;width:max-content;max-width:calc(100vw - 20px);border:1px solid;box-shadow:0 2px 5px rgba(0,0,0,.25)';
	if (!channels) { menu.style.maxHeight = '40vh'; menu.style.overflow = 'auto'; }
	menu.style.color = window.getComputedStyle(list).color;
	menu.style.backgroundColor = /^(transparent|rgba\(0, 0, 0, 0\))$/.test(style.backgroundColor) ? 'Canvas' : style.backgroundColor;
	list.parentNode.appendChild(menu);

	function close() {
		menu.style.display = 'none';
		document.removeEventListener('mousedown', outside, true);
		document.removeEventListener('touchstart', outside, true);
		list.setAttribute('aria-expanded', 'false');
	}
	function outside(event) {
		if (!menu.contains(event.target) && event.target !== list) close();
	}
	function open() {
		menu.style.display = '';
		list.setAttribute('aria-expanded', 'true');
		document.addEventListener('mousedown', outside, true);
		document.addEventListener('touchstart', outside, true);
	}
	function toggle(event) {
		event.preventDefault();
		if (menu.style.display === 'none') open();
		else close();
	}
	function focusout(event) {
		if (event.relatedTarget && !menu.contains(event.relatedTarget)) close();
	}
	menu.remove = function() {
		close();
		list.removeEventListener('mousedown', toggle);
		list.removeEventListener('touchstart', toggle);
		list.removeEventListener('keydown', keydown);
		list.removeEventListener('focusout', focusout);
		list.removeAttribute('aria-expanded');
		list.removeAttribute('aria-haspopup');
		if (menu.parentNode) menu.parentNode.removeChild(menu);
		list.scanMenu = null;
	};
	function keydown(event) {
		if (event.key === 'Escape') {
			close();
			list.focus();
		}
		else if (event.key === 'ArrowDown' || event.key === 'ArrowUp') {
			open();
			(menu.querySelector('[tabindex="0"]') || menu.firstElementChild).focus();
		}
		else if (event.key === 'Enter' || event.key === ' ') toggle(event);
		else return;
		event.preventDefault();
	}
	menu.onkeydown = function(event) {
		if (event.key === 'Escape') { close(); list.focus(); }
		else if (event.key === 'ArrowDown') (event.target.nextElementSibling || menu.firstElementChild).focus();
		else if (event.key === 'ArrowUp') (event.target.previousElementSibling || menu.lastElementChild).focus();
		else return;
		event.preventDefault();
	};
	menu.onfocusout = function(event) {
		if (event.relatedTarget && event.relatedTarget !== list && !menu.contains(event.relatedTarget)) close();
	};
	var selectedRow = null;
	Array.prototype.forEach.call(list.options, function(option, index) {
		if (option.disabled || (!option.scanLabel && !option.value)) return;
		var row = document.createElement('div');
		row.setAttribute('role', 'option');
		row.tabIndex = 0;
		if (index === list.selectedIndex) selectedRow = row;
		row.style.cssText = 'display:flex;align-items:center;padding:3px 6px;white-space:nowrap;cursor:pointer';
		var label = document.createElement('span');
		label.style.cssText = 'flex:1;overflow:hidden;text-overflow:ellipsis' + (channels ? '' : ';margin-right:1em');
		label.textContent = (option.scanLabel || option.text) + (channels && option.scanQuality != null ? '\u00a0\u00a0\u00a0' : '');
		row.appendChild(label);
		if (option.scanQuality != null) {
			var bar = document.createElement('img');
			bar.src = 'bar' + option.scanBar + '.gif';
			bar.alt = '';
			row.appendChild(bar);
			var percent = document.createElement('span');
			percent.style.cssText = 'width:4ch;margin-left:0.25em;text-align:right;flex:none;font-variant-numeric:tabular-nums';
			percent.textContent = option.scanQuality + '%';
			row.appendChild(percent);
		}
		row.onmouseover = row.onfocus = function() { row.style.backgroundColor = 'Highlight'; row.style.color = 'HighlightText'; };
		row.onmouseout = row.onblur = function() { row.style.backgroundColor = ''; row.style.color = ''; };
		row.onclick = function() {
			close();
			list.selectedIndex = index;
			list.dispatchEvent(new Event('change', { bubbles: true }));
			if (list.offsetWidth && !list.disabled) list.focus();
		};
		row.onkeypress = function(event) {
			if (event.key === 'Enter' || event.key === ' ') { event.preventDefault(); row.click(); }
		};
		menu.appendChild(row);
	});
	list.scanMenu = menu;
	list.setAttribute('aria-haspopup', 'listbox');
	list.addEventListener('mousedown', toggle);
	list.addEventListener('touchstart', toggle, { passive: false });
	list.addEventListener('keydown', keydown);
	list.addEventListener('focusout', focusout);
	open();
	if (channels && selectedRow) selectedRow.focus();
	else list.focus();
}

function startWirelessScan(u, button, spinner, completed, showScanning, hideScanning) {
	if (wirelessScan && wirelessScan.button === button) {
		wirelessScan.cancelled = true;
		button.value = button.scanLabel || 'Scan';
		button.style.opacity = '';
		if (hideScanning) hideScanning();
		button.disabled = true;
		spinner.style.visibility = 'hidden';
		updateWirelessScanButtons();
		return;
	}
	if (xob) return;
	var task = wirelessScan = { unit: u, button: button, cancelled: false };
	button.scanLabel = button.value;
	button.value = 'Stop';
	button.style.opacity = '';
	button.disabled = false;
	try {
		if (showScanning) showScanning();
		spinner.style.visibility = 'visible';
	}
	catch (e) {
		wirelessScan = null; button.value = button.scanLabel; button.disabled = false;
		try { if (hideScanning) hideScanning(); } catch (ignore) {}
		alert('Unable to start wireless scan: ' + (e.message || e));
		return;
	}
	xob = new XmlHttp();
	xob.onCompleted = function(text) {
		var error = '', changed = null;
		if (!task.cancelled) {
			try {
/* TOMATO64-REMOVE-BEGIN */
				var wlscandata = decodeArray(text, 'wlscandata');
/* TOMATO64-REMOVE-END */
/* TOMATO64-BEGIN */
				/* mac80211 also sends wlscanmsg, naming any band the driver refused to scan */
				var reply = decodeData(text, 'a:wlscandata', /^wlscanmsg$/), wlscandata = reply.wlscandata;
				if (typeof reply.wlscanmsg == 'string') wlscanmsg = reply.wlscanmsg;
/* TOMATO64-END */
				if (wlscandata.length && wlscandata[0][0] === null) throw new Error(wlscandata[0][1]);
				changed = completed(wlscandata);
			}
			catch (e) { error = e.message || String(e); }
		}
		xob = null;
		wirelessScan = null;
		button.value = button.scanLabel;
		button.style.opacity = '';
		if (hideScanning) hideScanning();
		button.disabled = button.id === '_f_wl' + u + '_scan' && (!E('_f_wl' + u + '_radio').checked || E('_wl' + u + '_channel').disabled);
		spinner.style.visibility = 'hidden';
		updateWirelessScanButtons();
		if (error) alert('Unable to scan wireless networks: ' + error);
		else if (changed) changed.dispatchEvent(new Event('change', { bubbles: true }));
		if (!error && !task.cancelled) {
			var list = changed || E(button.id + '-list');
			if (list && !list.disabled && list.offsetWidth) wirelessScanMenu(list, !!changed);
		}
	};
	xob.onError = function(error) {
		var cancelled = task.cancelled;
		xob = null;
		wirelessScan = null;
		button.value = button.scanLabel;
		button.style.opacity = '';
		if (hideScanning) hideScanning();
		button.disabled = button.id === '_f_wl' + u + '_scan' && (!E('_f_wl' + u + '_radio').checked || E('_wl' + u + '_channel').disabled);
		spinner.style.visibility = 'hidden';
		updateWirelessScanButtons();
		if (!cancelled) alert('Unable to scan wireless networks: ' + error);
	};
	updateWirelessScanButtons();
	xob.post('update.cgi', 'exec=wlscan&arg0=' + String(u).split('.')[0]);
}

/* Install missing controls when a cached page still has the original channel markup. */
function ensureChannelScan(u) {
	var scan = E('_f_wl' + u + '_scan'), channel = E('__wl' + u + '_channel');
	if (!scan || !channel || !scan.parentNode || !channel.parentNode) return;
	var oldBest = E('_f_wl' + u + '_best');
	if (oldBest) oldBest.style.display = 'none';
	if (!E('_f_wl' + u + '_channel-list')) {
		var wrap = document.createElement('span');
		wrap.style.cssText = 'display:inline-block;position:relative;vertical-align:middle';
		channel.parentNode.insertBefore(wrap, channel);
		wrap.appendChild(channel);
		var list = document.createElement('select');
		list.id = '_f_wl' + u + '_channel-list'; list.className = 'wireless-scan'; list.style.display = 'none';
		wrap.appendChild(list);
	}
	var spinner = E('spin' + u);
	if (!spinner) {
		spinner = document.createElement('img');
		spinner.id = 'spin' + u; spinner.src = 'spin.svg'; spinner.alt = '';
		spinner.style.cssText = 'display:inline-block;visibility:hidden;width:16px;height:16px;box-sizing:border-box;vertical-align:middle';
	}
	spinner.style.display = 'inline-block';
	if (scan.nextElementSibling !== spinner) scan.parentNode.insertBefore(spinner, scan.nextSibling);
}

function scanButton(u) {
	ensureChannelScan(u);
	var button = E('_f_wl' + u + '_scan');
	var overlay = E('_f_wl' + u + '_channel-list');
	var channelSelect = E('_wl' + u + '_channel');
	if (!button || !overlay || !channelSelect || !E('spin' + u)) {
		alert('Unable to initialize channel scan. Reload the page and try again.');
		return;
	}
	if (channelSelect.scanMenu) channelSelect.scanMenu.remove();
	startWirelessScan(u, button, E('spin' + u), function(data) {
		var channels = E('_wl' + u + '_channel'), networks = Object.create(null);
		data.forEach(function(ap) {
			var channel = Number(ap[3]), rssi = Number(ap[2]), mac = String(ap[0] || '').toUpperCase();
			if (!mac || !channel || ap[2] === null || ap[2] === '' || !isFinite(rssi)) return;
			if (!networks[mac] || rssi > networks[mac].rssi)
				networks[mac] = { channel: channel, rssi: rssi, width: Number(ap[4]), centre: Number(ap[10]) };
		});
		var aps = Object.keys(networks).map(function(mac) { return networks[mac]; });
		var bw = E('_wl' + u + '_nbw_cap'), side = E('_f_wl' + u + '_nctrlsb');
		var width = bw && bw.value === '3' ? 80 : bw && bw.value === '1' ? 40 : 20;
		var centres = width === 80 ? [42, 58, 106, 122, 138, 155, 171] : null;
		var results = [], best = 0, chosen = null, sameBand = false;
		for (var i = 0; i < channels.options.length; ++i) {
			var option = channels.options[i], channel = Number(option.value), load = 0;
			if (!channel) continue;
			var centre = channel;
			if (width === 40) centre += side && side.value === 'upper' ? -2 : 2;
			else if (width === 80) {
				centre = centres.filter(function(c) { return Math.abs(c - channel) === 2 || Math.abs(c - channel) === 6; })[0] || channel;
			}
			aps.forEach(function(ap) {
				var overlap = 0;
				if ((channel <= 14) === (ap.channel <= 14)) {
					sameBand = true;
					var f1 = centre === 14 ? 2484 : (channel <= 14 ? 2407 : 5000) + centre * 5;
					var apWidth = [20, 40, 80, 160].indexOf(ap.width) >= 0 ? ap.width : 20;
					var apCentre = ap.centre && Math.abs(ap.channel - ap.centre) * 5 < apWidth / 2 ? ap.centre : ap.channel;
					var f2 = apCentre === 14 ? 2484 : (ap.channel <= 14 ? 2407 : 5000) + apCentre * 5;
					var overlapWidth = (width + apWidth) / 2 - Math.abs(f1 - f2);
					if (channel <= 14) overlapWidth += 5;
					overlap = Math.max(0, Math.min(width, apWidth, overlapWidth) / 20);
				}
				load += overlap * Math.max(0, Math.min(1, (ap.rssi + 90) / 50));
			});
			var quality = Math.round(100 / (1 + load / 2));
			if (!chosen || quality > best || (quality === best && option.selected)) {
				best = quality;
				chosen = option;
			}
			results.push({ option: option, channel: channel, quality: quality });
		}
		if (!sameBand) {
			alert('No access points found on this band. Channel selection is unchanged.');
			return;
		}
		results.forEach(function(item) {
			item.option.scanLabel = item.option.scanLabel || item.option.text.replace(/ - (.+)$/, ' ($1)');
			item.option.scanQuality = item.quality;
			item.option.scanBar = item.quality >= best - 5 ? 6 : Math.min(Math.max(Math.ceil(item.quality / 20), 1), 5);
			item.option.textContent = String(item.channel);
		});
		if (!channels.options[0].scanPlaceholder) {
			var placeholder = new Option('Scan Results', '');
			placeholder.disabled = true; placeholder.scanPlaceholder = true;
			channels.add(placeholder, channels.options[0]);
		}
		channels.value = chosen.value;
		channels.title = 'Estimated quality for the selected channel width and sideband from detected AP signals and overlap. Not measured airtime or interference; full bars mark scores within 5 points of the best.';
		return channels;
	}, function() {
		overlay.options.length = 0; overlay.add(new Option('Scanning...', ''));
		overlay.disabled = true; overlay.style.display = ''; channelSelect.style.visibility = 'hidden';
	}, function() {
		overlay.style.display = 'none'; channelSelect.style.visibility = '';
	});
}

/* Keep the text input intact so scanning never changes what Save submits. */
function v_ssid(e, quiet) {
	var length;

	try {
		length = encodeURIComponent(e.value).replace(/%[0-9A-F]{2}/g, 'x').length;
	}
	catch (ex) {
		length = 0;
	}
	if (!length || length > 32) {
		ferror.set(e, 'SSID must contain 1 to 32 UTF-8 bytes.', quiet);
		return 0;
	}
	ferror.clear(e);
	return 1;
}

function scanSpinner(id) {
	return ' <img src="spin.svg" alt="" id="'+id+'" style="display:inline-block;visibility:hidden;width:16px;height:16px;box-sizing:border-box;vertical-align:middle;margin:0 4px">';
}

function scanNetworkControls(u, bssid) {
	if (!wirelessScanBars.length) {
		for (var i = 1; i <= 6; ++i) {
			var image = new Image();
			image.src = 'bar' + i + '.gif';
			wirelessScanBars.push(image);
		}
	}
	var id = '_f_wl'+u+(bssid ? '_bssidscan' : '_ssidscan');
	var button = '<input type="button" id="'+id+'" value="Scan" onclick="scanNetwork(\''+u+'\','+(bssid ? 'true' : 'false')+')" style="display:none;vertical-align:middle">';
	var note = bssid ? ' <small>(optional; matches SSID)<\/small> ' : '';
	return '<select id="'+id+'-list" class="wireless-scan" style="display:none"><\/select><\/span> ' +
		button + note + scanSpinner(id+'-spin');
}

function scanNetworkState(u) {
	var client = /^(sta|wet|psta)$/.test(E('_f_wl'+u+'_mode').value);
/* RTNPLUS-BEGIN */
	var ssid = E('_wl'+u+'_ssid'), lock = E('_f_wl'+u+'_clap_hwaddr');
	if (lock) {
		var previous = lock.scanSSID === undefined ? ssid.defaultValue : lock.scanSSID;
		if (ssid.value !== previous) {
			lock.value = '';
			var bssids = E('_f_wl'+u+'_bssidscan-list');
			if (bssids && bssids.closeScan) bssids.closeScan();
		}
		lock.scanSSID = ssid.value;
	}
/* RTNPLUS-END */
	['_ssidscan', '_bssidscan'].forEach(function(suffix) {
		var button = E('_f_wl'+u+suffix);
		if (!button) return;
		button.style.display = client ? '' : 'none';
		button.disabled = wirelessScan && wirelessScan.button === button ? wirelessScan.cancelled :
			!E('_f_wl'+u+'_radio').checked || (suffix == '_bssidscan' && !E('_wl'+u+'_ssid').value.length) || !!xob;
		var list = E(button.id+'-list');
		if ((!client || button.disabled) && list.style.display != 'none') list.closeScan();
	});
	ensureChannelScan(u);
	var channelButton = E('_f_wl'+u+'_scan');
	if (channelButton) {
		var channel = E('_wl'+u+'_channel');
		if (channel && channel.scanMenu && (!E('_f_wl'+u+'_radio').checked || channel.disabled)) channel.scanMenu.remove();
		channelButton.disabled = wirelessScan ? wirelessScan.cancelled || wirelessScan.button !== channelButton :
			!E('_f_wl'+u+'_radio').checked || !channel || channel.disabled;
	}
}

function scanNetwork(u, bssid) {
	var input = E('_wl'+u+'_ssid');
/* RTNPLUS-BEGIN */
	if (bssid) input = E('_f_wl'+u+'_clap_hwaddr');
/* RTNPLUS-END */
	var ssid = E('_wl'+u+'_ssid').value;
	var button = E('_f_wl'+u+(bssid ? '_bssidscan' : '_ssidscan'));
	var list = E(button.id+'-list');
	if (list.closeScan) list.closeScan();
	list.closeScan = function() {
		if (list.scanMenu) list.scanMenu.remove();
		list.style.display = 'none';
		input.style.visibility = '';
	};
	startWirelessScan(u, button, E(button.id+'-spin'), function(wlscandata) {
		var seen = Object.create(null);
		list.options.length = 0;
		list.disabled = false;
		list.add(new Option('Scan Results', ''));
		wlscandata.sort(function(a, b) { return b[5] - a[5]; }).forEach(function(data) {
			/* wlscan returns one JS character per SSID octet. The form submits UTF-8 */
			var name;
			try {
				name = decodeURIComponent(data[1].replace(/[%\x80-\xff]/g, function(c) {
					return '%' + c.charCodeAt(0).toString(16);
				}));
			}
			catch (ex) {
				return; /* This SSID cannot round-trip through the text input */
			}
			if (/[\r\n]/.test(name)) return; /* text inputs strip line breaks */
			var value = bssid ? data[0] : name;
			if (!value || seen[value] || (bssid && name !== ssid)) return;
			seen[value] = true;
			var option = new Option(value + '  |  ' + Number(data[5]) + '%', value);
			option.scanLabel = value;
			option.scanQuality = Number(data[5]);
			option.scanBar = Math.min(Math.max(Math.floor(option.scanQuality / 12), 1), 6);
			list.add(option);
		});
		list.add(new Option('[ Enter Manually ]', '__manual__'));
		list.onchange = function() {
			if (list.selectedIndex === list.options.length - 1) {
				input.value = '';
				scanNetworkState(u);
				list.closeScan();
				input.focus();
			}
			else if (list.value && !input.disabled && (!bssid || E('_wl'+u+'_ssid').value === ssid)) {
				input.value = list.value;
				list.closeScan();
				verifyFields(input, 1);
			}
		};
		if (!input.disabled && button.style.display != 'none' && (!bssid || E('_wl'+u+'_ssid').value === ssid)) {
			input.style.visibility = 'hidden';
			list.style.display = '';
			list.focus();
		}
		else list.closeScan();
	}, function() {
		list.options.length = 0; list.add(new Option('Scanning...', ''));
		list.disabled = true; input.style.visibility = 'hidden'; list.style.display = '';
	}, function() {
		if (list.disabled) { list.disabled = false; list.closeScan(); }
	});
}

function joinAddr(a) {
	var r, i, s;

	r = [];
	for (i = 0; i < a.length; ++i) {
		s = a[i];
		if ((s != mac_null) && (s != '0.0.0.0')) r.push(s);
	}

	return r.join(' ');
}

function random_x(max) {
	var lower = 'abcdefghijklmnopqrstuvwxyz';
	var upper = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ';
	var digits = '0123456789';
	var specials = '!@#$%^&*-_+=';
	var all = lower+upper+digits+specials;
	var chars = [];
	var pct = Math.round(max * 0.16);

	/* ensure 16% of each character type */
	for (var i = 0; i < pct; ++i) {
		chars.push(upper.charAt(Math.floor(Math.random() * upper.length)));
		chars.push(lower.charAt(Math.floor(Math.random() * lower.length)));
		chars.push(digits.charAt(Math.floor(Math.random() * digits.length)));
		chars.push(specials.charAt(Math.floor(Math.random() * specials.length)));
	}

	/* fill remainder with random characters */
	while (chars.length < max)
		chars.push(all.charAt(Math.floor(Math.random() * all.length)));

	/* shuffle with Fisher-Yates */
	for (var i = chars.length - 1; i > 0; --i) {
		var j = Math.floor(Math.random() * (i + 1));
		var temp = chars[i];
		chars[i] = chars[j];
		chars[j] = temp;
	}

	return chars.join('');
}

function random_psk(id, selectId) {
	var e = E(id);
	var sel = selectId ? E(selectId) : null;
	var val = sel ? sel.value : '';

	if (sel) sel.selectedIndex = 0;

	if (val === 'clear') {
		e.value = '';
		ferror.clear(e);
		return;
	}

	var len = parseInt(val, 10) || 0;
	if (len < 8 || len > 63)
		len = Math.floor(Math.random() * 56) + 8;

	e.value = random_x(len);
	verifyFields(null, 1);
}

function random_wep(u) {
	E('_wl'+u+'_passphrase').value = random_x(16);
	generate_wep(u);
}

function v_wep(e, quiet) {
	var s = e.value;

	if (((s.length == 5) || (s.length == 13)) && (s.length == (e.maxLength >> 1))) {
		/* no checking */
	}
	else {
		s = s.toUpperCase().replace(/[^0-9A-F]/g, '');
		if (s.length != e.maxLength) {
			ferror.set(e, 'Invalid WEP key. Expecting ' + e.maxLength + ' hex or ' + (e.maxLength >> 1) + ' ASCII characters.', quiet);
			return 0;
		}
	}

	e.value = s;
	ferror.clear(e);

	return 1;
}

/* compatible w/ Linksys' and Netgear's (key 1) method for 128-bits */
function generate_wep(u) {
	function _wepgen(pass, i) {
		var seed = pass || '';
		if (!seed.length) return '';
		while (seed.length < 64) seed += seed;
		return hex_md5(seed.substr(0, 64)).substr(i, (E('_wl'+u+'_wep_bit').value == 128) ? 26 : 10);
	}

	var e = E('_wl'+u+'_passphrase');
	var pass = e.value;
	if (!v_length(e, false, 3)) return;
	E('_wl'+u+'_key1').value = _wepgen(pass, 0);
	pass += '#$%';
	E('_wl'+u+'_key2').value = _wepgen(pass, 2);
	pass += '!@#';
	E('_wl'+u+'_key3').value = _wepgen(pass, 4);
	pass += '%&^';
	E('_wl'+u+'_key4').value = _wepgen(pass, 6);
	verifyFields(null, 1);
}

// Independent bridge uplinks require separate LAN bridges.
function wirelessClientConflict(clients) {
	if (clients.length < 2) return '';
	if (clients.some(function(client) { return !client.physical; }))
		return 'Wireless uplinks must use physical radios.';
	if (clients.every(function(client) { return client.mode == 'sta'; })) return '';
	if (clients.some(function(client) { return client.mode == 'sta'; }))
		return 'Wireless WAN cannot be combined with a wireless bridge.';
	if (clients.some(function(client) { return client.mode == 'psta' && client.hasVifs; }))
		return 'Disable virtual interfaces on Media Bridge radios before using multiple wireless bridges.';
	var bridges = clients.map(function(client) { return client.bridge; });
	if (bridges.indexOf('') >= 0 || new Set(bridges).size != bridges.length)
		return 'Assign each wireless bridge radio to a separate LAN bridge.';
	return '';
}
