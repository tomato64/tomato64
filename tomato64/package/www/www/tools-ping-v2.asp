<!DOCTYPE html>
<!--
	FreshTomato GUI
	Copyright (C) 2026 pedro
	https://freshtomato.org/

	For use with FreshTomato Firmware only.
	No part of this file may be used without permission.
-->
<html lang="en-GB">
<head>
<meta http-equiv="content-type" content="text/html;charset=utf-8">
<meta name="robots" content="noindex,nofollow">
<title>[<% ident(); %>] Tools: Ping</title>
<link rel="stylesheet" type="text/css" href="tomato.css?r=@GIT_HASH@">
<% css(); %>
<script src="tomato.js?r=@GIT_HASH@"></script>

<script>

//	<% nvram(''); %>	// http_id
var netdev = {};
//	<% netdev(); %>

/* BEGIN reusable chart code for chart.js */
var TomatoChart = (function() {
	var nextRocketSmokeId = 0;
	function svg(parent, tag, attrs, label) {
		var node = parent.ownerDocument.createElementNS('http://www.w3.org/2000/svg', tag);
		Object.keys(attrs).forEach(function(key) { node.setAttribute(key, attrs[key]); });
		if (label != null) node.textContent = label;
		parent.appendChild(node);
		return node;
	}

	function valid(value) {
		return typeof value == 'number' && isFinite(value) && value >= 0;
	}

	function scale(peak, headroom) {
		if (!peak) return { max: 25, step: 5 };
		var target = peak * (1 + headroom / 100);
		var magnitude = Math.pow(10, Math.floor(Math.log10(target)));
		var nice = [1, 2, 2.5, 3, 4, 5, 6, 7, 7.5, 8, 9, 10];
		var tops = [1, 1.5, 2, 2.5, 3, 4, 5, 6, 7, 7.5, 8, 9, 10];
		var max = magnitude * 10, step = max / 5;
		for (var i = 0; i < tops.length; ++i) {
			var top = tops[i] * magnitude;
			if (top < target) continue;
			for (var j = 0; j < nice.length * 2; ++j) {
				var candidate = nice[j % nice.length] * magnitude * (j < nice.length ? .1 : 1);
				var count = top / candidate;
				if (count >= 4 && count <= 6 && Math.abs(count - Math.round(count)) < 1e-9 && (top < max || (top == max && Math.abs(count - 5) < Math.abs(max / step - 5)))) {
					max = top;
					step = candidate;
				}
			}
			if (max == top) break;
		}
		return { max: max, step: step };
	}

	/* values are zero-based categories; holes break the line. Bands are
	 * optional tooltip strings keyed by category. Headroom is a percentage */
	function linear(canvas, options) {
		var values = options.values, peak = 0;
		values.forEach(function(value) { if (valid(value)) peak = Math.max(peak, value); });
		(options.candles || []).forEach(function(candle) { if (valid(candle.high)) peak = Math.max(peak, candle.high); });
		var axis = scale(peak, options.headroom == null ? 10 : options.headroom), max = axis.max;
		var ticks = Math.round(max / axis.step), labels = [];
		for (var i = 1; i <= ticks; ++i) labels.push(String(Number((axis.step * i).toPrecision(12))));

		var height = Math.max(100, options.height || 180);
		canvas.style.height = height+'px';
		var width = Math.max(300, canvas.clientWidth);
		var left = Math.max(30, 8 + 7 * Math.max.apply(null, labels.map(function(label) { return label.length; })));
		var right = width - 15, top = options.unit ? 36 : 12;
		var bottom = height - (options.caption ? 40 : 22);
		var chartLeft = left, candleTotal = (options.candles || []).length;
		var split = options.split && !options.summary && candleTotal;
		var candleSpan = split ? Math.min((right - left) * .25, candleTotal * 16) : right - left;
		var candleWidth = candleSpan / Math.max(1, split ? candleTotal : options.candleCount);
		if (split) left += candleSpan + 6;
		var slot = (right - left) / Math.max(1, values.length);
		function x(index) { return values.length < 2 ? (left + right) / 2 : left + 2 + index * (right - left - 4) / (values.length - 1); }
		function y(value) { return bottom - value / max * (bottom - top); }

		/* Interaction callbacks receive plot coordinates and the corresponding value */
		function point(event) {
			var matrix = canvas.getScreenCTM();
			if (!matrix) return null;
			var p = canvas.createSVGPoint();
			p.x = event.clientX; p.y = event.clientY;
			p = p.matrixTransform(matrix.inverse());
			if (p.x < chartLeft || p.x > right || p.y < top || p.y > bottom) return null;
			return { x: p.x, y: p.y, value: (bottom - p.y) * max / (bottom - top) };
		}
		canvas.onpointerdown = options.interaction ? function(event) {
			if (event.button !== 0) return;
			canvas.chartPointer = { id: event.pointerId, x: event.clientX, y: event.clientY, start: point(event) };
		} : null;
		canvas.onpointermove = options.interaction ? function(event) {
			var start = canvas.chartPointer;
			if (start && start.id === event.pointerId && Math.hypot(event.clientX - start.x, event.clientY - start.y) > 5) start.drag = true;
		} : null;
		canvas.onpointerup = options.interaction ? function(event) {
			var start = canvas.chartPointer;
			canvas.chartPointer = null;
			if (!start || start.id !== event.pointerId || !start.start) return;
			var end = point(event);
			if (!end) return;
			var drag = start.drag || Math.hypot(event.clientX - start.x, event.clientY - start.y) > 5;
			var callback = drag ? options.interaction.drag : options.interaction.click;
			if (callback) callback(end, start.start);
		} : null;
		canvas.onpointercancel = function() { canvas.chartPointer = null; };

		canvas.setAttribute('viewBox', '0 0 '+width+' '+height);
		var plot = canvas.ownerDocument.createDocumentFragment();
		var color = options.color || 'var(--ping-rtt)';

		if (options.unit) svg(plot, 'text', { x: chartLeft - 5, y: top - 9, 'text-anchor': 'end' }, options.unit);
		for (i = 0; i <= ticks; ++i) {
			var row = y(axis.step * i);
			svg(plot, 'path', { d: 'M'+chartLeft+' '+row+'H'+right, 'class': 'ping-chart-grid' });
			if (i) svg(plot, 'text', { x: chartLeft - 5, y: row + 3, 'text-anchor': 'end' }, labels[i - 1]);
		}
		if (split) svg(plot, 'path', { d: 'M'+(left - 3)+' '+top+'V'+bottom, 'class': 'ping-chart-grid' });
		var guide = options.guide;
		if (guide && valid(guide.value) && guide.value <= max) {
			svg(svg(plot, 'path', { d: 'M'+chartLeft+' '+y(guide.value)+'H'+right, 'class': 'ping-reference' }), 'title', {}, guide.label);
		}

		(options.candles || []).forEach(function(candle, index) {
			var width = candleWidth, cx = chartLeft + (index + .5) * width;
			var color = candle.color || 'var(--ping-candle)';
			var group = svg(plot, 'g', { stroke: color, fill: color, 'class': 'ping-candle' });
			if (valid(candle.high)) {
				svg(group, 'path', { d: 'M'+cx+' '+y(candle.high)+'V'+y(candle.low), 'class': 'ping-candle-wick' });
				svg(group, 'rect', { x: cx - width * .2, y: y(Math.max(candle.open, candle.close)),width: width * .4, height: Math.max(2, Math.abs(y(candle.open) - y(candle.close))) });
			}
			else svg(group, 'path', { d: 'M'+(cx - width * .2)+' '+(bottom - 1)+'H'+(cx + width * .2), 'class': 'ping-candle-empty' });
			if (candle.title) svg(group, 'title', {}, candle.title);
		});

		if (options.bands) {
			options.bands.forEach(function(label, index) {
				if (!label || index >= values.length) return;
				var start = index ? (x(index - 1) + x(index)) / 2 : left;
				var end = index < values.length - 1 ? (x(index) + x(index + 1)) / 2 : right;
				var band = svg(plot, 'rect', { x: start, y: top, width: end - start, height: bottom - top,'class': 'ping-loss-band'+(options.finalLoss ? '' : ' ping-loss-pending') });
				svg(band, 'title', {}, label);
			});
		}

		var area = '', line = '', close = '';
		values.forEach(function(value, index) {
			if (!valid(value)) return;
			var px = x(index), py = y(value);
			var joins = valid(values[index - 1]);
			if (!joins) area += close+'M'+px+','+bottom;
			area += 'L'+px+','+py;
			close = 'L'+px+','+bottom+'Z';
			line += (joins ? 'L' : 'M')+px+','+py;
		});
		svg(plot, 'path', { d: area + close, fill: color, 'class': 'ping-rtt-area' });
		svg(plot, 'path', { d: line, fill: 'none', stroke: color, 'class': 'ping-rtt-line' });
		values.forEach(function(value, index) {
			if (!valid(value)) return;
			var dot = svg(plot, 'circle', { cx: x(index), cy: y(value), 'class': 'ping-rtt-dot', fill: color });
			if (options.pointLabel) svg(dot, 'title', {}, options.pointLabel(value, index));
		});

		var xStep = Math.max(1, Math.floor(options.xStep) || 1);
		if (options.summary) {
			(options.candles || []).forEach(function(candle, index) {
				if ((index + 1) % Math.max(1, Math.ceil(options.candleCount * 32 / (right - left))) && index != options.candles.length - 1) return;
				svg(plot, 'text', { x: chartLeft + (index + .5) * candleWidth, y: bottom + 12, 'text-anchor': 'middle', 'class': 'ping-small-label' }, candle.end);
			});
		}
		else for (i = xStep; i <= values.length; i += xStep)
			svg(plot, 'text', { x: x(i - 1), y: bottom + 12, 'text-anchor': 'middle' }, i + (options.offset || 0));
		if (options.caption) {
			var caption = svg(plot, 'text', { x: width / 2, y: height - 6, 'text-anchor': 'middle' });
			if (options.lossKey) svg(caption, 'tspan', { 'class': 'ping-loss-key' }, '■ ');
			svg(caption, 'tspan', {}, options.caption);
		}

		var sameBlock = canvas.rocketBlock === options.offset && canvas.rocketMarker && canvas.rocketMarker.sparkLeft === left;
		if (valid(options.progress)) {
			var position = left;
			if (sameBlock) {
				var matrix = window.getComputedStyle(canvas.rocketMarker).transform.match(/^matrix\(([^)]+)\)$/);
				if (matrix) position = Math.min(left + options.progress * (right - left), Number(matrix[1].split(',')[4]));
			}
			var end = position - 25;
			if (end > left) {
				if (!canvas.rocketSmokeId) canvas.rocketSmokeId = 'rocket-smoke-'+(++nextRocketSmokeId);
				var defs = svg(plot, 'defs', {});
				var gradient = svg(defs, 'linearGradient', { id: canvas.rocketSmokeId+'-fade', x1: '0%', x2: '100%', y1: '0%', y2: '0%' });
				svg(gradient, 'stop', { offset: '0%', 'stop-color': 'white', 'stop-opacity': .06 });
				svg(gradient, 'stop', { offset: '100%', 'stop-color': 'white', 'stop-opacity': .3 });
				var mask = svg(defs, 'mask', { id: canvas.rocketSmokeId, maskUnits: 'userSpaceOnUse', x: left - 40, y: 0, width: end - left + 80, height: top });
				svg(mask, 'rect', { x: left - 40, y: 0, width: end - left + 80, height: top, fill: 'url(#'+canvas.rocketSmokeId+'-fade)' });
				var smoke = svg(plot, 'g', { mask: 'url(#'+canvas.rocketSmokeId+')', 'pointer-events': 'none', 'aria-hidden': 'true' });
				for (var sx = left, n = 0; sx <= end; sx += 13, ++n) {
					var distance = end - sx, spread = Math.sqrt(distance), age = distance / (distance + 100);
					var shade = Math.round(195 - 105 * (1 - Math.abs(2 * age - 1)) + (n % 3 - 1) * 7);
					svg(smoke, 'ellipse', { cx: sx, cy: top - 15 + (n % 3 - 1) * (1.2 + age * 1.5),rx: 3 + spread * (.55 + (n % 3) * .06), ry: 1.5 + spread * (.23 + (n % 4) * .025), 'class': 'rocket-smoke-puff', style: '--rocket-smoke-shade:'+shade });
				}
			}
		}

		while (canvas.firstChild && canvas.firstChild !== canvas.rocketMarker)
			canvas.removeChild(canvas.firstChild);
		canvas.insertBefore(plot, canvas.rocketMarker || null);
		if (valid(options.progress)) {
			if (!canvas.rocketMarker) {
				var marker = svg(canvas, 'g', { 'pointer-events': 'none', 'aria-hidden': 'true' });
				var rocket = svg(marker, 'g', { 'class': 'rocket-motion' });
				var aura = svg(rocket, 'path', { d: 'M-10 -3 Q-13 -9 -16 -9 L-18 -7 L-21 -8 L-23 -6 L-27 -6.5 L-29 -4.5 L-34 -4 L-38 -2 L-43 0 L-38 2 L-34 4 L-29 4.5 L-27 6.5 L-23 6 L-21 8 L-18 7 L-16 9 Q-13 9 -10 3Z', fill: 'var(--rocket-flame-core)', opacity: .22 });
				svg(rocket, 'path', { d: 'M-3 -3 L-8 -7 Q-9 -8 -10 -7 L-12 -5 Q-10 -5 -9 -2 Z M-3 3 L-8 7 Q-9 8 -10 7 L-12 5 Q-10 5 -9 2 Z', 'class': 'rocket-fin' });
				marker.flame = svg(rocket, 'path', { 'class': 'rocket-flame' });
				marker.flameCore = svg(rocket, 'path', { 'class': 'rocket-flame-core' });
				svg(rocket, 'path', { d: 'M-10 -3 Q-4 -6 5 -4 Q11 -3 14 0 Q11 3 5 4 Q-4 6 -10 3Z', 'class': 'rocket-body' });
				svg(rocket, 'path', { d: 'M-9 1 Q-2 3 5 2 Q9 1 12 0 Q9 4 5 4 Q-4 6 -10 3Z', 'class': 'rocket-shade' });
				svg(rocket, 'path', { d: 'M7 -3.5 Q11 -3 14 0 Q11 3 7 3.5Z', 'class': 'rocket-nose' });
				svg(rocket, 'circle', { cx: 0, cy: 0, r: 2.8, 'class': 'rocket-window-ring' });
				svg(rocket, 'circle', { cx: 0, cy: 0, r: 1.9, 'class': 'rocket-window' });
				svg(rocket, 'circle', { cx: .6, cy: -.7, r: .55, 'class': 'rocket-window-light' });
				svg(rocket, 'path', { d: 'M-6 -0.8 Q-5 -0.8 -5 0 Q-5 .8 -6 .8 L-11 .55 Q-12 0 -11 -.55Z', 'class': 'rocket-fin-centre' });
				marker.sparkLayer = svg(canvas, 'g', { 'pointer-events': 'none', 'aria-hidden': 'true' });
				marker.sparks = [];
				function flickerFlame() {
					aura.setAttribute('transform', 'translate(-10 0) scale('+(.9+Math.random() * .2)+' 1) translate(10 0)');
					var length = 15 + Math.random() * 7, width = 2.5 + Math.random() * 1.5;
					var flicker = (Math.random() - .5) * 1.2;
					marker.flame.setAttribute('d', 'M-10 -3 Q-15 '+(-width)+' '+(-10 - length)+' '+flicker+
						' Q-15 '+width+' -10 3Z');
					marker.flameCore.setAttribute('d', 'M-10 -1.7 Q-13 -2 '+(-10 - length * .65)+' '+(flicker * .5)+
						' Q-13 2 -10 1.7Z');
					marker.sparks = marker.sparks.filter(function(spark) {
						if (++spark.age >= 6) { spark.node.remove(); return false; }
						spark.node.setAttribute('fill', spark.colors[spark.age]);
						spark.node.setAttribute('r', spark.size * (.6 + spark.age * .1));
						spark.node.setAttribute('opacity', .8 * (1 - spark.age / 6));
						return true;
					});
					var distance = (5 + Math.random() * 10) * marker.sparkSpacing;
					var index = Math.floor((marker.sparkEnd + 25 - distance - marker.sparkLeft) / 13);
					if (marker.sparks.length < 7 && distance >= 25 && index >= 0 && Math.random() < .4) {
						var sx = marker.sparkLeft + index * 13;
						var age = (marker.sparkEnd - sx) / (marker.sparkEnd - sx + 100);
						var sy = marker.sparkTop - 15 + (index % 3 - 1) * (1.2 + age * 1.5);
						var colors = Math.random() < .5 ? ['var(--rocket-spark-yellow)', 'var(--rocket-flame-core)', 'var(--rocket-nose)', 'var(--rocket-spark-orange)', 'var(--rocket-white)', 'var(--rocket-white)'] : ['var(--rocket-window)', 'var(--rocket-spark-light-blue)', 'var(--rocket-spark-navy)', 'var(--rocket-spark-blue)', 'var(--rocket-white)', 'var(--rocket-white)'];
						var spark = svg(marker.sparkLayer, 'circle', { cx: sx, cy: sy, r: .5, fill: colors[0], opacity: .8 });
						marker.sparks.push({ node: spark, age: 0, size: .7 + Math.random() * .7, colors: colors });
					}
				}
				flickerFlame();
				marker.flameTimer = setInterval(flickerFlame, 80);
				canvas.rocketMarker = marker;
			}
			if (canvas.rocketMarker.lastStep !== options.progressStep) {
				canvas.rocketMarker.lastStep = options.progressStep;
				canvas.rocketMarker.firstChild.style.transform = 'translateY('+((Math.random() - .5) * 2).toFixed(2)+'px)';
			}
			if (!sameBlock) {
				canvas.rocketMarker.sparks.forEach(function(spark) { spark.node.remove(); });
				canvas.rocketMarker.sparks = [];
			}
			canvas.rocketMarker.sparkSpacing = slot;
			canvas.rocketMarker.sparkEnd = end;
			canvas.rocketMarker.sparkLeft = left;
			canvas.rocketMarker.sparkTop = top;
			var duration = Math.max(100, Math.min(500, options.motionInterval || 100));
			canvas.rocketMarker.style.transition = sameBlock ? 'transform '+duration+'ms linear' : 'none';
			canvas.rocketBlock = options.offset;
			canvas.rocketMarker.style.transform = 'translate('+(left + Math.min(1, options.progress) * (right - left))+'px,'+(top - 15)+'px)';
		}
		else if (canvas.rocketMarker) {
			clearInterval(canvas.rocketMarker.flameTimer);
			canvas.removeChild(canvas.rocketMarker.sparkLayer);
			canvas.removeChild(canvas.rocketMarker);
			canvas.rocketMarker = null;
		}
	}

	return { draw: function(canvas, options) {
		if (options.type == 'linear') linear(canvas, options);
	} };
}());
/* END reusable chart code for chart.js */

