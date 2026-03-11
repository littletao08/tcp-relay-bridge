'use strict';
'require view';
'require poll';

/* ── Shared helpers ──────────────────────────────────────────────────── */
var CSS = `
.trb-wrap{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',sans-serif}
.trb-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:12px;margin-bottom:20px}
.trb-stat{background:#fff;border:1px solid #dde;border-radius:8px;padding:16px 18px;box-shadow:0 1px 3px rgba(0,0,0,.07)}
.trb-stat-lbl{font-size:11px;font-weight:600;text-transform:uppercase;letter-spacing:.05em;color:#64748b;margin-bottom:4px}
.trb-stat-val{font-size:28px;font-weight:700;color:#1e293b}
.trb-stat-val.blue{color:#3b82f6}
.trb-stat-val.green{color:#22c55e}
.trb-stat-val.orange{color:#f59e0b}
.trb-card{background:#fff;border:1px solid #dde;border-radius:8px;margin-bottom:16px;overflow:hidden;box-shadow:0 1px 3px rgba(0,0,0,.07)}
.trb-card-hdr{padding:12px 18px;background:#f8fafc;border-bottom:1px solid #e2e8f0;display:flex;align-items:center;justify-content:space-between}
.trb-card-title{font-weight:600;font-size:14px;color:#1e293b}
.trb-table{width:100%;border-collapse:collapse}
.trb-table th{padding:9px 14px;text-align:left;font-size:11px;font-weight:600;text-transform:uppercase;letter-spacing:.04em;color:#64748b;border-bottom:2px solid #e2e8f0;white-space:nowrap}
.trb-table td{padding:11px 14px;border-bottom:1px solid #f1f5f9;vertical-align:middle;font-size:13px}
.trb-table tbody tr:last-child td{border-bottom:none}
.trb-table tbody tr:hover td{background:#f8fafc}
.trb-badge{display:inline-flex;align-items:center;padding:2px 8px;border-radius:999px;font-size:11px;font-weight:600;white-space:nowrap}
.trb-badge.blue{background:#dbeafe;color:#1d4ed8}
.trb-badge.green{background:#dcfce7;color:#15803d}
.trb-badge.gray{background:#f1f5f9;color:#64748b}
.trb-badge.red{background:#fee2e2;color:#991b1b}
.trb-badge.orange{background:#fef3c7;color:#92400e}
.trb-btn{display:inline-flex;align-items:center;gap:4px;padding:6px 13px;border-radius:6px;font-size:12px;font-weight:500;cursor:pointer;border:1px solid transparent;transition:all .15s;outline:none;user-select:none}
.trb-btn:active{transform:scale(.97)}
.trb-btn.pri{background:#3b82f6;color:#fff;border-color:#3b82f6}
.trb-btn.pri:hover{background:#2563eb}
.trb-btn.danger{background:#ef4444;color:#fff;border-color:#ef4444}
.trb-btn.danger:hover{background:#dc2626}
.trb-btn.ghost{background:#fff;color:#374151;border-color:#d1d5db}
.trb-btn.ghost:hover{background:#f9fafb}
.trb-btn.success{background:#22c55e;color:#fff;border-color:#22c55e}
.trb-btn.success:hover{background:#16a34a}
.trb-btn.sm{padding:4px 9px;font-size:11px}
.trb-overlay{display:none;position:fixed;inset:0;background:rgba(0,0,0,.5);z-index:9000;align-items:center;justify-content:center;padding:16px}
.trb-overlay.open{display:flex}
.trb-modal{background:#fff;border-radius:10px;box-shadow:0 20px 60px rgba(0,0,0,.25);width:100%;max-width:500px;max-height:90vh;overflow-y:auto}
.trb-modal-hdr{padding:16px 20px;border-bottom:1px solid #e2e8f0;display:flex;align-items:center;justify-content:space-between}
.trb-modal-title{font-weight:600;font-size:15px}
.trb-modal-x{background:none;border:none;cursor:pointer;font-size:18px;color:#94a3b8;padding:2px 6px;border-radius:4px;line-height:1}
.trb-modal-x:hover{background:#f1f5f9;color:#1e293b}
.trb-modal-body{padding:20px}
.trb-modal-foot{padding:14px 20px;border-top:1px solid #e2e8f0;display:flex;justify-content:flex-end;gap:8px}
.trb-fg{margin-bottom:14px}
.trb-fg label{display:block;font-weight:500;font-size:13px;margin-bottom:5px;color:#374151}
.trb-fg .hint{font-size:11px;color:#94a3b8;margin-top:3px}
.trb-input{width:100%;padding:7px 10px;border:1px solid #d1d5db;border-radius:6px;font-size:13px;outline:none;font-family:inherit;transition:border .15s}
.trb-input:focus{border-color:#3b82f6;box-shadow:0 0 0 3px rgba(59,130,246,.12)}
.trb-row2{display:grid;grid-template-columns:1fr 1fr;gap:12px}
.trb-tog-row{display:flex;align-items:center;justify-content:space-between;padding:4px 0}
.trb-tog{position:relative;width:40px;height:22px;flex-shrink:0}
.trb-tog input{opacity:0;width:0;height:0;position:absolute}
.trb-tog-sl{position:absolute;cursor:pointer;inset:0;background:#cbd5e1;border-radius:999px;transition:.2s}
.trb-tog-sl:before{content:'';position:absolute;width:16px;height:16px;left:3px;bottom:3px;background:#fff;border-radius:50%;transition:.2s;box-shadow:0 1px 2px rgba(0,0,0,.2)}
.trb-tog input:checked+.trb-tog-sl{background:#3b82f6}
.trb-tog input:checked+.trb-tog-sl:before{transform:translateX(18px)}
.trb-empty{text-align:center;padding:32px;color:#94a3b8;font-size:13px}
.trb-svc-bar{display:flex;align-items:center;gap:8px;flex-wrap:wrap}
.trb-ts{font-size:11px;color:#94a3b8}
.trb-running{color:#22c55e;font-weight:600}
.trb-stopped{color:#ef4444;font-weight:600}
.trb-client-row{display:flex;align-items:center;gap:10px;padding:9px 0;border-bottom:1px solid #f1f5f9}
.trb-client-row:last-child{border-bottom:none}
.trb-client-icon{width:34px;height:34px;border-radius:50%;display:flex;align-items:center;justify-content:center;font-size:16px;flex-shrink:0}
`;

