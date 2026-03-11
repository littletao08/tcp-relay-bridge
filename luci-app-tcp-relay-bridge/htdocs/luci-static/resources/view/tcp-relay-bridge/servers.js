'use strict';
'require view';

/* ── shared helpers (same as overview.js) ─────────────────────────────── */
var CSS_ID = 'trb-css';
function ensureCSS() { if (!document.getElementById(CSS_ID)) { var s=document.createElement('style');s.id=CSS_ID;s.textContent=TRB_CSS;document.head.appendChild(s); } }
var TRB_CSS = `
.trb-wrap{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',sans-serif}
.trb-card{background:#fff;border:1px solid #dde;border-radius:8px;margin-bottom:14px;overflow:hidden;box-shadow:0 1px 3px rgba(0,0,0,.07)}
.trb-card-hdr{padding:13px 18px;background:#f8fafc;border-bottom:1px solid #e2e8f0;display:flex;align-items:center;justify-content:space-between;gap:8px;flex-wrap:wrap}
.trb-card-title{font-weight:600;font-size:14px;color:#1e293b;display:flex;align-items:center;gap:8px}
.trb-table{width:100%;border-collapse:collapse}
.trb-table th{padding:9px 14px;text-align:left;font-size:11px;font-weight:600;text-transform:uppercase;letter-spacing:.04em;color:#64748b;border-bottom:2px solid #e2e8f0;white-space:nowrap}
.trb-table td{padding:10px 14px;border-bottom:1px solid #f1f5f9;font-size:13px;vertical-align:middle}
.trb-table tbody tr:last-child td{border-bottom:none}
.trb-table tbody tr:hover td{background:#f8fafc}
.trb-badge{display:inline-flex;align-items:center;padding:2px 8px;border-radius:999px;font-size:11px;font-weight:600;margin:1px}
.trb-badge.blue{background:#dbeafe;color:#1d4ed8}
.trb-badge.green{background:#dcfce7;color:#15803d}
.trb-badge.gray{background:#f1f5f9;color:#64748b}
.trb-badge.red{background:#fee2e2;color:#991b1b}
.trb-btn{display:inline-flex;align-items:center;gap:4px;padding:6px 13px;border-radius:6px;font-size:12px;font-weight:500;cursor:pointer;border:1px solid transparent;transition:all .15s;outline:none}
.trb-btn:active{transform:scale(.97)}
.trb-btn.pri{background:#3b82f6;color:#fff;border-color:#3b82f6}.trb-btn.pri:hover{background:#2563eb}
.trb-btn.danger{background:#ef4444;color:#fff}.trb-btn.danger:hover{background:#dc2626}
.trb-btn.ghost{background:#fff;color:#374151;border-color:#d1d5db}.trb-btn.ghost:hover{background:#f9fafb}
.trb-btn.sm{padding:3px 8px;font-size:11px}
.trb-meta{padding:10px 18px;background:#f8fafc;border-top:1px solid #e2e8f0;border-bottom:1px solid #e2e8f0;display:flex;flex-wrap:wrap;gap:16px;font-size:12px;color:#64748b}
.trb-meta code{background:#e2e8f0;padding:1px 6px;border-radius:4px;font-size:11px;color:#1e293b;max-width:220px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;display:inline-block}
.trb-streams{padding:14px 18px;border-top:1px solid #f1f5f9}
.trb-streams-hdr{display:flex;align-items:center;justify-content:space-between;margin-bottom:8px}
.trb-streams-title{font-size:11px;font-weight:600;text-transform:uppercase;letter-spacing:.04em;color:#94a3b8}
.trb-stream-row{display:flex;align-items:center;justify-content:space-between;padding:7px 10px;background:#f8fafc;border-radius:6px;margin-bottom:6px}
.trb-stream-info{display:flex;align-items:center;gap:8px;flex-wrap:wrap;font-size:12px}
.trb-overlay{display:none;position:fixed;inset:0;background:rgba(0,0,0,.5);z-index:9000;align-items:center;justify-content:center;padding:16px}
.trb-overlay.open{display:flex}
.trb-modal{background:#fff;border-radius:10px;box-shadow:0 20px 60px rgba(0,0,0,.25);width:100%;max-width:500px;max-height:90vh;overflow-y:auto}
.trb-modal-hdr{padding:16px 20px;border-bottom:1px solid #e2e8f0;display:flex;align-items:center;justify-content:space-between}
.trb-modal-title{font-weight:600;font-size:15px}
.trb-modal-x{background:none;border:none;cursor:pointer;font-size:18px;color:#94a3b8;padding:2px 6px;border-radius:4px;line-height:1}.trb-modal-x:hover{background:#f1f5f9;color:#1e293b}
.trb-modal-body{padding:20px}
.trb-modal-foot{padding:14px 20px;border-top:1px solid #e2e8f0;display:flex;justify-content:flex-end;gap:8px}
.trb-fg{margin-bottom:14px}
.trb-fg label{display:block;font-weight:500;font-size:13px;margin-bottom:5px;color:#374151}
.trb-fg .hint{font-size:11px;color:#94a3b8;margin-top:3px}
.trb-input{width:100%;padding:7px 10px;border:1px solid #d1d5db;border-radius:6px;font-size:13px;outline:none;font-family:inherit;transition:border .15s}
.trb-input:focus{border-color:#3b82f6;box-shadow:0 0 0 3px rgba(59,130,246,.12)}
.trb-row2{display:grid;grid-template-columns:1fr 1fr;gap:12px}
.trb-tog-row{display:flex;align-items:center;justify-content:space-between;padding:5px 0}
.trb-tog{position:relative;width:40px;height:22px;flex-shrink:0}
.trb-tog input{opacity:0;width:0;height:0;position:absolute}
.trb-tog-sl{position:absolute;cursor:pointer;inset:0;background:#cbd5e1;border-radius:999px;transition:.2s}
.trb-tog-sl:before{content:'';position:absolute;width:16px;height:16px;left:3px;bottom:3px;background:#fff;border-radius:50%;transition:.2s}
.trb-tog input:checked+.trb-tog-sl{background:#3b82f6}
.trb-tog input:checked+.trb-tog-sl:before{transform:translateX(18px)}
.trb-empty{text-align:center;padding:24px;color:#94a3b8;font-size:13px}
.trb-toast{position:fixed;bottom:20px;right:20px;z-index:9999;padding:10px 16px;border-radius:8px;color:#fff;font-size:13px;font-weight:500;box-shadow:0 4px 20px rgba(0,0,0,.2);animation:trbIn .2s ease}
@keyframes trbIn{from{transform:translateX(40px);opacity:0}to{transform:translateX(0);opacity:1}}
@media(max-width:600px){.trb-row2{grid-template-columns:1fr}}
`;