var cprefix = 'tools_ping';
var pingdata = '', pingCommandLine = '', pingHistoryView = false, pingRunTime = '', pingHistoryId = '';
var pingHistoryKey = 'freshtomato_ping_history', pingHistoryLimit = 30, pingOutputLimit = 524288;
var pingTableLines = 0, pingChartOptions = null;
var pingtimes = [];
var pingcount = 0, pingsize = 0;
var pingclock = null;
var pinger = null;
var pingrun = null;
var stopping = false;

var pg = new TomatoGrid();
pg.setup = function() {
	this.init('ping-grid');
	this.headerSet(['Seq', 'Address', 'TX Bytes', 'TTL', 'RTT (ms)', '+/- (ms)', 'Observed at', 'Event']);
	this.header.cells[2].title = 'Estimated IP packet bytes: payload + 8-byte ICMP header + minimum IPv4 (20) or IPv6 (40) header. IP options, extension headers and link-layer overhead are excluded.';
	this.header.cells[6].title = 'Browser local time when this reply was first observed; includes polling delay.';
}

pg.populate = function() {
	var buf = pingdata.split('\n');
	var i, r, time;
	var last = null;
	var seen = {}, samples = [];
	var received = 0, sum = 0, min = Infinity, max = 0;
	var packets = null, ipHeader = 0;
	var jitter = 0;
	var times = [], output = E('ping-view').value == 'output' ? buf.slice() : null;
	var gaps = 0, outOfOrder = 0, routeChanges = 0, route = '';
	var flags, seq, stamp;
	var count = Math.max(1, Math.min(2000, Math.round(pingcount || Number(E('_f_count').value)) || Number(E('_f_count').defaultValue)));
	var lastSeq = -1;

	/* Polling appends complete lines only; old history may end mid-line */
	buf.pop();
	for (i = 0; i < buf.length; ++i) {
		if (r = buf[i].match(/^PING .* \(([^)]+)\)/)) {
			if (r[1].indexOf(':') >= 0) ipHeader = 40;
			else if (/^\d+\.\d+\.\d+\.\d+$/.test(r[1])) ipHeader = 20;
		}
		else if (r = buf[i].match(/^(\d+) bytes from (.+): (?:icmp_)?seq=(\d+) (?:ttl|hlim)=(-?\d+)(?: time=(\d+(?:\.\d+)?) ms)?/)) {
			seq = Number(r[3]);
			if (seq >= count) continue;
			flags = [];
			if (!pingtimes[i]) {
				stamp = new Date();
				pingtimes[i] = stamp.toTimeString().slice(0, 8)+'.'+stamp.getMilliseconds().pad(3);
				if (pingclock && pingclock.adaptive && seq >= pingclock.next) {
					pingclock.next = seq + 1;
					pingclock.at = pingclock.age;
				}
			}
			if (output) output[i] = '['+pingtimes[i]+'] '+buf[i];
			if (seen[seq]) flags.push('Duplicate');
			else {
				if (seq < lastSeq) { flags.push('Out of order'); ++outOfOrder; }
				else if (seq > lastSeq + 1) flags.push('Earlier replies not yet received');
				if (route && route != r[2]+'|'+r[4]) {
					flags.push('Address/TTL changed');
					++routeChanges;
				}
				route = r[2]+'|'+r[4];
			}
			lastSeq = Math.max(lastSeq, seq);
			time = r[5] == null ? null : Number(r[5]);
			if (time != null && (!isFinite(time) || time > 4294968)) time = null;
			if (E('ping-view').value == 'table' && i >= pingTableLines) this.insertData(-1, [Number(r[3]) + 1, r[2], ipHeader ? (pingsize + 8 + ipHeader)+' ('+ipHeader+'+8+'+pingsize+')' : '\u2014', r[4], time == null ? '\u2014' : time.toFixed(2),
				(last != null && time != null) ? (time - last).toFixed(2) : '', pingtimes[i], flags.join(', ')]);
			last = time;
			if (!seen[seq]) {
				seen[seq] = true;
				++received;
				if (time != null) {
					if (samples.length) jitter += Math.abs(time - samples[samples.length - 1][1]);
					samples.push([Number(r[3]), time]);
					times.push(time);
					sum += time;
					min = Math.min(min, time);
					max = Math.max(max, time);
				}
			}
		}
		else if ((r = buf[i].match(/^(\d+) packets transmitted, (\d+) (?:packets )?received,/)) && Number(r[1]) <= count && Number(r[2]) <= Number(r[1])) packets = r;
	}

	if (E('ping-view').value == 'table') pingTableLines = buf.length;
	E('ping-received').textContent = packets ? packets[2]+' / '+packets[1] : received+' / '+count;
	E('ping-min').textContent = samples.length ? min.toFixed(2)+' ms' : '\u2014';
	E('ping-avg').textContent = samples.length ? (sum / samples.length).toFixed(2)+' ms' : '\u2014';
	E('ping-max').textContent = samples.length ? max.toFixed(2)+' ms' : '\u2014';
	times.sort(function(a, b) { return a - b; });
	var rank = (times.length - 1) * .95, lower = Math.floor(rank);
	E('ping-p95').textContent = times.length ? (times[lower] + (times[Math.ceil(rank)] - times[lower]) * (rank - lower)).toFixed(2)+' ms' : '\u2014';

	E('ping-jitter').textContent = samples.length > 1 ? (jitter / (samples.length - 1)).toFixed(2)+' ms' : '\u2014';

	var bands = [], sampleValues = [];
	samples.forEach(function(sample) { sampleValues[sample[0]] = sample[1]; });
	/* The clock can advance the rocket, but only sequence gaps indicate missing replies. */
	if (pingclock && !pingclock.done && !stopping && pingclock.age - pingclock.at >= pingclock.timeout) {
		pingclock.expired = Math.min(count, Math.max(pingclock.expired, pingclock.next + Math.floor((pingclock.age - pingclock.at - pingclock.timeout) / pingclock.interval) + 1));
	}
	var observed = packets ? Number(packets[1]) : lastSeq + 1;
	var progress = Math.max(observed, pingclock ? pingclock.expired : 0);
	for (i = 0; i < observed; ++i) {
		if (seen[i]) continue;
		++gaps;
		bands[i] = 'Packet '+(i + 1) + (packets ? ': lost' : ': no reply yet (provisional)');
	}

	var loss = packets ? observed - Number(packets[2]) : gaps;
	E('ping-loss').textContent = observed ? (packets ? '' : '~ ')+loss+' / '+(100 * loss / observed).toFixed(1)+'%' : (pingclock ? '\u2014' : '0 / 0%');
	E('ping-loss').title = packets ? 'Final packet loss' : 'Estimated from sequence gaps. Late replies can reduce this value.';
	var candles = [], done = !!packets || (pingclock && pingclock.done);
	var offset = count > 100 && !done ? Math.floor(Math.max(0, observed - 1) / 100) * 100 : 0;
	var completed = count > 100 && done ? observed : offset;
	for (i = 0; i < completed; i += 100) {
		var end = Math.min(i + 100, completed), block = [];
		for (var j = i; j < end; ++j) if (seen[j] && sampleValues[j] != null) block.push(sampleValues[j]);
		var blockLoss = bands.slice(i, end).filter(Boolean).length;
		candles.push({ end: end, color: blockLoss ? 'var(--ping-candle-loss)' : (pingHistoryView ? 'var(--ping-rtt-history)' : 'var(--ping-candle)'),
			title: 'Packets '+(i + 1)+'–'+end+': '+blockLoss + (packets ? ' lost' : ' missing (estimated)')+
				(block.length ? ', min '+Math.min.apply(null, block)+', max '+Math.max.apply(null, block)+' ms' : ', no replies'),
			open: block[0], close: block[block.length - 1],
			low: block.length ? Math.min.apply(null, block) : null, high: block.length ? Math.max.apply(null, block) : null });
	}
	var values = new Array(Math.min(100, count - offset));

	samples.forEach(function(sample) {
		if (!(done && count > 100) && sample[0] >= offset && sample[0] < offset + values.length) values[sample[0] - offset] = sample[1];
	});
	var timeout = E('_f_timeout');
	pingChartOptions = {
		type: 'linear', color: pingHistoryView ? 'var(--ping-rtt-history)' : null, values: values, bands: done && count > 100 ? [] : bands.slice(offset, offset + values.length), finalLoss: !!packets,
		candles: candles, candleCount: Math.ceil(count / 100), summary: done && count > 100, offset: offset, unit: 'ms', headroom: 10,
		progress: pinger && !done && !stopping ? Math.min(1, (progress - offset) / values.length) : null, progressStep: progress, motionInterval: Number(E('_f_interval').value),
		xStep: count > 50 ? 5 : (count > 25 ? 2 : 1),
		interaction: { click: function(point) {
			timeout.value = Math.min(60000, Math.round(point.value * 100) / 100);
			ferror.clear(timeout);
			cookie.set('pingtimeout', timeout.value);
			redrawPingChart();
		} },
		pointLabel: function(value, index) { return 'Seq '+(index + offset + 1)+': '+value+' ms'; },
		lossKey: true, caption: (packets || !pingclock ? 'Packet/s loss: '+loss : 'Missing replies (estimated): '+gaps)+' | Out-of-order: '+outOfOrder+' | Possible route changes: '+routeChanges
	};
	redrawPingChart();
	if (!output) return;
	var follow = E('ping-debug').scrollTop + E('ping-debug').clientHeight >= E('ping-debug').scrollHeight - 4;
	E('ping-debug').value = (pingCommandLine ? pingCommandLine+'\n' : '') + output.join('\n');
	if (follow) E('ping-debug').scrollTop = E('ping-debug').scrollHeight;
}