function injectCSS() {
	if (!document.getElementById('trb-css')) {
		var s = document.createElement('style');
		s.id = 'trb-css';
		s.textContent = CSS;
		document.head.appendChild(s);
	}
}

function apiURL(action) {
	// Derive from current path: /cgi-bin/luci/admin/services/tcp-relay-bridge/<view>
	// → /cgi-bin/luci/admin/services/tcp-relay-bridge/api/<action>
	var parts = window.location.pathname.split('/');
	parts[parts.length - 1] = 'api';
	return parts.join('/') + '/' + action;
}

function apiGet(action) {
	return fetch(apiURL(action)).then(function(r) { return r.json(); }).catch(function() { return {}; });
}

function apiPost(action, body) {
	return fetch(apiURL(action), {
		method: 'POST',
		headers: { 'Content-Type': 'application/json' },
		body: JSON.stringify(body || {})
	}).then(function(r) { return r.json(); }).catch(function(e) { return { error: e.message }; });
}

function commas(n) { return Number(n || 0).toLocaleString(); }
function esc(s) { return String(s || '').replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;').replace(/"/g,'&quot;'); }
function hex2(n) { return '0x' + Number(n).toString(16).padStart(2,'0').toUpperCase(); }
function MB(b) { return Math.round((b||0) / 1048576); }
function fmtUptime(s) {
	if (!s) return '—';
	var d=Math.floor(s/86400), h=Math.floor((s%86400)/3600), m=Math.floor((s%3600)/60), sec=s%60;
	if (d) return d+'d '+h+'h '+m+'m';
	if (h) return h+'h '+m+'m';
	return m+'m '+sec+'s';
}

/* ── Modal helpers ───────────────────────────────────────────────────── */
function openModal(title, bodyHTML, onOK, okLabel) {
	var ov = document.getElementById('trb-overlay');
	if (!ov) {
		ov = document.createElement('div');
		ov.id = 'trb-overlay';
		ov.className = 'trb-overlay';
		ov.innerHTML = '<div class="trb-modal" id="trb-modal"><div class="trb-modal-hdr"><span class="trb-modal-title" id="trb-modal-title"></span><button class="trb-modal-x" onclick="closeModal()">✕</button></div><div class="trb-modal-body" id="trb-modal-body"></div><div class="trb-modal-foot"><button class="trb-btn ghost" onclick="closeModal()">取消</button><button class="trb-btn pri" id="trb-modal-ok">确认</button></div></div>';
		document.body.appendChild(ov);
		ov.addEventListener('click', function(e) { if (e.target === ov) closeModal(); });
		window.closeModal = function() {
			ov.classList.remove('open');
		};
	}
	document.getElementById('trb-modal-title').textContent = title;
	document.getElementById('trb-modal-body').innerHTML = bodyHTML;
	var okBtn = document.getElementById('trb-modal-ok');
	okBtn.textContent = okLabel || '确认';
	okBtn.onclick = function() { if (onOK() !== false) closeModal(); };
	ov.classList.add('open');
	setTimeout(function() {
		var first = document.querySelector('#trb-modal-body input, #trb-modal-body select');
		if (first) first.focus();
	}, 80);
}

function val(id) { var e = document.getElementById(id); return e ? e.value.trim() : ''; }
function checked(id) { var e = document.getElementById(id); return e ? e.checked : false; }

/* ════════════════════════════════════════════════════════════════════════
   OVERVIEW VIEW
   ════════════════════════════════════════════════════════════════════════ */
return view.extend({
	handleSave: null,
	handleSaveApply: null,
	handleReset: null,

	_updateStatus: function(status) {
		var s = status || {};

		var el;
		el = document.getElementById('trb-v-clients'); if (el) el.textContent = s.clients || 0;
		el = document.getElementById('trb-v-bridges'); if (el) el.textContent = s.bridges || 0;
		el = document.getElementById('trb-v-uptime');  if (el) el.textContent = fmtUptime(s.uptime_seconds);
		el = document.getElementById('trb-v-ts');      if (el) el.textContent = '更新于 ' + new Date().toLocaleTimeString();

		var running = (s.clients !== undefined);
		el = document.getElementById('trb-v-svcstate');
		if (el) {
			el.textContent = running ? '● 运行中' : '● 已停止';
			el.className = running ? 'trb-running' : 'trb-stopped';
		}

		// Channel stats
		var chans = s.channels || [];
		var tb = document.getElementById('trb-v-chans');
		if (tb) {
			tb.innerHTML = chans.length ? chans.map(function(c) {
				return '<tr><td><strong>' + esc(c.name) + '</strong></td>' +
					'<td><span class="trb-badge blue">' + esc(c.id) + '</span></td>' +
					'<td>' + commas(c.rx) + '</td>' +
					'<td>' + commas(c.tx) + '</td>' +
					'<td>' + (c.dropped > 0 ? '<span class="trb-badge red">' + commas(c.dropped) + '</span>' : '0') + '</td></tr>';
			}).join('') : '<tr><td colspan="5" class="trb-empty">暂无数据（服务未运行）</td></tr>';
		}

		// Client list
		var cl = s.client_list || [];
		var clEl = document.getElementById('trb-v-clients-list');
		if (clEl) {
			clEl.innerHTML = cl.length ? cl.map(function(c) {
				var icon = c.is_bridge ? '🌉' : '💻';
				var badge = c.is_bridge
					? '<span class="trb-badge blue">桥接</span>'
					: '<span class="trb-badge green">客户端</span>';
				var bg = c.is_bridge ? '#dbeafe' : '#dcfce7';
				var chs = (c.channels || []).join(' ');
				return '<div class="trb-client-row">' +
					'<div class="trb-client-icon" style="background:' + bg + '">' + icon + '</div>' +
					'<div style="flex:1;min-width:0">' +
					'<div style="font-weight:600;font-size:13px">' + esc(c.name || c.addr) + ' ' + badge + '</div>' +
					'<div style="font-size:11px;color:#64748b">' + esc(c.addr) + ' · 通道: ' + esc(chs || '—') + '</div>' +
					'</div></div>';
			}).join('') : '<div class="trb-empty">暂无连接设备</div>';
		}
	},

	render: function() {
		injectCSS();
		var self = this;

		var el = document.createElement('div');
		el.className = 'trb-wrap';
		el.innerHTML =
			'<div style="display:flex;align-items:center;justify-content:space-between;margin-bottom:16px;flex-wrap:wrap;gap:8px">' +
			'  <div style="display:flex;align-items:center;gap:12px">' +
			'    <span id="trb-v-svcstate" class="trb-stopped">● 加载中</span>' +
			'    <span id="trb-v-ts" class="trb-ts"></span>' +
			'  </div>' +
			'  <div class="trb-svc-bar">' +
			'    <button class="trb-btn success" onclick="document.getElementById(\'trb-v-svcstate\').textContent=\'● 启动中…\';fetch(\''+apiURL('start')+'\',{method:\'POST\'})">▶ 启动</button>' +
			'    <button class="trb-btn danger" onclick="document.getElementById(\'trb-v-svcstate\').textContent=\'● 停止中…\';fetch(\''+apiURL('stop')+'\',{method:\'POST\'})">■ 停止</button>' +
			'    <button class="trb-btn ghost" onclick="fetch(\''+apiURL('restart')+'\',{method:\'POST\'})">🔄 重启</button>' +
			'    <button class="trb-btn ghost" onclick="document.getElementById(\'trb-v-autostart\').click()">' +
			'      <input type="checkbox" id="trb-v-autostart" style="margin-right:4px">开机自启</button>' +
			'  </div>' +
			'</div>' +

			'<div class="trb-grid">' +
			'  <div class="trb-stat"><div class="trb-stat-lbl">客户端</div><div class="trb-stat-val blue" id="trb-v-clients">—</div></div>' +
			'  <div class="trb-stat"><div class="trb-stat-lbl">桥接连接</div><div class="trb-stat-val green" id="trb-v-bridges">—</div></div>' +
			'  <div class="trb-stat"><div class="trb-stat-lbl">运行时长</div><div class="trb-stat-val orange" style="font-size:20px;margin-top:4px" id="trb-v-uptime">—</div></div>' +
			'</div>' +

			'<div class="trb-card">' +
			'  <div class="trb-card-hdr"><span class="trb-card-title">📡 通道帧统计</span></div>' +
			'  <div style="overflow-x:auto">' +
			'    <table class="trb-table"><thead><tr>' +
			'      <th>通道名称</th><th>通道ID</th><th>接收帧 RX</th><th>发送帧 TX</th><th>丢弃帧</th>' +
			'    </tr></thead><tbody id="trb-v-chans"><tr><td colspan="5" class="trb-empty">加载中…</td></tr></tbody></table>' +
			'  </div>' +
			'</div>' +

			'<div class="trb-card">' +
			'  <div class="trb-card-hdr"><span class="trb-card-title">🔌 已连接设备</span></div>' +
			'  <div style="padding:8px 16px" id="trb-v-clients-list"><div class="trb-empty">加载中…</div></div>' +
			'</div>';

		// Init autostart checkbox
		setTimeout(function() {
			// Check if service is enabled
			fetch(apiURL('get_status')).then(function(r){return r.json();}).then(function(s){
				self._updateStatus(s);
			});
		}, 100);

		// Start live polling every 5s
		poll.add(function() {
			return apiGet('get_status').then(function(s) { self._updateStatus(s); });
		}, 5);

		return el;
	}
});
