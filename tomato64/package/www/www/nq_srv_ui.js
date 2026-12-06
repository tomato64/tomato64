(function(){
  var RO = [
    { id: '45319', s: 'Orange Romania SA',       n: 'Cluj-Napoca, Romania' },
    { id: '14767', s: 'Vodafone Romania Fixed',  n: 'Cluj-Napoca, Romania' },
    { id: '14665', s: 'Vodafone Romania Mobile', n: 'Cluj-Napoca, Romania' },
    { id: '11501', s: 'Digi (RCS & RDS)',        n: 'Oradea, Romania' },
    { id: '11498', s: 'Digi (RCS & RDS)',        n: 'Bucuresti, Romania' },
    { id: '45318', s: 'Orange Romania SA',       n: 'Bucuresti, Romania' },
    { id: '14766', s: 'Vodafone Romania Fixed',  n: 'Bucuresti, Romania' },
    { id: '29309', s: 'M247 Europe SRL',         n: 'Bucuresti, Romania' },
    { id: '11500', s: 'Digi (RCS & RDS)',        n: 'Brasov, Romania' },
    { id: '14768', s: 'Vodafone Romania Fixed',  n: 'Brasov, Romania' },
    { id: '28979', s: 'ZNET Telekom Zrt.',       n: 'Debrecen, Hungary' },
    { id: '30907', s: 'Interoute / GTT',         n: 'Frankfurt, Germany' },
    { id: '12390', s: 'A1 Telekom Austria',      n: 'Vienna, Austria' },
    { id: '26922', s: 'VeloxServ Communications',n: 'London, United Kingdom' },
    { id: '24215', s: 'Orange France',           n: 'Paris, France' }
  ];

  function getList() {
    var autoN = (window.NQ_ST && window.NQ_ST.server)
      ? 'Current: ' + window.NQ_ST.server.name + ' (' + window.NQ_ST.server.location + ')'
      : 'Closest Best Server';
    var out = [{ id: '', s: 'Auto (Closest Best Server)', n: autoN }];
    var seen = { '': true };

    var d = window.NQ_LOCAL_SERVERS;
    var raw = Array.isArray(d) ? d : (d && Array.isArray(d.servers) ? d.servers : []);
    raw.forEach(function(x){
      var id = String(x.id || '');
      if (id && !seen[id]) {
        seen[id] = true;
        out.push({ id: id, s: x.name || x.sponsor || 'Server', n: (x.location ? x.location + (x.country ? ', ' + x.country : '') : '') + ' (ID: ' + id + ')' });
      }
    });

    RO.forEach(function(x){
      if (!seen[x.id]) {
        seen[x.id] = true;
        out.push({ id: x.id, s: x.s, n: x.n + ' (ID: ' + x.id + ')' });
      }
    });
    return out;
  }

  function renderRows(items) {
    var list = document.getElementById('nq-srv-presets'), cur = localStorage.getItem('nq_st_server_id') || '';
    list.innerHTML = '';
    if (!items.length) {
      list.innerHTML = '<div style="padding:12px;text-align:center;color:#94a3b8;font-size:12px;">No match in list — enter any Ookla Server ID in the box below.</div>';
      return;
    }
    items.forEach(function(p) {
      var b = document.createElement('div'), act = (cur === p.id);
      b.style.cssText = 'padding:7px 11px;border-radius:7px;cursor:pointer;display:flex;justify-content:space-between;align-items:center;font-size:12px;border:1px solid ' + (act ? '#00d2ff' : '#1e293b') + ';background:' + (act ? 'rgba(0,210,255,0.14)' : '#0a0d14') + ';';
      b.innerHTML = '<b style="color:' + (act ? '#00d2ff' : '#e2e8f0') + ';">' + p.s + '</b><span style="color:#94a3b8;font-size:11px;margin-left:8px;text-align:right;">' + p.n + '</span>';
      b.onclick = function() { document.getElementById('inp-st-server').value = p.id; window.saveOoklaServer(); };
      list.appendChild(b);
    });
  }

  window.filterOoklaServers = function() {
    var q = (document.getElementById('nq-srv-filter').value || '').toLowerCase().trim();
    var m = getList().filter(function(p){
      return !q || p.s.toLowerCase().indexOf(q) !== -1 || p.n.toLowerCase().indexOf(q) !== -1 || p.id.indexOf(q) !== -1;
    });
    renderRows(m);
  };

  window.searchGlobalOokla = window.filterOoklaServers;
  window.resetLocalServers = function() {
    document.getElementById('nq-srv-filter').value = '';
    window.filterOoklaServers();
  };

  window.openServerModal = function() {
    document.getElementById('inp-st-server').value = localStorage.getItem('nq_st_server_id') || '';
    document.getElementById('nq-srv-filter').value = '';
    window.filterOoklaServers();
    document.getElementById('nq-srv-modal').style.display = 'flex';
    setTimeout(function(){ document.getElementById('nq-srv-filter').focus(); }, 100);
  };

  window.saveOoklaServer = function() {
    var val = document.getElementById('inp-st-server').value.trim().replace(/[^0-9]/g, '');
    localStorage.setItem('nq_st_server_id', val);
    var found = getList().filter(function(x){ return x.id === val; })[0];
    var autoTxt = (window.NQ_ST && window.NQ_ST.server) ? 'Auto • ' + window.NQ_ST.server.name + ' (' + window.NQ_ST.server.location + ')' : 'Auto (Closest Server)';
    var label = val ? (found ? found.s + ' — ' + found.n : 'Custom Server ID: ' + val) : autoTxt;
    localStorage.setItem('nq_st_server_label', label);
    var el = document.getElementById('nq-srv-val'); if (el) el.innerText = label;
    var cmd = 'printf "ST_SERVER=\\"%s\\"\\n" "' + val + '" > /www/nq_server.conf && [ -d /opt/www ] && cp -f /www/nq_server.conf /opt/www/';
    var xhr = new XMLHttpRequest();
    xhr.open('POST', 'shell.cgi', true);
    xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    xhr.send('action=execute&command=' + encodeURIComponent(cmd) + '&_http_id=' + escapeCGI(nvram.http_id));
    document.getElementById('nq-srv-modal').style.display = 'none';
  };

  setInterval(function() {
    var box = document.getElementById('nq-srv-box');
    if (!box) return;
    var valDiv = box.children[1];
    if (valDiv && !valDiv.id) {
      valDiv.id = 'nq-srv-val';
      valDiv.className = 'nq-target-link';
      valDiv.title = 'Click to choose Ookla Speedtest server';
      valDiv.onclick = window.openServerModal;
      var sId = localStorage.getItem('nq_st_server_id'), sLbl = localStorage.getItem('nq_st_server_label');
      if (sId && sLbl) valDiv.innerText = sLbl;
      else if (window.NQ_ST && window.NQ_ST.server) valDiv.innerText = 'Auto • ' + window.NQ_ST.server.name + ' (' + window.NQ_ST.server.location + ')';
    }
  }, 800);
})();