function redrawPingChart() {
	if (!pingChartOptions) return;
	var value = Number(E('_f_timeout').value.trim());
	pingChartOptions.split = E('_f_split').checked;
	pingChartOptions.guide = value > 0 && value <= 60000 ? { value: value, label: 'Visual checkpoint only' } : null;
	TomatoChart.draw(E('ping-chart'), pingChartOptions);
}

function verifyFields(focused, quiet) {
	var s;
	var e;

	e = E('_f_addr');
	s = e.value.trim();
	if (s && (!s.match(/^[a-z\d:][a-z\d.:-]*$/i) || s.length > 64)) {
		ferror.set(e, 'Invalid hostname/address', quiet);
		return 0;
	}
	ferror.clear(e);

	if (E('_f_iface').value && !/^[a-z\d_.:@+-]{1,15}$/i.test(E('_f_iface').value)) {
		ferror.set(E('_f_iface'), 'Invalid interface', quiet);
		return 0;
	}
	ferror.clear(E('_f_iface'));

	var valid = [['count', 1, 2000], ['size', 1, 10240], ['interval', 0, 5000]].every(function(field) {
		var input = E('_f_' + field[0]);
		if (!input.value.trim()) { ferror.clear(input); return true; }
		return v_range(input, quiet, field[1], field[2]);
	});
	e = E('_f_interval');
	s = e.value.trim();
	if (s && Number(s) > 0 && Number(s) < 5) {
		ferror.set(e, 'Valid range: 0 or 5-5000 ms', quiet);
		return 0;
	}
	e = E('_f_timeout');
	s = e.value.trim();
	if (s && (!/^\d+(?:\.\d+)?$/.test(s) || Number(s) < 0 || Number(s) > 60000)) {
		ferror.set(e, 'Invalid number. Valid range: 0-60000 ms', quiet);
		return 0;
	}
	ferror.clear(e);
	return valid;
}

