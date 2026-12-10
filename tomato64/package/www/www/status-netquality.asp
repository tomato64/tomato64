<!DOCTYPE HTML PUBLIC "-//W3C//DTD HTML 4.01//EN" "http://w3.org">
<html>
<head>
<meta http-equiv="content-type" content="text/html;charset=utf-8">
<meta name="robots" content="noindex,nofollow">
<title>[<% ident(); %>] Status: Network Quality</title>
<link rel="stylesheet" type="text/css" href="tomato.css">
<% css(); %>
<script type="text/javascript" src="tomato.js"></script>
<style>
.nq-grid-3 { display: grid; grid-template-columns: repeat(3, 1fr); gap: 16px; margin-bottom: 16px; }
@media (max-width: 900px) { .nq-grid-3 { grid-template-columns: 1fr; } }
.nq-card { background: var(--tomato-panel-background, #161b22); border: 1px solid rgba(128,128,128,0.28); border-radius: 12px; padding: 18px 20px; display: flex; flex-direction: column; justify-content: space-between; color: var(--tomato-color, #e6edf3); }
.nq-inner { background: var(--tomato-background, #0d1117); border: 1px solid rgba(128,128,128,0.25); border-radius: 10px; padding: 22px; text-align: center; }
.nq-big { font-size: 36px; font-weight: 800; color: var(--tomato-color, #f0f6fc); line-height: 1.1; }
.nq-badge { font-size: 15px; font-weight: 700; color: #00d0b6; margin-left: 10px; }
.nq-sub { font-size: 11px; color: #8b949e; text-transform: uppercase; letter-spacing: 0.5px; margin-bottom: 8px; }
.nq-row { display: flex; justify-content: space-between; align-items: center; margin: 6px 0; font-size: 13px; color: var(--tomato-color, #c9d1d9); }
.nq-val { color: #00d0b6; font-weight: 600; min-width: 65px; text-align: right; }
.nq-seg { display: grid; grid-template-columns: repeat(30, 1fr); gap: 3px; height: 10px; margin-bottom: 8px; }
.nq-seg-lg { display: grid; grid-template-columns: repeat(30, 1fr); gap: 3px; height: 13px; margin-bottom: 8px; }
.nq-stats3 { display: flex; justify-content: space-between; border-top: 1px solid rgba(128,128,128,0.25); padding-top: 10px; margin-top: 8px; }
.nq-stat-box b { font-size: 17px; color: var(--tomato-color, #f0f6fc); }
.nq-stat-box span { font-size: 11px; color: #8b949e; }
.nq-target-link { font-weight: 600; color: var(--tomato-color, #f0f6fc); cursor: pointer; border-bottom: 1px dashed #00d0b6; display: inline-block; padding-bottom: 2px; }
.nq-target-link:hover { color: #00d0b6; }
</style>
<script type="text/javascript">
//<% nvram("http_id,nq_ping_target,nq_dns_target"); %>
</script>
<script type="text/javascript" src="nq_fix.js"></script>
</head>
<body onload="init()">
<form id="t_fom" method="post" action="tomato.cgi">
<table id="container" cellspacing="0">
<tr><td colspan="2" id="header">
  <div class="title"><a href="javascript:location.reload()" title="Refresh current page">Tomato64</a></div>
  <div class="version">Version <% version(); %> on <% nv("t_model_name"); %><span class="blinking bl2"><script><% anonupdate(); %> anon_update()</script>&nbsp;</span></div>
</td></tr>
<tr id="body"><td id="navi"><script type="text/javascript">navi()</script></td>
<td id="content">
<div id="ident"><% ident(); %></div>

<div class="nq-card" style="margin-bottom:16px; flex-direction:row; align-items:center; flex-wrap:wrap; gap:16px;">
  <div>
    <div class="nq-sub">Network Quality Score</div>
    <div><span id="nq-score" class="nq-big">--</span><span id="nq-label" class="nq-badge">Measuring...</span></div>
  </div>
  <div style="display:flex; gap:32px;">
    <div>
      <div class="nq-sub">Internet Reachability Target</div>
      <div id="nq-target-ping" class="nq-target-link" onclick="openTargetModal()" title="Click to change target">1.1.1.1</div>
    </div>
    <div>
      <div class="nq-sub">DNS Resolution Target</div>
      <div id="nq-target-dns" class="nq-target-link" onclick="openTargetModal()" title="Click to change target">google.com</div>
    </div>
  </div>
</div>

<div class="nq-grid-3">
  <div class="nq-card">
    <div>
      <div id="nq-resp" class="nq-big">--</div>
      <div class="nq-sub">Response Score</div>
      <div style="margin-top:12px;">
        <div class="nq-row"><span>WAN Gateway</span><span id="nq-gw" class="nq-val">-- ms</span></div>
        <div id="nq-seg-gw" class="nq-seg"></div>
        <div class="nq-row"><span>Internet Latency</span><span id="nq-inet" class="nq-val">-- ms</span></div>
        <div id="nq-seg-inet" class="nq-seg"></div>
        <div class="nq-row"><span>DNS Lookup</span><span id="nq-dns" class="nq-val">-- ms</span></div>
        <div id="nq-seg-dns" class="nq-seg"></div>
      </div>
    </div>
    <div class="nq-stats3">
      <div class="nq-stat-box"><div class="nq-sub">Typical</div><b id="nq-typ">--</b> <span>ms</span></div>
      <div class="nq-stat-box"><div class="nq-sub">Worst</div><b id="nq-wst">--</b> <span>ms</span></div>
      <div class="nq-stat-box"><div class="nq-sub">Jitter</div><b id="nq-jit">--</b> <span>ms</span></div>
    </div>
  </div>

  <div class="nq-card">
    <div>
      <div id="nq-rel" class="nq-big">--</div>
      <div class="nq-sub">Reliable Score</div>
      <div style="margin-top:18px;">
        <div class="nq-row"><span>Status</span><span id="nq-status" class="nq-val">Checking...</span></div>
        <div id="nq-seg-status" class="nq-seg-lg"></div>
      </div>
      <div style="margin-top:18px;">
        <div class="nq-row"><span>Packet Loss</span><span id="nq-loss" class="nq-val">0% Loss</span></div>
        <div id="nq-seg-loss" class="nq-seg-lg"></div>
      </div>
    </div>
    <div style="display:flex; justify-content:space-between; font-size:11px; color:#8b949e; margin-top:18px;">
      <span>History (30 samples)</span>
      <span>Now</span>
    </div>
  </div>

  <div class="nq-card">
    <div>
      <div id="nq-rate-tot" class="nq-big">0.00</div>
      <div class="nq-sub">Rate Total (KB/s)</div>
      <div class="nq-row" style="margin-top:18px;"><span>Download</span><span id="nq-dl" class="nq-val">0.00 KB/s</span></div>
      <div class="nq-row" style="margin-top:18px;"><span>Upload</span><span id="nq-ul" class="nq-val" style="color:#38bdf8;">0.00 KB/s</span></div>
    </div>
    <canvas id="rate-chart" style="width:100%; height:68px; margin-top:14px; background:var(--tomato-background, #0d1117); border:1px solid rgba(128,128,128,0.25); border-radius:8px; display:block;"></canvas>
  </div>
</div>

<div class="nq-card">
  <div style="display:flex; justify-content:space-between; align-items:center; margin-bottom:16px;">
    <span style="font-weight:700; font-size:15px; color:var(--tomato-color, #f0f6fc);">Speedtest <span style="background:#f59e0b; color:#090c10; font-size:10px; padding:2px 6px; border-radius:4px; margin-left:6px; font-weight:800;">LIVE</span></span>
    <span style="font-size:11px; color:#8b949e;">Powered by Ookla Speedtest CLI</span>
  </div>
  <div style="display:grid; grid-template-columns:1fr 1fr; gap:16px; margin-bottom:16px;">
    <div class="nq-inner">
      <div class="nq-sub">DOWNLOAD</div>
      <div id="st-dl" style="font-size:42px;font-weight:700;color:#fff;position:relative;z-index:2;">---</div><canvas id="dl-wave" style="position:absolute;bottom:0;left:0;width:100%;height:55px;pointer-events:none;opacity:0.85;"></canvas>
      <div style="font-size:12px; color:#8b949e;">Mbps</div>
    </div>
    <div class="nq-inner">
      <div class="nq-sub">UPLOAD</div>
      <div id="st-ul" style="font-size:42px;font-weight:700;color:#fff;position:relative;z-index:2;">---</div><canvas id="ul-wave" style="position:absolute;bottom:0;left:0;width:100%;height:55px;pointer-events:none;opacity:0.85;"></canvas>
      <div style="font-size:12px; color:#8b949e;">Mbps</div>
    </div>
  </div>
  <div style="display:flex; justify-content:space-between; align-items:center;">
    <div style="font-size:12px; color:#8b949e;">Ping: <b id="st-ping" style="color:var(--tomato-color, #f0f6fc);">-- ms</b> &nbsp;&bull;&nbsp; <span id="st-state">Ready</span></div>
    <button type="button" id="st-btn" onclick="runSpeedtest()">&#9654; Run Speedtest</button>
  </div>
</div>

</td></tr>
<tr><td id="footer" colspan="2">&nbsp;</td></tr>
</table>
</form>

<div id="nq-modal" style="display:none; position:fixed; top:0; left:0; width:100%; height:100%; background:rgba(0,0,0,0.75); z-index:9999; align-items:center; justify-content:center;">
  <div style="background:var(--tomato-panel-background, #161b22); border:1px solid rgba(128,128,128,0.35); border-radius:12px; padding:22px 24px; width:360px; max-width:90%; box-shadow:0 12px 32px rgba(0,0,0,0.65); color:var(--tomato-color, #f0f6fc);">
    <div style="font-size:16px; font-weight:700; margin-bottom:16px;">Edit Monitoring Targets</div>
    <div style="margin-bottom:14px;">
      <label style="display:block; font-size:11px; color:#8b949e; text-transform:uppercase; margin-bottom:6px;">Internet Reachability Target (IP / Host)</label>
      <input type="text" id="inp-ping-target" value="1.1.1.1" style="width:100%; box-sizing:border-box; padding:8px 10px; border-radius:6px;">
    </div>
    <div style="margin-bottom:20px;">
      <label style="display:block; font-size:11px; color:#8b949e; text-transform:uppercase; margin-bottom:6px;">DNS Resolution Target (Domain)</label>
      <input type="text" id="inp-dns-target" value="google.com" style="width:100%; box-sizing:border-box; padding:8px 10px; border-radius:6px;">
    </div>
    <div style="display:flex; justify-content:flex-end; gap:10px;">
      <button type="button" onclick="closeTargetModal()" style="background:#21262d !important; color:#e6edf3 !important; border:1px solid #30363d !important;">Cancel</button>
      <button type="button" onclick="saveTargets()">Save &amp; Apply</button>
    </div>
  </div>
</div>

</body>
</html>
<!-- NQ_VISUAL_BOOST -->
<style>
  #st-dl, #st-ul { font-size: 38px !important; font-weight: 700 !important; color: #fff !important; position: relative !important; z-index: 2 !important; line-height: 1.15 !important; }
  #st-btn { background: linear-gradient(135deg, #4f46e5 0%, #3b82f6 100%) !important; border: none !important; border-radius: 8px !important; }
</style>
<script>
(function(){
  var liveIv = null;
  function mkCanvas(id, cid) {
    var el = document.getElementById(id);
    if (!el || !el.parentElement) return;
    var box = el.parentElement;
    box.style.position = 'relative'; box.style.overflow = 'hidden';
    if (!document.getElementById(cid)) {
      var c = document.createElement('canvas'); c.id = cid;
      c.style.cssText = 'position:absolute;bottom:0;left:0;width:100%;height:78%;pointer-events:none;z-index:1;';
      box.appendChild(c);
    }
  }
  function plot(cid, arr, stroke, fill) {
    var c = document.getElementById(cid); if (!c || !c.getContext) return;
    var w = c.width = (c.parentElement ? c.parentElement.offsetWidth : 340) || 340;
    var h = c.height = 85;
    var ctx = c.getContext('2d'); ctx.clearRect(0, 0, w, h);
    if (!arr || arr.length < 2) return;
    var max = Math.max.apply(null, arr); if (max < 50) max = 50;
    var pts = arr.map(function(v, i) {
      return { x: (i / (arr.length - 1)) * w, y: h - 4 - ((v / max) * (h - 16)) };
    });
    var g = ctx.createLinearGradient(0, 0, 0, h);
    g.addColorStop(0, fill); g.addColorStop(1, 'rgba(15,23,42,0)');
    ctx.beginPath(); ctx.moveTo(0, h); ctx.lineTo(pts[0].x, pts[0].y);
    for (var i = 0; i < pts.length - 1; i++) {
      var xc = (pts[i].x + pts[i+1].x)/2, yc = (pts[i].y + pts[i+1].y)/2;
      ctx.quadraticCurveTo(pts[i].x, pts[i].y, xc, yc);
    }
    ctx.lineTo(pts[pts.length-1].x, pts[pts.length-1].y); ctx.lineTo(w, h); ctx.closePath();
    ctx.fillStyle = g; ctx.fill();
    ctx.beginPath(); ctx.moveTo(pts[0].x, pts[0].y);
    for (var i = 0; i < pts.length - 1; i++) {
      var xc = (pts[i].x + pts[i+1].x)/2, yc = (pts[i].y + pts[i+1].y)/2;
      ctx.quadraticCurveTo(pts[i].x, pts[i].y, xc, yc);
    }
    ctx.lineTo(pts[pts.length-1].x, pts[pts.length-1].y);
    ctx.strokeStyle = stroke; ctx.lineWidth = 2.2; ctx.stroke();
  }
  function showRes(st, cv) {
    if (!st || !st.download) return;
    var p = Math.round(st.ping.latency);
    var lp = (st.download.latency && st.download.latency.iqm) ? st.download.latency.iqm : p;
    var gr = (lp - p) < 15 ? 'A+' : ((lp - p) < 30 ? 'A' : 'B');
    document.getElementById('st-ping').innerHTML = p + ' ms';
    document.getElementById('st-dl').innerHTML = ((st.download.bandwidth * 8)/1000000).toFixed(1);
    document.getElementById('st-ul').innerHTML = ((st.upload.bandwidth * 8)/1000000).toFixed(1);
    document.getElementById('st-state').innerHTML = 'Bufferbloat <b style="color:#00d0b6;">' + gr + '</b> • ' + st.server.name;
    if (cv) {
      plot('gl-cv-dl', cv.dl, '#3b82f6', 'rgba(59,130,246,0.32)');
      plot('gl-cv-ul', cv.ul, '#00d0b6', 'rgba(0,208,182,0.28)');
    }
  }
  window.addEventListener('load', function() {
    setTimeout(function() {
      mkCanvas('st-dl', 'gl-cv-dl'); mkCanvas('st-ul', 'gl-cv-ul');
      var s = document.createElement('script'); s.src = 'nq_st.js?_=' + Date.now();
      s.onload = function() { if (window.NQ_ST) showRes(window.NQ_ST, window.NQ_ST_CURVE); };
      document.head.appendChild(s);
      var btn = document.getElementById('st-btn');
      if (btn) btn.addEventListener('click', function() {
        plot('gl-cv-dl', [], '', ''); plot('gl-cv-ul', [], '', '');
        if (liveIv) clearInterval(liveIv);
        liveIv = setInterval(function() {
          var o = document.getElementById('d-live'); if (o) o.remove();
          var ls = document.createElement('script'); ls.id = 'd-live'; ls.src = 'nq_live.js?_=' + Date.now();
          ls.onload = function() {
            if (!window.NQ_LIVE) return;
            if (window.NQ_LIVE.dl && window.NQ_LIVE.dl.length > 1) {
              plot('gl-cv-dl', window.NQ_LIVE.dl, '#3b82f6', 'rgba(59,130,246,0.35)');
              var v = window.NQ_LIVE.dl[window.NQ_LIVE.dl.length - 1];
              if (v > 0) document.getElementById('st-dl').innerHTML = v.toFixed(1);
            }
            if (window.NQ_LIVE.ul && window.NQ_LIVE.ul.length > 1) {
              plot('gl-cv-ul', window.NQ_LIVE.ul, '#00d0b6', 'rgba(0,208,182,0.30)');
              var u = window.NQ_LIVE.ul[window.NQ_LIVE.ul.length - 1];
              if (u > 0) document.getElementById('st-ul').innerHTML = u.toFixed(1);
            }
          };
          document.head.appendChild(ls);
          if (window.NQ_ST && window.NQ_ST.download) {
            clearInterval(liveIv); showRes(window.NQ_ST, window.NQ_ST_CURVE);
          }
        }, 350);
      });
    }, 300);
  });
})();
</script>
<!-- END_NQ_VISUAL_BOOST -->
<script>
(function(){
  function bindTargetEdit(elId, varName, label) {
    var el = document.getElementById(elId);
    if (!el) return;
    el.style.cursor = 'pointer';
    el.title = 'Click to change ' + label;
    el.onclick = function() {
      var cur = el.innerText.trim();
      var val = prompt('Enter new ' + label + ':', cur);
      if (val && val.trim() !== '' && val.trim() !== cur) {
        val = val.trim().replace(/[^a-zA-Z0-9.-]/g, '');
        el.innerText = val;
        var pVal = document.getElementById('nq-target-ping').innerText.trim();
        var dVal = document.getElementById('nq-target-dns').innerText.trim();
        var cmd = 'printf "P_TARGET=\\"%s\\"\\nD_TARGET=\\"%s\\"\\n" "' + pVal + '" "' + dVal + '" > /www/nq_targets.conf && [ -d /opt/www ] && cp -f /www/nq_targets.conf /opt/www/ && nvram set nq_ping_target="' + pVal + '" && nvram set nq_dns_target="' + dVal + '" && nvram commit';
        var xhr = new XMLHttpRequest();
        xhr.open('POST', 'shell.cgi', true);
        xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
        xhr.send('action=execute&command=' + encodeURIComponent(cmd) + '&_http_id=' + escapeCGI(nvram.http_id));
      }
    };
  }
  window.addEventListener('load', function() {
    setTimeout(function() {
      bindTargetEdit('nq-target-ping', 'P_TARGET', 'Internet Reachability Target (IP/Host)');
      bindTargetEdit('nq-target-dns', 'D_TARGET', 'DNS Resolution Target (Domain)');
    }, 400);
  });
})();
</script>
<!-- NQ_TOOLTIP_BOOST -->
<div id="nq-tip" style="position:fixed;display:none;background:rgba(15,23,42,0.95);color:#f8fafc;border:1px solid #00d0b6;padding:6px 10px;border-radius:6px;font-size:12px;font-weight:600;pointer-events:none;z-index:9999;box-shadow:0 4px 12px rgba(0,0,0,0.5);"></div>
<script>
(function(){
  var tip = document.getElementById('nq-tip');
  document.addEventListener('mousemove', function(e) {
    var t = e.target;
    if (t && t.parentElement && t.parentElement.id && t.parentElement.id.indexOf('nq-seg-') === 0) {
      var txt = t.getAttribute('data-tip') || t.getAttribute('title');
      if (txt) {
        if (t.getAttribute('title')) { t.setAttribute('data-tip', txt); t.removeAttribute('title'); }
        tip.innerHTML = txt;
        tip.style.display = 'block';
        tip.style.left = (e.clientX + 12) + 'px';
        tip.style.top = (e.clientY - 32) + 'px';
        return;
      }
    }
    tip.style.display = 'none';
  });
})();
</script>
<!-- END_NQ_TOOLTIP_BOOST -->

<!-- NQ_AI2027_UPGRADE -->
<style>
  .nq-card {
    border: 1px solid rgba(0, 210, 255, 0.22) !important;
    box-shadow: 0 4px 20px rgba(0, 0, 0, 0.35) !important;
    transition: border-color 0.2s ease, box-shadow 0.2s ease !important;
  }
  .nq-card:hover {
    border-color: rgba(0, 210, 255, 0.45) !important;
    box-shadow: 0 6px 24px rgba(0, 210, 255, 0.08) !important;
  }
  .nq-inner {
    border: 1px solid rgba(0, 210, 255, 0.2) !important;
  }
  #st-btn {
    background: linear-gradient(135deg, #00d2ff 0%, #0ea5e9 100%) !important;
    color: #06090f !important;
    font-weight: 800 !important;
    letter-spacing: 0.3px !important;
    box-shadow: 0 0 16px rgba(0, 210, 255, 0.35) !important;
    transition: all 0.2s ease !important;
  }
  #st-btn:hover {
    background: linear-gradient(135deg, #38bdf8 0%, #00f0ff 100%) !important;
    box-shadow: 0 0 22px rgba(0, 210, 255, 0.6) !important;
    transform: translateY(-1px) !important;
  }
  .nq-meta-bar {
    display: flex; flex-wrap: wrap; gap: 24px; align-items: center;
    padding-top: 10px; margin-top: 10px;
    border-top: 1px solid rgba(0, 210, 255, 0.15);
    font-size: 12px; color: #94a3b8;
  }
  .nq-meta-bar b { color: #e2e8f0; }
  .nq-hist-wrap {
    margin-top: 14px; padding-top: 12px;
    border-top: 1px solid rgba(0, 210, 255, 0.15);
  }
  .nq-hist-title {
    font-size: 11px; text-transform: uppercase; letter-spacing: 0.6px;
    color: #00d2ff; font-weight: 700; margin-bottom: 8px;
  }
  .nq-hist-row {
    display: grid; grid-template-columns: 1.4fr 1fr 1fr 0.8fr 0.8fr;
    gap: 8px; padding: 6px 10px; border-radius: 6px;
    background: rgba(10, 13, 20, 0.65); margin-bottom: 5px;
    font-size: 12px; color: #cbd5e1; align-items: center;
  }
  .nq-hist-row.hdr {
    background: transparent; color: #64748b; font-size: 10px;
    text-transform: uppercase; font-weight: 700; padding: 2px 10px;
  }
</style>

<script>
(function(){
  var lastSavedTs = '';

  function enhanceUI() {
    var st = window.NQ_ST;
    if (!st || !st.download) return;

    // 1. Adaugă ISP & Server Ookla în cardul de sus
    var topCard = document.querySelector('#content > .nq-card');
    if (topCard && !document.getElementById('nq-isp-box')) {
      var wrap = topCard.children[1];
      if (wrap) {
        var ispName = (st.isp || 'Detected ISP');
        var srvName = (st.server && st.server.name) ? (st.server.name + (st.server.location ? ' (' + st.server.location + ')' : '')) : 'Auto';
        var div1 = document.createElement('div');
        div1.id = 'nq-isp-box';
        div1.innerHTML = '<div class="nq-sub">ISP / Provider</div><div style="font-weight:600;color:#00d2ff;">' + ispName + '</div>';
        var div2 = document.createElement('div');
        div2.id = 'nq-srv-box';
        div2.innerHTML = '<div class="nq-sub">Speedtest Server</div><div style="font-weight:600;color:#e2e8f0;">' + srvName + '</div>';
        wrap.appendChild(div1);
        wrap.appendChild(div2);
      }
    }

    // 2. Adaugă detalii Loaded Ping (Bufferbloat) & Jitter sub Speedtest
    var stCard = document.getElementById('st-btn');
    stCard = stCard ? stCard.closest('.nq-card') : null;
    if (stCard) {
      var dlLoaded = (st.download.latency && st.download.latency.iqm) ? Math.round(st.download.latency.iqm) + ' ms' : '--';
      var ulLoaded = (st.upload.latency && st.upload.latency.iqm) ? Math.round(st.upload.latency.iqm) + ' ms' : '--';
      var jit = (st.ping && st.ping.jitter) ? st.ping.jitter.toFixed(1) + ' ms' : '--';
      var ts = st.timestamp ? new Date(st.timestamp).toLocaleString() : new Date().toLocaleTimeString();

      var meta = document.getElementById('nq-st-meta');
      if (!meta) {
        meta = document.createElement('div');
        meta.id = 'nq-st-meta';
        meta.className = 'nq-meta-bar';
        stCard.appendChild(meta);
      }
      meta.innerHTML =
        '<span>Download Loaded Ping: <b style="color:#00d2ff;">' + dlLoaded + '</b></span>' +
        '<span>Upload Loaded Ping: <b style="color:#00d0b6;">' + ulLoaded + '</b></span>' +
        '<span>Ping Jitter: <b>' + jit + '</b></span>' +
        '<span style="margin-left:auto;">Last test: <b>' + ts + '</b></span>';

      // 3. Salvează și afișează istoricul ultimelor 5 teste în localStorage
      var key = st.timestamp || (st.download.bandwidth + '_' + st.upload.bandwidth);
      if (key !== lastSavedTs) {
        lastSavedTs = key;
        var hist = [];
        try { hist = JSON.parse(localStorage.getItem('nq_st_hist') || '[]'); } catch(e){}
        if (!hist.some(function(x){ return x.k === key; })) {
          var p = Math.round(st.ping.latency);
          var lp = (st.download.latency && st.download.latency.iqm) ? st.download.latency.iqm : p;
          var gr = (lp - p) < 15 ? 'A+' : ((lp - p) < 30 ? 'A' : 'B');
          hist.unshift({
            k: key,
            t: ts,
            dl: ((st.download.bandwidth * 8) / 1000000).toFixed(1) + ' Mbps',
            ul: ((st.upload.bandwidth * 8) / 1000000).toFixed(1) + ' Mbps',
            pg: p + ' ms',
            gr: gr
          });
          hist = hist.slice(0, 5);
          try { localStorage.setItem('nq_st_hist', JSON.stringify(hist)); } catch(e){}
        }
        renderHist(stCard, hist);
      }
    }
  }

  function renderHist(stCard, hist) {
    if (!hist || !hist.length) return;
    var box = document.getElementById('nq-hist-box');
    if (!box) {
      box = document.createElement('div');
      box.id = 'nq-hist-box';
      box.className = 'nq-hist-wrap';
      stCard.appendChild(box);
    }
    var html = '<div class="nq-hist-title">Recent Speedtest History (Last 5 Runs)</div>' +
      '<div class="nq-hist-row hdr"><span>Date / Time</span><span>Download</span><span>Upload</span><span>Idle Ping</span><span>Bufferbloat</span></div>';
    hist.forEach(function(r){
      html += '<div class="nq-hist-row">' +
        '<span>' + r.t + '</span>' +
        '<b style="color:#00d2ff;">' + r.dl + '</b>' +
        '<b style="color:#00d0b6;">' + r.ul + '</b>' +
        '<span>' + r.pg + '</span>' +
        '<b style="color:#10b981;">' + r.gr + '</b>' +
      '</div>';
    });
    box.innerHTML = html;
  }

  window.addEventListener('load', function(){
    setTimeout(enhanceUI, 700);
    setInterval(enhanceUI, 2500);
  });
})();
</script>
<!-- END_NQ_AI2027_UPGRADE -->
<!-- NQ_SERVER_SELECTOR -->
<script type="text/javascript" src="nq_servers_local.js"></script>
<script type="text/javascript" src="nq_srv_ui.js"></script>
<script type="text/javascript" src="nq_hist_ui.js"></script>
<div id="nq-srv-modal" style="display:none;position:fixed;top:0;left:0;width:100%;height:100%;background:rgba(0,0,0,0.8);z-index:9999;align-items:center;justify-content:center;">
  <div style="background:#0f141d;border:1px solid #00d2ff;border-radius:12px;padding:20px 22px;width:490px;max-width:94%;box-shadow:0 12px 40px rgba(0,210,255,0.22);color:#f0f6fc;">
    <div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:8px;">
      <span id="nq-srv-modal-title" style="font-size:16px;font-weight:700;color:#00d2ff;">Select Ookla Speedtest Server</span>
      <button type="button" onclick="resetLocalServers()" style="padding:4px 10px !important;font-size:11px !important;">&#8635; Local List</button>
    </div>
    <div style="display:flex;gap:6px;margin-bottom:10px;">
      <input type="text" id="nq-srv-filter" oninput="filterOoklaServers()" onkeydown="if(event.key==='Enter'){event.preventDefault();searchGlobalOokla();}" placeholder="Search any city or ISP worldwide (e.g. Frankfurt, London, Tokyo, Digi)..." style="flex:1;box-sizing:border-box;padding:8px 10px;border-radius:6px;background:#080b10;color:#f8fafc;border:1px solid #00d2ff;">
      <button type="button" id="nq-srv-gbtn" onclick="searchGlobalOokla()" style="padding:7px 12px !important;font-size:12px !important;">Search</button>
    </div>
    <div id="nq-srv-presets" style="display:flex;flex-direction:column;gap:5px;max-height:270px;overflow-y:auto;padding-right:4px;margin-bottom:12px;"></div>
    <div style="margin-bottom:14px;">
      <label style="display:block;font-size:10px;color:#94a3b8;text-transform:uppercase;margin-bottom:4px;">Or Enter Any Custom Ookla Server ID (empty = Auto)</label>
      <input type="text" id="inp-st-server" placeholder="e.g. 45319" style="width:100%;box-sizing:border-box;padding:7px 10px;border-radius:6px;background:#080b10;color:#f8fafc;border:1px solid #1e293b;">
    </div>
    <div style="display:flex;justify-content:flex-end;gap:10px;">
      <button type="button" onclick="document.getElementById('nq-srv-modal').style.display='none'" style="background:#1e293b !important;color:#e2e8f0 !important;border:1px solid #334155 !important;">Cancel</button>
      <button type="button" onclick="saveOoklaServer()">Save Server</button>
    </div>
  </div>
</div>
<!-- END_NQ_SERVER_SELECTOR -->