function apiURL(action) {
	var parts = window.location.pathname.split('/');
	parts[parts.length - 1] = 'api';
	return parts.join('/') + '/' + action;
}
function toast(msg, ok) {
	var el = document.createElement('div'); el.className = 'trb-toast';
	el.style.background = ok !== false ? '#16a34a' : '#ef4444';
	el.textContent = msg; document.body.appendChild(el);
	setTimeout(function(){ el.style.animation='trbIn .2s ease reverse'; setTimeout(function(){el.remove();},200); }, 2500);
}
function esc(s){ return String(s||'').replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;'); }
function MB(b){ return Math.round((b||0)/1048576); }
function val(id){ var e=document.getElementById(id); return e?e.value.trim():''; }
function checked(id){ var e=document.getElementById(id); return e&&e.checked; }
function getModal(){ var m=document.getElementById('trb-ov'); return m; }

function openModal(title, body, onOK) {
	var ov = document.getElementById('trb-ov');
	if (!ov) {
		ov = document.createElement('div'); ov.id='trb-ov'; ov.className='trb-overlay';
		ov.innerHTML='<div class="trb-modal"><div class="trb-modal-hdr"><span class="trb-modal-title" id="trb-mt"></span><button class="trb-modal-x" id="trb-mx">✕</button></div><div class="trb-modal-body" id="trb-mb"></div><div class="trb-modal-foot"><button class="trb-btn ghost" id="trb-mcancel">取消</button><button class="trb-btn pri" id="trb-mok">确认</button></div></div>';
		document.body.appendChild(ov);
		ov.addEventListener('click',function(e){if(e.target===ov)closeModal();});
		document.getElementById('trb-mx').onclick = closeModal;
		document.getElementById('trb-mcancel').onclick = closeModal;
		window.closeModal = function(){ document.getElementById('trb-ov').classList.remove('open'); };
	}
	document.getElementById('trb-mt').textContent = title;
	document.getElementById('trb-mb').innerHTML = body;
	document.getElementById('trb-mok').onclick = function(){ if(onOK()!==false) closeModal(); };
	ov.classList.add('open');
	setTimeout(function(){ var f=ov.querySelector('input,select'); if(f)f.focus(); }, 80);
}

/* ════════════════════════════════════════════════════════════════════════
   SERVERS VIEW
   ════════════════════════════════════════════════════════════════════════ */
var cfg = null;

function saveCfg(cb) {
	fetch(apiURL('set_config'), {
		method: 'POST',
		headers: {'Content-Type':'application/json'},
		body: JSON.stringify(cfg)
	}).then(function(r){return r.json();}).then(function(res){
		if (res.ok) { toast('✅ 已保存'); if(cb) cb(); }
		else toast('❌ 保存失败: ' + (res.error||''), false);
	}).catch(function(e){ toast('❌ '+e.message, false); });
}

function renderAll() {
	var list = document.getElementById('trb-srv-list');
	if (!list) return;
	var srvs = (cfg && cfg.local_servers) || [];
	if (!srvs.length) {
		list.innerHTML = '<div class="trb-empty">暂无本地服务器。点击「新增服务器」添加。</div>';
		return;
	}
	list.innerHTML = srvs.map(function(s, i) { return renderServerCard(s, i); }).join('');
}

function renderServerCard(s, i) {
	var jsLabel = s.enable_js
		? '<span class="trb-badge green">ON · ' + MB(s.js_max_mem) + 'MB</span>'
		: '<span class="trb-badge gray">OFF</span>';

	var streams = (s.streams || []).map(function(st, si) {
		return '<div class="trb-stream-row">' +
			'<div class="trb-stream-info">' +
			'<strong style="font-size:13px">'+esc(st.name)+'</strong> ' +
			'<span class="trb-badge blue">'+esc((st.subjects||[]).join(', '))+'</span> ' +
			'<span class="trb-badge gray">'+MB(st.max_bytes)+' MB</span>' +
			'</div>' +
			'<button class="trb-btn danger sm" onclick="delStream('+i+','+si+')">🗑️</button>' +
			'</div>';
	}).join('');

	var streamsSection = s.enable_js ? (
		'<div class="trb-streams">' +
		'<div class="trb-streams-hdr">' +
		'  <span class="trb-streams-title">📦 JetStream 流</span>' +
		'  <button class="trb-btn ghost sm" onclick="addStream('+i+')">➕ 新增流</button>' +
		'</div>' +
		(streams || '<div style="color:#94a3b8;font-size:12px;margin-bottom:4px">暂无流，点击新增</div>') +
		'</div>'
	) : '';

	return '<div class="trb-card">' +
		'<div class="trb-card-hdr">' +
		'  <div class="trb-card-title">🏠 '+esc(s.name)+' <span class="trb-badge blue">:'+s.port+'</span></div>' +
		'  <div style="display:flex;gap:6px">' +
		'    <button class="trb-btn ghost sm" onclick="editServer('+i+')">✏️ 编辑</button>' +
		'    <button class="trb-btn danger sm" onclick="delServer('+i+')">🗑️ 删除</button>' +
		'  </div>' +
		'</div>' +
		'<div class="trb-meta">' +
		'  <span>🔑 Token: <code>'+esc(s.auth_token)+'</code></span>' +
		'  <span>⚡ JetStream: '+jsLabel+'</span>' +
		'  <span>🔌 端口: <strong>'+s.port+'</strong></span>' +
		'</div>' +
		streamsSection +
		'</div>';
}

window.editServer = function(i) {
	var s = cfg.local_servers[i];
	openModal('✏️ 编辑服务器',
		'<div class="trb-row2">' +
		'  <div class="trb-fg"><label>服务器名称</label><input class="trb-input" id="f-n" value="'+esc(s.name)+'"></div>' +
		'  <div class="trb-fg"><label>监听端口</label><input class="trb-input" id="f-p" type="number" min="1" max="65535" value="'+s.port+'"></div>' +
		'</div>' +
		'<div class="trb-fg"><label>认证 Token</label><input class="trb-input" id="f-t" value="'+esc(s.auth_token)+'"></div>' +
		'<div class="trb-fg"><div class="trb-tog-row"><label>启用 JetStream</label>' +
		'<label class="trb-tog"><input type="checkbox" id="f-js" '+(s.enable_js?'checked':'')+' onchange="document.getElementById(\'f-jsm-g\').style.display=this.checked?\'block\':\'none\'"><span class="trb-tog-sl"></span></label>' +
		'</div></div>' +
		'<div id="f-jsm-g" style="display:'+(s.enable_js?'block':'none')+'"><div class="trb-fg"><label>最大内存 (MB)</label><input class="trb-input" id="f-jsm" type="number" min="16" value="'+MB(s.js_max_mem)+'"></div></div>',
		function() {
			var name=val('f-n'), port=+val('f-p'), tok=val('f-t'), js=checked('f-js'), mem=+(val('f-jsm')||64);
			if (!name||!port) { toast('请填写名称和端口', false); return false; }
			Object.assign(cfg.local_servers[i], {name:name, port:port, auth_token:tok, enable_js:js, js_max_mem:js?mem*1048576:0});
			saveCfg(renderAll);
		}
	);
};

window.delServer = function(i) {
	if (!confirm('删除服务器 "'+cfg.local_servers[i].name+'"？')) return;
	cfg.local_servers.splice(i,1);
	saveCfg(renderAll);
};

window.addStream = function(si) {
	openModal('➕ 新增 JetStream 流',
		'<div class="trb-fg"><label>流名称</label><input class="trb-input" id="f-sn" placeholder="如 STREAM-VIDEO"></div>' +
		'<div class="trb-fg"><label>主题列表（逗号分隔）</label><input class="trb-input" id="f-su" placeholder="如 cam.>,video.>"><div class="hint">支持通配符 &gt; 表示所有子主题</div></div>' +
		'<div class="trb-fg"><label>最大容量 (MB)</label><input class="trb-input" id="f-ss" type="number" value="64" min="1"></div>',
		function() {
			var name=val('f-sn'), subj=val('f-su'), size=+(val('f-ss')||64);
			if (!name||!subj) { toast('请填写名称和主题', false); return false; }
			var subjects = subj.split(',').map(function(x){return x.trim();}).filter(Boolean);
			(cfg.local_servers[si].streams = cfg.local_servers[si].streams || []).push({name:name, subjects:subjects, max_bytes:size*1048576});
			saveCfg(renderAll);
		}
	);
};

window.delStream = function(si, sti) {
	if (!confirm('删除流 "'+cfg.local_servers[si].streams[sti].name+'"？')) return;
	cfg.local_servers[si].streams.splice(sti,1);
	saveCfg(renderAll);
};

function addServer() {
	openModal('➕ 新增本地服务器',
		'<div class="trb-row2">' +
		'  <div class="trb-fg"><label>服务器名称</label><input class="trb-input" id="f-n" placeholder="如 指令通道"></div>' +
		'  <div class="trb-fg"><label>监听端口</label><input class="trb-input" id="f-p" type="number" min="1" max="65535" placeholder="57986"></div>' +
		'</div>' +
		'<div class="trb-fg"><label>认证 Token</label><input class="trb-input" id="f-t" value="Xy7z9A2b3C4d5E6fG7h8I9j0KlMnOpQr"><div class="hint">客户端连接时须携带此 Token</div></div>' +
		'<div class="trb-fg"><div class="trb-tog-row"><label>启用 JetStream（持久化消息流）</label>' +
		'<label class="trb-tog"><input type="checkbox" id="f-js" onchange="document.getElementById(\'f-jsm-g\').style.display=this.checked?\'block\':\'none\'"><span class="trb-tog-sl"></span></label>' +
		'</div></div>' +
		'<div id="f-jsm-g" style="display:none"><div class="trb-fg"><label>最大内存 (MB)</label><input class="trb-input" id="f-jsm" type="number" value="64" min="16"><div class="hint">建议 64~256 MB，视路由器内存而定</div></div></div>',
		function() {
			var name=val('f-n'), port=+val('f-p'), tok=val('f-t'), js=checked('f-js'), mem=+(val('f-jsm')||64);
			if (!name||!port) { toast('请填写名称和端口', false); return false; }
			(cfg.local_servers = cfg.local_servers||[]).push({name:name, port:port, auth_token:tok, enable_js:js, js_max_mem:js?mem*1048576:0, streams:[]});
			saveCfg(renderAll);
		}
	);
}

return view.extend({
	handleSave: null,
	handleSaveApply: null,
	handleReset: null,

	load: function() {
		ensureCSS();
		return fetch(apiURL('get_config')).then(function(r){return r.json();}).catch(function(){return {};});
	},

	render: function(data) {
		cfg = data;
		var el = document.createElement('div');
		el.className = 'trb-wrap';
		el.innerHTML =
			'<div style="display:flex;justify-content:flex-end;margin-bottom:14px">' +
			'  <button class="trb-btn pri" id="trb-add-srv-btn">➕ 新增服务器</button>' +
			'</div>' +
			'<div id="trb-srv-list"></div>';

		el.querySelector('#trb-add-srv-btn').addEventListener('click', addServer);
		setTimeout(renderAll, 0);
		return el;
	}
});