function spin(x) {
	E('pingb').disabled = false;
	E('pingb').value = x ? 'Stop' : 'Ping';
	E('_f_addr').disabled = x;
	E('_f_iface').disabled = x;
	E('_f_count').disabled = x;
	E('_f_size').disabled = x;
	E('_f_interval').disabled = x;
	E('ping-default').disabled = x;
	E('_f_remember').disabled = x;
	E('ping-random').disabled = x;
	E('ping-history').disabled = x;
	if (x) E('ping-history-remove').disabled = true;
	E('ping-spin').style.display = (x ? 'inline-block' : 'none');
	if (!x) {
		pinger = null;
		showPingHistory();
		if (pingChartOptions) { pingChartOptions.progress = null; redrawPingChart(); }
	}
}

function pingError(message) {
	spin(0);
	E('ping-error').textContent = message;
}

function pingEstimate() {
	var count = E('_f_count'), interval = E('_f_interval');
	var c = count.value.trim() || count.defaultValue, i = interval.value.trim() || interval.defaultValue;
	var seconds = Math.ceil(Math.max(0, Number(c) - 1) * Number(i) / 1000);
	E('ping-estimate').textContent = /^\d+$/.test(c) && c >= 1 && c <= 2000 && /^\d+$/.test(i) && i >= 5 && i <= 5000 ? '~ '+String(Math.floor(seconds / 60)).padStart(2, '0')+':'+String(seconds % 60).padStart(2, '0') : '~ --:--';
}

