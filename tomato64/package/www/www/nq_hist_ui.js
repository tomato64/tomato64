(function(){
  function getDel() {
    try { return JSON.parse(localStorage.getItem('nq_st_del') || '[]'); } catch(e) { return []; }
  }
  function addDel(k) {
    var d = getDel();
    if (k && d.indexOf(k) === -1) { d.push(k); localStorage.setItem('nq_st_del', JSON.stringify(d)); }
  }

  window.delNqHistItem = function(idx) {
    var hist = [];
    try { hist = JSON.parse(localStorage.getItem('nq_st_hist') || '[]'); } catch(e){}
    if (hist[idx]) {
      addDel(hist[idx].k);
      hist.splice(idx, 1);
      localStorage.setItem('nq_st_hist', JSON.stringify(hist));
    }
    if (idx === 0) {
      var cmd = 'echo "window.NQ_ST=null;window.NQ_ST_CURVE=null;" > /www/nq_st.js && [ -d /opt/www ] && cp -f /www/nq_st.js /opt/www/';
      var xhr = new XMLHttpRequest();
      xhr.open('POST', 'shell.cgi', true);
      xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
      xhr.send('action=execute&command=' + encodeURIComponent(cmd) + '&_http_id=' + escapeCGI(nvram.http_id));
    }
    window.renderNqHistTable();
  };

  window.clearAllNqHist = function() {
    var hist = [];
    try { hist = JSON.parse(localStorage.getItem('nq_st_hist') || '[]'); } catch(e){}
    hist.forEach(function(h){ addDel(h.k); });
    localStorage.setItem('nq_st_hist', '[]');
    var cmd = 'echo "window.NQ_ST=null;window.NQ_ST_CURVE=null;" > /www/nq_st.js && [ -d /opt/www ] && cp -f /www/nq_st.js /opt/www/';
    var xhr = new XMLHttpRequest();
    xhr.open('POST', 'shell.cgi', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.send('action=execute&command=' + encodeURIComponent(cmd) + '&_http_id=' + escapeCGI(nvram.http_id));
    window.renderNqHistTable();
  };

  window.renderNqHistTable = function() {
    var box = document.getElementById('nq-hist-box');
    if (!box) return;
    var del = getDel();
    var hist = [];
    try { hist = JSON.parse(localStorage.getItem('nq_st_hist') || '[]'); } catch(e){}
    hist = hist.filter(function(x){ return del.indexOf(x.k) === -1; });
    try { localStorage.setItem('nq_st_hist', JSON.stringify(hist)); } catch(e){}

    if (!hist.length) {
      box.innerHTML = '<div style="display:flex;justify-content:space-between;align-items:center;"><span class="nq-hist-title" style="margin:0;">Recent Speedtest History</span><span style="font-size:11px;color:#64748b;">No saved runs</span></div>';
      return;
    }

    var cols = 'grid-template-columns: 1.4fr 1fr 1fr 0.8fr 0.8fr 32px;';
    var html = '<div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:8px;">' +
      '<span class="nq-hist-title" style="margin:0;">Recent Speedtest History (Last 5 Runs)</span>' +
      '<span onclick="clearAllNqHist()" title="Delete all history" style="cursor:pointer;font-size:11px;color:#ef4444;font-weight:600;padding:2px 8px;border:1px solid rgba(239,68,68,0.35);border-radius:5px;">Clear All</span>' +
      '</div>' +
      '<div class="nq-hist-row hdr" style="' + cols + '"><span>Date / Time</span><span>Download</span><span>Upload</span><span>Idle Ping</span><span>Bufferbloat</span><span style="text-align:center;">Del</span></div>';

    hist.forEach(function(r, i){
      html += '<div class="nq-hist-row" style="' + cols + '">' +
        '<span>' + r.t + '</span>' +
        '<b style="color:#00d2ff;">' + r.dl + '</b>' +
        '<b style="color:#00d0b6;">' + r.ul + '</b>' +
        '<span>' + r.pg + '</span>' +
        '<b style="color:#10b981;">' + r.gr + '</b>' +
        '<span onclick="delNqHistItem(' + i + ')" title="Delete this result permanently" style="cursor:pointer;color:#ef4444;font-weight:800;font-size:13px;text-align:center;border-radius:4px;padding:1px 4px;" onmouseover="this.style.background=\'rgba(239,68,68,0.18)\'" onmouseout="this.style.background=\'transparent\'">&#10005;</span>' +
      '</div>';
    });
    box.innerHTML = html;
  };

  setInterval(window.renderNqHistTable, 900);
})();
