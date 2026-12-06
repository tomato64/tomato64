var lastRx = 0, lastTx = 0, lastTime = 0;
function loadHist(key, len, defVal) {
  try {
    var saved = JSON.parse(localStorage.getItem(key));
    if (Array.isArray(saved) && saved.length === len) return saved;
  } catch (e) {}
  return new Array(len).fill(defVal);
}
var histDl  = loadHist('nq_hist_dl', 24, 0);
var histUl  = loadHist('nq_hist_ul', 24, 0);
var segGw   = loadHist('nq_seg_gw', 30, null);
var segInet = loadHist('nq_seg_inet', 30, null);
var segDns  = loadHist('nq_seg_dns', 30, null);
var segSt   = loadHist('nq_seg_st', 30, null);
var segLs   = loadHist('nq_seg_ls', 30, null);

function saveAllHist() {
  try {
    localStorage.setItem('nq_hist_dl', JSON.stringify(histDl));
    localStorage.setItem('nq_hist_ul', JSON.stringify(histUl));
    localStorage.setItem('nq_seg_gw', JSON.stringify(segGw));
    localStorage.setItem('nq_seg_inet', JSON.stringify(segInet));
    localStorage.setItem('nq_seg_dns', JSON.stringify(segDns));
    localStorage.setItem('nq_seg_st', JSON.stringify(segSt));
    localStorage.setItem('nq_seg_ls', JSON.stringify(segLs));
  } catch (e) {}
}

function drawSegs(id, arr) {
  var el = E(id); if (!el) return;
  var h = '';
  for (var i = 0; i < 30; i++) {
    var item = arr[i];
    var c = 'rgba(138,148,158,0.22)';
    var tip = 'No sample yet';
    if (item && typeof item === 'object') {
      c = item.s === 2 ? '#f59e0b' : '#00d0b6';
      tip = item.t + ' - ' + item.v;
    }
    h += '<div style="background:' + c + ';border-radius:2px;height:100%;" title="' + tip + '"></div>';
  }
  el.innerHTML = h;
}

function drawSmoothLine(ctx, pts, col, fill, w, h) {
  if (pts.length < 2) return;
  ctx.beginPath(); ctx.moveTo(pts[0].x, pts[0].y);
  for (var i = 0; i < pts.length - 1; i++) {
    var xc = (pts[i].x + pts[i + 1].x) / 2, yc = (pts[i].y + pts[i + 1].y) / 2;
    ctx.quadraticCurveTo(pts[i].x, pts[i].y, xc, yc);
  }
  ctx.lineTo(pts[pts.length - 1].x, pts[pts.length - 1].y);
  ctx.strokeStyle = col; ctx.lineWidth = 2.2; ctx.stroke();
  if (fill) { ctx.lineTo(w, h); ctx.lineTo(0, h); ctx.closePath(); ctx.fillStyle = fill; ctx.fill(); }
}

function drawRate() {
  var c = E('rate-chart'); if (!c || !c.getContext) return;
  var w = c.width = c.offsetWidth || 280, h = c.height = 68;
  var ctx = c.getContext('2d'); ctx.clearRect(0, 0, w, h);
  var m = Math.max.apply(null, histDl.concat(histUl)); if (m < 10) m = 10;
  function toPts(a) {
    return a.map(function(v, i) { return { x: i * (w / (a.length - 1)), y: h - 6 - ((v / m) * (h - 14)) }; });
  }
  drawSmoothLine(ctx, toPts(histDl), '#00d0b6', 'rgba(0,208,182,0.12)', w, h);
  drawSmoothLine(ctx, toPts(histUl), '#38bdf8', 'rgba(56,189,248,0.08)', w, h);
}