function pingDefaults() {
	if (pinger) return;
	E('_f_iface').value = '';
	cookie.set('pingiface', '');
	['count', 'size', 'interval', 'timeout'].forEach(function(name) {
		var e = E('_f_'+name);
		e.value = e.defaultValue;
		ferror.clear(e);
		cookie.set('ping'+name, e.value);
	});
	if (!pingclock && !pingdata) pingcount = Number(E('_f_count').value);
	pingEstimate();
	pg.populate();
}

function pingRandom() {
	if (pinger) return;
	[['count', 1, 2000], ['size', 1, 1400], ['interval', 0, 1996]].forEach(function(field) {
		var e = E('_f_'+field[0]);
		var value = field[1] + Math.floor(Math.random() * (field[2] - field[1] + 1));
		e.value = field[0] == 'interval' && value ? value + 4 : value;
		ferror.clear(e);
		cookie.set('ping'+field[0], e.value);
	});
	if (!pingclock && !pingdata) pingcount = Number(E('_f_count').value);
	pingEstimate();
	pg.populate();
}

function setPingView(view) {
	if (view != 'table' && view != 'output') view = 'none';
	E('ping-view').value = view;
	E('ping-grid').style.display = view == 'table' ? '' : 'none';
	E('ping-output').style.display = view == 'output' ? 'block' : 'none';
	E('ping-display').style.display = view == 'none' ? 'none' : 'block';
	cookie.set('pingview', view);
	pg.populate();
}

function pingDate(date) {
	return String(date.getFullYear()).slice(-2)+'/'+(date.getMonth() + 1).pad(2)+'/'+date.getDate().pad(2) +
		' - '+date.getHours().pad(2)+':'+date.getMinutes().pad(2)+':'+date.getSeconds().pad(2);
}

function readPingHistory() {
	try {
		var data = JSON.parse(localStorage.getItem(pingHistoryKey) || '[]');
		return Array.isArray(data) ? data.slice(0, pingHistoryLimit).filter(function(item) {
			return item && typeof item.id == 'string' && typeof item.date == 'string' &&
				typeof item.target == 'string' && item.fields &&
				['addr', 'iface', 'count', 'size', 'interval', 'timeout'].every(function(name) {
					return typeof item.fields[name] == 'string' && item.fields[name].length <= 64;
				}) && /^\d+$/.test(item.fields.count) && item.fields.count >= 1 && item.fields.count <= 2000 &&
				/^\d+$/.test(item.fields.size) && item.fields.size >= 1 && item.fields.size <= 10240 &&
				typeof item.data == 'string' && item.data.length <= pingOutputLimit &&
				(!item.times || (Array.isArray(item.times) && item.times.length <= 10000 &&
					item.times.every(function(t) { return t == null || (typeof t == 'string' && t.length <= 12); })));
		}) : [];
	}
	catch (e) { return []; }
}

function showPingHistory() {
	var list = readPingHistory(), menu = E('ping-history');
	if (!menu.style.height && menu.offsetHeight) {
		menu.style.height = menu.offsetHeight+'px';
	}
	menu.options.length = 0;
	menu.options.add(new Option('🧾 History', ''));
	menu.options.add(new Option('🧹 Clear all', 'clear'));
	var selected = '';
	for (var i = list.length - 1; i >= 0; --i) {
		var option = new Option(list[i].date+' - '+list[i].target, String(i));
		if (list[i].id === pingHistoryId) {
			selected = String(i);
			option.disabled = menu.disabled;
		}
		menu.options.add(option);
	}
	menu.value = selected;
	menu.style.display = '';
	E('ping-history-wrap').style.visibility = list.length ? 'visible' : 'hidden';
	E('ping-history-remove').disabled = menu.disabled || !selected;
}

function savePingHistory() {
	if (!E('_f_remember').checked || !pingHistoryId || pingHistoryView) return;
	var list = readPingHistory().filter(function(item) { return item.id !== pingHistoryId; });
	var fields = {};
	['addr', 'iface', 'count', 'size', 'interval', 'timeout'].forEach(function(name) { fields[name] = E('_f_'+name).value; });
	list.unshift({ id: pingHistoryId, date: pingRunTime, target: fields.addr, fields: fields, data: pingdata,
		times: pingtimes, command: pingCommandLine, clock: pingclock, stopped: stopping,
		message: E('ping-chart-message').textContent, error: E('ping-error').textContent });
	list.length = Math.min(list.length, pingHistoryLimit);
	while (list.length) {
		try { localStorage.setItem(pingHistoryKey, JSON.stringify(list)); showPingHistory(); return; }
		catch (e) {
			if (e.name != 'QuotaExceededError' && e.name != 'NS_ERROR_DOM_QUOTA_REACHED') break;
			list.pop();
		}
	}
	E('ping-error').textContent = 'Unable to save ping history in browser storage.';
}

function selectPingHistory(menu) {
	var choice = menu.value;
	E('ping-history-remove').disabled = true;
	if (!choice || pinger) return;
	if (choice == 'clear') {
		try { localStorage.removeItem(pingHistoryKey); pingHistoryId = ''; showPingHistory(); }
		catch (e) { E('ping-error').textContent = 'Unable to clear ping history.'; }
		return;
	}
	var item = readPingHistory()[Number(choice)];
	if (!item || !item.fields || typeof item.data != 'string') return;
	['addr', 'count', 'size', 'interval', 'timeout'].forEach(function(name) { E('_f_'+name).value = item.fields[name]; });
	pingEstimate();
	var iface = E('_f_iface');
	if (item.fields.iface && !Array.prototype.some.call(iface.options, function(option) { return option.value == item.fields.iface; }))
		iface.options.add(new Option(item.fields.iface, item.fields.iface));
	iface.value = item.fields.iface || '';
	pingHistoryView = true;
	pingHistoryId = item.id;
	E('ping-history-remove').disabled = false;
	pingRunTime = item.date;
	pingcount = Number(item.fields.count);
	pingsize = Number(item.fields.size);
	pingdata = item.data;
	pingtimes = Array.isArray(item.times) ? item.times : [];
	pingCommandLine = item.command || '';
	pingclock = { done: true, expired: item.clock ? fixInt(item.clock.expired, 0, pingcount, 0) : 0 };
	stopping = !!item.stopped;
	pingTableLines = 0;
	pg.removeAllData();
	E('ping-chart-message').textContent = item.message || '';
	E('ping-error').textContent = item.error || '';
	pg.populate();
}

function removePingHistory() {
	if (pinger || !pingHistoryId) return;
	var list = readPingHistory(), index = list.findIndex(function(item) { return item.id === pingHistoryId; });
	if (index < 0) { pingHistoryId = ''; showPingHistory(); return; }
	list.splice(index, 1);
	try {
		if (list.length) localStorage.setItem(pingHistoryKey, JSON.stringify(list));
		else localStorage.removeItem(pingHistoryKey);
	}
	catch (e) { E('ping-error').textContent = 'Unable to remove ping history.'; return; }
	pingHistoryId = '';
	showPingHistory();
	if (list.length) {
		E('ping-history').value = String(Math.max(0, index - 1));
		selectPingHistory(E('ping-history'));
	}
	else {
		pingHistoryView = false;
		pingdata = ''; pingtimes = []; pingCommandLine = ''; pingclock = null; stopping = false; pingcount = 0;
		pingTableLines = 0;
		pg.removeAllData();
		E('ping-chart-message').textContent = '';
		E('ping-error').textContent = '';
		pg.populate();
	}
}

/* shell.cgi returns a quoted string encoded by web_putj_utf8() */
function decodePingReply(text) {
	var m = text.length <= pingOutputLimit * 6 + 256 && text.match(/^\s*cmdresult = '([\s\S]*)';\s*$/);
	if (!m) throw new Error('Invalid shell response');
	return m[1].replace(/\\(?:x([\da-f]{2})|u([\da-f]{4}))|['\\\r\n]/gi, function(match, x, u) {
		if (!x && !u) throw new Error('Invalid shell escape');
		return String.fromCharCode(parseInt(x || u, 16));
	});
}

function pingCommand(command, completed, run) {
	var request = new XmlHttp();
	pinger = request;
	function failed() {
		if (run != pingrun || !pinger) return;
		if (pingclock) pingclock.done = true;
		pingError('Unable to read ping output. The router will stop the test automatically.');
		savePingHistory();
	}
	var timer = setTimeout(function() { request.abort(); failed(); }, 15000);
	request.onCompleted = function(text) {
		clearTimeout(timer);
		if (run != pingrun || !pinger) return;
		try { completed(decodePingReply(text)); }
		catch (e) { failed(); }
	};
	request.onError = function() { clearTimeout(timer); failed(); };
	request.post('shell.cgi', 'action=execute&command='+escapeCGI(command));
}

function pollPing(dir, run) {
	if (run != pingrun || !pinger) return;
	/* Read the completion marker before the output, and acknowledge after reading */
	pingCommand('[ -f '+dir+'/out ] || exit 1\n: >'+dir+'/live\n'+
		(run.stopped ? ': >'+dir+'/stop\n' : '')+
		's=running\n[ ! -f '+dir+'/done ] || read s < '+dir+'/done\necho "$s"\n'+
		'if [ -f '+dir+'/start ] && read t < '+dir+'/start; then echo "$t"; else echo 0; fi\n'+
		'read t rest < /proc/uptime\necho "$t"\ntail -n +'+(run.lines + 1)+' '+dir+'/out\n'+
		'[ "$s" != running ] && : >'+dir+'/ack', function(text) {
		var header = text.match(/^(done|running|stopped|expired)\n(\d+(?:\.\d+)?)\n(\d+(?:\.\d+)?)\n/);
		if (!header) throw new Error('Invalid ping status');
		var done = header[1] != 'running', chunk = text.substring(header[0].length);
		pingclock.age = Number(header[2]) ? Math.max(0, (Number(header[3]) - Number(header[2])) * 1000) : 0;
		pingclock.done = done;
		/* Do not consume a partial line while ping is writing it */
		if (done && chunk && chunk.slice(-1) != '\n') chunk += '\n';
		chunk = chunk.substring(0, chunk.lastIndexOf('\n') + 1);
		if (pingdata.length + chunk.length > pingOutputLimit) throw new Error('Ping output limit exceeded');
		run.lines += (chunk.match(/\n/g) || []).length;
		if (run.lines > 10000) throw new Error('Ping line limit exceeded');
		pingdata += chunk;
		pg.populate();
		if (done) {
			spin(0);
			E('ping-chart-message').textContent = '';
			if (header[1] == 'expired') E('ping-error').textContent = 'Ping expired or the browser stopped polling.';
			else if (run.reason && header[1] == 'stopped' && !/^\d+ bytes from .+: (?:icmp_)?seq=\d+ (?:ttl|hlim)=/m.test(pingdata))
				E('ping-chart-message').textContent = run.reason;
			else if (stopping && !/^\d+ packets transmitted,/m.test(pingdata))
				E('ping-chart-message').textContent = 'Ping stopped before final statistics were available.';
			else if (!stopping && !/^\d+ packets transmitted,/m.test(pingdata))
				E('ping-error').textContent = pingdata.trim() || 'Ping returned no output.';
			else if (!stopping && /^\d+ packets transmitted, 0 (?:packets )?received,/m.test(pingdata))
				E('ping-chart-message').textContent = 'The host did not respond to ping.';
			savePingHistory();
			return;
		}
		var replied = /^\d+ bytes from .+: (?:icmp_)?seq=\d+ (?:ttl|hlim)=/m.test(pingdata);
		if (!stopping && pingcount >= 3 && !replied && pingclock.expired >= 3) {
			E('ping-chart-message').textContent = 'No initial replies yet; waiting for late replies...';
			if (pingclock.age >= Math.max(5000, 2 * pingclock.interval + pingclock.timeout)) {
				run.reason = 'No replies to the initial ping attempts. Ping aborted.';
				ping();
			}
		}
		else if (!stopping && replied) E('ping-chart-message').textContent = '';
		setTimeout(function() { pollPing(dir, run); }, Math.max(250, Math.min(500, Number(E('_f_interval').value))));
	}, run);
}