function renderNQ(d) {
  if (!d) return;
  var now = Date.now(), ts = new Date().toTimeString().slice(0, 8);
  if (d.ping_target && E('nq-target-ping')) E('nq-target-ping').innerHTML = d.ping_target;
  if (d.dns_target && E('nq-target-dns')) E('nq-target-dns').innerHTML = d.dns_target;
  E('nq-score').innerHTML = d.score;
  E('nq-label').innerHTML = d.score >= 90 ? 'Rock Solid' : (d.score >= 70 ? 'Good' : 'Poor');
  E('nq-label').style.color = d.score >= 70 ? '#00d0b6' : '#f59e0b';
  E('nq-resp').innerHTML = d.resp_score;
  E('nq-gw').innerHTML = d.gw_ms + ' ms';
  E('nq-inet').innerHTML = d.inet_ms + ' ms';
  E('nq-dns').innerHTML = d.dns_ms + ' ms';
  E('nq-typ').innerHTML = d.typical;
  E('nq-wst').innerHTML = d.worst;
  E('nq-jit').innerHTML = d.jitter;
  E('nq-rel').innerHTML = d.rel_score;
  E('nq-status').innerHTML = d.loss < 20 ? 'Responsive' : 'Unstable';
  E('nq-loss').innerHTML = d.loss + '% Loss';

  segGw.push({ s: d.gw_ms > 15 ? 2 : 1, t: ts, v: d.gw_ms + ' ms' }); segGw.shift();
  segInet.push({ s: (d.inet_ms > 35 || d.jitter > 15) ? 2 : 1, t: ts, v: d.inet_ms + ' ms' }); segInet.shift();
  segDns.push({ s: d.dns_ms > 30 ? 2 : 1, t: ts, v: d.dns_ms + ' ms' }); segDns.shift();
  segSt.push({ s: (d.loss >= 20 || d.inet_ms > 60) ? 2 : 1, t: ts, v: d.loss < 20 ? 'Responsive' : 'Unstable' }); segSt.shift();
  segLs.push({ s: d.loss > 0 ? 2 : 1, t: ts, v: d.loss + '% Loss' }); segLs.shift();

  drawSegs('nq-seg-gw', segGw); drawSegs('nq-seg-inet', segInet); drawSegs('nq-seg-dns', segDns);
  drawSegs('nq-seg-status', segSt); drawSegs('nq-seg-loss', segLs);

  if (lastTime > 0 && d.rx >= lastRx) {
    var dt = (now - lastTime) / 1000;
    if (dt > 0) {
      var dl = parseFloat(((d.rx - lastRx) / 1024 / dt).toFixed(2));
      var ul = parseFloat(((d.tx - lastTx) / 1024 / dt).toFixed(2));
      E('nq-rate-tot').innerHTML = (dl + ul).toFixed(2);
      E('nq-dl').innerHTML = dl.toFixed(2) + ' KB/s';
      E('nq-ul').innerHTML = ul.toFixed(2) + ' KB/s';
      histDl.push(dl); histDl.shift(); histUl.push(ul); histUl.shift();
    }
  }
  lastRx = d.rx; lastTx = d.tx; lastTime = now;
  saveAllHist(); drawRate();
}

function updateNQ() {
  var old = E('dyn-js'); if (old) old.remove();
  var s = document.createElement('script'); s.id = 'dyn-js';
  s.src = 'nq_data.js?_=' + Date.now();
  s.onload = function() { renderNQ(window.NQ_DATA); };
  document.head.appendChild(s);
  setTimeout(updateNQ, 1500);
}

function runSpeedtest() {
  var btn = E('st-btn'); btn.disabled = true;
  E('st-dl').innerHTML = '...'; E('st-ul').innerHTML = '...';
  E('st-state').innerHTML = 'Running Native Ookla Speedtest...';
  window.NQ_ST = null;
  var xhr = new XMLHttpRequest();
  xhr.open('POST', 'shell.cgi', true);
  xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
  xhr.send('action=execute&command=' + encodeURIComponent('touch /tmp/run_ookla') + '&_http_id=' + escapeCGI(nvram.http_id));
  var polls = 0;
  var iv = setInterval(function() {
    polls++;
    var old = E('dyn-st'); if (old) old.remove();
    var s = document.createElement('script'); s.id = 'dyn-st';
    s.src = 'nq_st.js?_=' + Date.now();
    s.onload = function() {
      var d = window.NQ_ST;
      if (d && d.download && d.upload) {
        clearInterval(iv); btn.disabled = false;
      } else if ((d && (d.status === 'error' || d.status === 'limit')) || polls > 35) {
        clearInterval(iv);
        E('st-state').innerHTML = (d && d.status === 'limit') ? 'Ookla Rate Limit (Wait 1h)' : 'Error / Timeout';
        btn.disabled = false;
      }
    };
    document.head.appendChild(s);
  }, 1500);
}

function init() {
  if (typeof nvram !== 'undefined') {
    if (nvram.nq_ping_target && E('nq-target-ping')) E('nq-target-ping').innerHTML = nvram.nq_ping_target;
    if (nvram.nq_dns_target && E('nq-target-dns')) E('nq-target-dns').innerHTML = nvram.nq_dns_target;
  }
  drawSegs('nq-seg-gw', segGw); drawSegs('nq-seg-inet', segInet); drawSegs('nq-seg-dns', segDns);
  drawSegs('nq-seg-status', segSt); drawSegs('nq-seg-loss', segLs);
  drawRate(); updateNQ();
}