function ping() {
	if (pinger) {
		stopping = pingrun.stopped = true;
		E('pingb').value = 'Stopping...';
		E('pingb').disabled = true;
		if (pingChartOptions) { pingChartOptions.progress = null; redrawPingChart(); }
		return;
	}

	['addr', 'count', 'size', 'interval', 'timeout'].forEach(function(name) {
		var e = E('_f_'+name);
		if (!e.value.trim()) e.value = name == 'addr' ? 'www.google.com' : e.defaultValue;
	});
	if (!verifyFields(null, 0)) return;

	stopping = false;
	pingHistoryView = false;
	pingRunTime = pingDate(new Date());
	pingHistoryId = Date.now()+'-'+Math.random().toString(36).slice(2);
	var run = pingrun = { lines: 0, stopped: false };
	spin(1);

	var addr = E('_f_addr').value.trim();
	var count = Number(E('_f_count').value);
	pingcount = count;
	var size = Number(E('_f_size').value);
	pingsize = size;
	var interval = Number(E('_f_interval').value) / 1000;
	pingCommandLine = 'ping -c '+count+' -s '+size+(interval ? ' -i '+interval : ' -A')+
		(E('_f_iface').value ? " -I '"+E('_f_iface').value+"'" : '')+" '"+addr+"'";
	E('ping-error').textContent = '';
	E('ping-chart-message').textContent = '';
	pingdata = '';
	pingtimes = [];
	pingTableLines = 0;
	pg.removeAllData();
	pingclock = { age: 0, at: 0, next: 0, expired: 0, interval: (interval || 1) * 1000, timeout: 1000, adaptive: !interval, done: false };
	/* Private output per run. A heartbeat bounds orphaned tests */
	var nonce = Date.now().toString(36) + Math.random().toString(36).slice(2);
	var limit = Math.ceil(count * (interval || 1)) + 60;
	pingCommand('umask 077\nulimit -f 1024 || exit 1\np=/tmp/ping.$$-'+nonce+'\nmkdir "$p" || exit 1\n'+
		': >"$p/out" || { rmdir "$p"; exit 1; }\n( '+pingCommandLine+' >"$p/out" 2>&1 &\n'+
		'pid=$!\nidentity() { read -r line < /proc/"$pid"/stat || return 1; set -- ${line##*) }; [ "$1" != Z ] || return 1; printf "%s:%s" "$2" "${20}"; }\n'+
		'id=$(identity 2>/dev/null)\nalive() { [ -n "$id" ] && [ "$(identity 2>/dev/null)" = "$id" ]; }\n'+
		'idle=0\nstartup=30\nleft='+limit+'\ns=done\nwhile alive; do\n'+
		'if [ ! -f "$p/start" ] && [ -S /proc/"$pid"/fd/0 ]; then read t rest < /proc/uptime; echo "$t" >"$p/start"; fi\n' +
		'if [ -f "$p/live" ]; then rm -f "$p/live"; idle=0; else idle=$((idle+1)); fi\n' +
		'if [ -f "$p/stop" ]; then s=stopped; break; fi\n' +
		'if [ ! -f "$p/start" ]; then startup=$((startup-1)); fi\n' +
		'if [ "$idle" -ge 20 ] || [ "$left" -le 0 ] || [ "$startup" -le 0 ]; then s=expired; break; fi\n' +
		'left=$((left-1))\nsleep 1\ndone\n' +
		'if [ "$s" != done ] && alive; then kill -INT "$pid" 2>/dev/null; sleep 1; if alive; then kill -TERM "$pid" 2>/dev/null; sleep 1; fi; if alive; then kill -KILL "$pid" 2>/dev/null; fi; fi\n' +
		'wait "$pid"\nprintf "%s\\n" "$s" >"$p/state"\nmv "$p/state" "$p/done"\n' +
		'n=0\nwhile [ ! -f "$p/ack" ] && [ "$n" -lt 30 ]; do sleep 1; n=$((n+1)); done\nrm -rf "$p" ) <\/dev/null >/dev/null 2>&1 &\nprintf "%s" "$p"', function(dir) {
		if (!/^\/tmp\/ping\.\d+-[a-z\d]+$/.test(dir)) throw new Error('Invalid ping directory');
		pollPing(dir, run);
	}, run);
	pg.populate();

	cookie.set('pingaddr', addr);
	cookie.set('pingcount', count);
	cookie.set('pingsize', size);
	cookie.set('pingtimeout', E('_f_timeout').value);
	cookie.set('pinginterval', E('_f_interval').value);
	cookie.set('pingiface', E('_f_iface').value);
}

function init() {
	var s;
	Object.keys(netdev).sort().forEach(function(name) {
		if (/^[a-z\d_.:@+-]{1,15}$/i.test(name)) E('_f_iface').options.add(new Option(name, name));
	});
	if ((s = cookie.get('pingiface')) != null && Array.prototype.some.call(E('_f_iface').options, function(option) { return option.value == s; })) E('_f_iface').value = s;

	E('_f_split').checked = cookie.get('pingsplit') == '1';
	E('_f_split').onchange = function() {
		cookie.set('pingsplit', this.checked ? '1' : '0');
		redrawPingChart();
	};
	E('_f_remember').checked = cookie.get('pingremember') == '1';
	E('_f_remember').onchange = function() { cookie.set('pingremember', this.checked ? '1' : '0'); };
	if ((s = cookie.get('pingaddr')) != null) E('_f_addr').value = s;
	if ((s = cookie.get('pingcount')) != null) E('_f_count').value = s;
	if ((s = cookie.get('pingsize')) != null) E('_f_size').value = s;
	if ((s = cookie.get('pingtimeout')) != null) E('_f_timeout').value = s;
	if ((s = cookie.get('pinginterval')) != null) E('_f_interval').value = s;
	E('_f_count').oninput = E('_f_interval').oninput = pingEstimate;
	pingEstimate();

	['addr', 'iface', 'count', 'size', 'interval', 'timeout'].forEach(function(name) {
		E('_f_'+name).onkeydown = function(ev) {
			if (checkEvent(ev).keyCode == 13) { if (!pinger) ping(); return false; }
		}
	});
	E('_f_count').onblur = function() {
		if (pinger || (this.value.trim() && !v_range(this, 0, 1, 2000))) return;
		ferror.clear(this);
		if (!pingclock && !pingdata) pingcount = Number(this.value.trim() || this.defaultValue);
		pg.populate();
	};
	['_f_addr', '_f_count', '_f_size', '_f_interval', '_f_timeout'].forEach(function(id) {
		E(id).onchange = function() { if (!pinger) cookie.set('ping'+id.substring(3), this.value.trim()); };
	});
	E('_f_iface').onchange = function() { if (!pinger) cookie.set('pingiface', this.value); };

	spin(0);
	pg.populate();
	addEvent(window, 'resize', redrawPingChart);
}
</script>
</head>

<body onload="init()">
<form action="javascript:{}">
<table id="container">
<tr><td colspan="2" id="header">
	<div class="title"><a href="/">Tomato64</a></div>
	<div class="version">Version <% version(); %> on <% nv("t_model_name"); %><span class="blinking bl2"><script><% anonupdate(); %> anon_update()</script>&nbsp;</span></div>
</td></tr>
<tr id="body"><td id="navi"><script>navi()</script></td>
<td id="content" class="advping">
<div id="ident"><% ident(); %> | <script>wikiLink();</script></div>

<!-- / / / -->

<div class="section-title" id="ping-title">Ping <span id="ping-history-wrap">&nbsp;- <span id="ping-history-controls"><select id="ping-history" aria-label="Ping history" onchange="selectPingHistory(this)"><option value="">History</option></select> <input type="button" id="ping-history-remove" onclick="removePingHistory()" value="◄ Remove" disabled></span></span></div>
<div class="section" id="ping-response">
	<div class="fields bl2" id="ping-summary">
		<span>Replies<b id="ping-received">0 / 20</b></span>
		<span>Packet Loss<b id="ping-loss">&mdash;</b></span>
		<span>Minimum<b id="ping-min">&mdash;</b></span>
		<span>Average<b id="ping-avg">&mdash;</b></span>
		<span>Maximum<b id="ping-max">&mdash;</b></span>
		<span title="95th percentile of unique timed replies (linear interpolation)">95%ile<b id="ping-p95">&mdash;</b></span>
		<span title="Mean absolute difference between successive round-trip times">Jitter<b id="ping-jitter">&mdash;</b></span>
	</div>
	<div class="bl2">
		<div id="ping-chart-wrap">
			<svg id="ping-chart" role="img" aria-label="Ping round-trip times and packet loss by sequence number"></svg>
			<div id="ping-chart-message" role="status"></div>
		</div>
	</div>
</div>

<!-- / / / -->

<div class="section-title">Parameters</div>
<div class="section" id="ping-parameters">
	<script>
		createFieldTable('', [
			{ rid: 'ping-target-row', title: 'Target / Source Interface', name: 'f_addr', type: 'text', maxlen: 64, size: 24, value: '', suffix: ' / <select id="_f_iface" aria-label="Source interface" title="Source interface"><option value="">* Auto<\/option><\/select> <input type="button" value="Ping" onclick="ping()" id="pingb"> <label id="ping-save-label"><input type="checkbox" id="_f_remember"> Save result<\/label> <img src="spin.svg" alt="" id="ping-spin">' },
			{ title: 'Count', name: 'f_count', type: 'text', maxlen: 4, size: 7, value: '50', placeholder: '50', suffix: ' <small>1-100 / 101-2000<\/small>' },
			{ title: 'Payload', name: 'f_size', type: 'text', maxlen: 5, size: 7, value: '36', placeholder: '36', suffix: ' <small>bytes<\/small>' },
			{ title: 'Interval', name: 'f_interval', type: 'text', maxlen: 4, size: 7, value: '350', placeholder: '350', suffix: ' <small>0 / 5-5000 ms<\/small>' },
			{ title: ' ', text: '<input type="button" value="Defaults" onclick="pingDefaults()" id="ping-default"> <input type="button" value="Random" onclick="pingRandom()" id="ping-random"> <span id="ping-estimate" title="Estimated send time; adaptive mode and reply delays vary">~ --:--<\/span>' },
			{ title: 'Reference line', name: 'f_timeout', type: 'text', attrib: 'oninput="redrawPingChart()"', maxlen: 8, size: 7, value: '0', placeholder: '0', suffix: ' <small>ms (0 to hide)<\/small>' },
			{ title: 'Output', text: '<select id="ping-view" onchange="setPingView(this.value)"><option value="none" selected>None<\/option><option value="table">Table<\/option><option value="output">System<\/option><\/select> <label><input type="checkbox" id="_f_split"> Split charts<\/label>' }
		]);
	</script>
	<div class="bl2" id="ping-display">
		<div class="tomato-grid" id="ping-grid"></div>
		<div id="ping-output">
			<textarea id="ping-debug" readonly aria-label="System output" title="Reply timestamps are browser observation times and include polling delay." spellcheck="false"></textarea>
		</div>
	</div>
</div>

<div id="ping-error" role="alert"></div>

<!-- / / / -->

<script>writeToggleSectionTitle('Notes', 'notes', 'ping-notes-title');</script>
<div class="section" id="sesdiv_notes">
	<ul>
		<li><b>Save history:</b> Stores up to 30 ping results in browser storage for later viewing.</li>
		<li><b>Count:</b> Number of requests (1–2000). The chart shows up to 100 individual requests at a time; completed blocks are summarised as candles.</li>
		<li><b>Split charts:</b> During tests longer than 100 requests, show completed blocks on the left and live RTTs on the right. The final summary uses the full width.</li>
		<li><b>Packet Loss:</b> A tilde (~) marks an estimate based on gaps in reply sequence numbers. Late replies update the estimate. Final statistics include missing replies at the end of the test.</li>
		<li><b>Payload:</b> Data bytes per request. Add 8 bytes for the ICMP header and at least 20 bytes for IPv4 or 40 bytes for IPv6; link-layer overhead is additional. For example, 36 bytes of payload produces a 64-byte IPv4 packet before link-layer overhead.</li>
		<li><b>Interval:</b> A positive value sends requests at that static interval (milliseconds, passed as float seconds). Replies may take less or more time than the interval; requests can overlap when replies take longer. Varying response times can cause out-of-order replies. Zero uses adaptive mode (<code>-A</code>): either a reply or timeout triggers the next request. So overlap is still possible but less likely.
	<p>Each box shows one request from sending to receiving its reply.</p>
	<div id="ping-notes-diagrams">
		<figure><figcaption>Interval 0: adaptive sending frequency</figcaption>
			<svg viewBox="0 0 290 105" role="img" aria-label="Requests follow one another after each reply">
				<path d="M12 86H270M264 82L270 86 264 90" fill="none" stroke="currentColor" opacity=".65"/>
				<g fill-opacity=".4"><rect x="16" y="13" width="76" height="26" rx="3" fill="var(--ping-rtt)" stroke="var(--ping-rtt)"/><rect x="92" y="13" width="76" height="26" rx="3" fill="var(--ping-note-orange)" stroke="var(--ping-note-orange)"/><rect x="168" y="13" width="76" height="26" rx="3" fill="var(--ping-note-green)" stroke="var(--ping-note-green)"/></g>
				<g class="ping-note-label" text-anchor="middle"><text x="54" y="30">1</text><text x="130" y="30">2</text><text x="206" y="30">3</text></g>
				<path d="M16 43H92l-4 -2m4 2l-4 2M92 48H168l-4 -2m4 2l-4 2M168 53H244l-4 -2m4 2l-4 2" fill="none" stroke="currentColor" stroke-width=".7"/><g class="ping-note-small" text-anchor="middle"><text x="16" y="66">tx1</text><text x="92" y="66">tx2</text><text x="168" y="66">tx3</text><text x="92" y="78">rx1</text><text x="168" y="78">rx2</text><text x="244" y="78">rx3</text></g><text x="251" y="30" fill="currentColor">…</text>
				<text x="270" y="103" text-anchor="end" class="ping-note-time">Time</text>
			</svg>
		</figure>
		<figure><figcaption>Interval ≥5 ms: static sending frequency</figcaption>
			<svg viewBox="0 0 290 105" role="img" aria-label="Requests overlap when replies take longer than the interval">
				<path d="M12 86H238M232 82L238 86 232 90" fill="none" stroke="currentColor" opacity=".65"/>
				<g fill-opacity=".4"><rect x="16" y="13" width="76" height="26" rx="3" fill="var(--ping-rtt)" stroke="var(--ping-rtt)"/><rect x="76" y="13" width="76" height="26" rx="3" fill="var(--ping-note-orange)" stroke="var(--ping-note-orange)"/><rect x="136" y="13" width="76" height="26" rx="3" fill="var(--ping-note-green)" stroke="var(--ping-note-green)"/></g>
				<g class="ping-note-label" text-anchor="middle"><text x="54" y="30">1</text><text x="114" y="30">2</text><text x="174" y="30">3</text></g>
				<path d="M16 43H92l-4 -2m4 2l-4 2M76 48H152l-4 -2m4 2l-4 2M136 53H212l-4 -2m4 2l-4 2" fill="none" stroke="currentColor" stroke-width=".7"/><g class="ping-note-small" text-anchor="middle"><text x="16" y="66">tx1</text><text x="76" y="66">tx2</text><text x="136" y="66">tx3</text><text x="92" y="78">rx1</text><text x="152" y="78">rx2</text><text x="212" y="78">rx3</text></g><text x="219" y="30" fill="currentColor">…</text>
				<text x="238" y="103" text-anchor="end" class="ping-note-time">Time</text>
			</svg>
		</figure>
	</div>
	</li>
		<li><b>Reference line:</b> A visual checkpoint in milliseconds; enter 0 to hide it. To set it type in or click on the chart.</li>
		<li><b>Output:</b> None hides details; Table shows individual replies; System shows the command and ping output.</li>
	</ul>
</div>

<!-- / / / -->

<div id="footer">
	&nbsp;
</div>

</td></tr>
</table>
</form>
<script>
	insOvl();
	E('sesdiv_notes').style.display = 'none';
	restoreVisibility(cprefix, 'notes');
	pg.setup();
	var savedCount = cookie.get('pingcount');
	if (savedCount != null) E('_f_count').value = savedCount;
	setPingView(cookie.get('pingview'));
</script>
</body>
</html>
