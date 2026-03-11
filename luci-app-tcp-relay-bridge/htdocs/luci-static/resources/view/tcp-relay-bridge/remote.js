'use strict';
'require view';

var CSS_ID = 'trb-css';
var TRB_CSS = `
.trb-wrap{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',sans-serif}
.trb-card{background:#fff;border:1px solid #dde;border-radius:8px;margin-bottom:14px;overflow:hidden;box-shadow:0 1px 3px rgba(0,0,0,.07)}
.trb-section-bar{display:flex;align-items:center;justify-content:space-between;margin-bottom:10px;margin-top:6px}
.trb-section-title{font-size:15px;font-weight:600;color:#1e293b}
.trb-table{width:100%;border-collapse:collapse}
.trb-table th{padding:9px 14px;text-align:left;font-size:11px;font-weight:600;text-transform:uppercase;letter-spacing:.04em;color:#64748b;border-bottom:2px solid #e2e8f0;white-space:nowrap}
.trb-table td{padding:10px 14px;border-bottom:1px solid #f1f5f9;font-size:13px;vertical-align:middle}
.trb-table tbody tr:last-child td{border-bottom:none}
.trb-table tbody tr:hover td{background:#f8fafc}
.trb-badge{display:inline-flex;align-items:center;padding:2px 8px;border-radius:999px;font-size:11px;font-weight:600;margin:1px}
.trb-badge.blue{background:#dbeafe;color:#1d4ed8}
.trb-badge.green{background:#dcfce7;color:#15803d}
.trb-badge.gray{background:#f1f5f9;color:#64748b}
.trb-badge.orange{background:#fef3c7;color:#92400e}
.trb-btn{display:inline-flex;align-items:center;gap:4px;padding:6px 13px;border-radius:6px;font-size:12px;font-weight:500;cursor:pointer;border:1px solid transparent;transition:all .15s;outline:none}
.trb-btn:active{transform:scale(.97)}
.trb-btn.pri{background:#3b82f6;color:#fff;border-color:#3b82f6}.trb-btn.pri:hover{background:#2563eb}
.trb-btn.danger{background:#ef4444;color:#fff}.trb-btn.danger:hover{background:#dc2626}
.trb-btn.ghost{background:#fff;color:#374151;border-color:#d1d5db}.trb-btn.ghost:hover{background:#f9fafb}
.trb-btn.sm{padding:3px 8px;font-size:11px}
.trb-overlay{display:none;position:fixed;inset:0;background:rgba(0,0,0,.5);z-index:9000;align-items:center;justify-content:center;padding:16px}
.trb-overlay.open{display:flex}
.trb-modal{background:#fff;border-radius:10px;box-shadow:0 20px 60px rgba(0,0,0,.25);width:100%;max-width:520px;max-height:90vh;overflow-y:auto}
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
.trb-toast{position:fixed;bottom:20px;right:20px;z-index:9999;padding:10px 16px;border-radius:8px;color:#fff;font-size:13px;font-weight:500;box-shadow:0 4px 20px rgba(0,0,0,.2)}
.trb-help-box{background:#f0fdf4;border:1px solid #bbf7d0;border-radius:6px;padding:11px 14px;font-size:12px;color:#15803d;margin-bottom:14px;line-height:1.7}
@media(max-width:600px){.trb-row2{grid-template-columns:1fr}th:nth-child(4),td:nth-child(4){display:none}}
`;
function ensureCSS() { if (!document.getElementById(CSS_ID)) { var s=document.createElement('style');s.id=CSS_ID;s.textContent=TRB_CSS;document.head.appendChild(s); } }
function apiURL(a) { var p=window.location.pathname.split('/');p[p.length-1]='api';return p.join('/')+'/'+a; }
function toast(msg, ok) { var el=document.createElement('div');el.className='trb-toast';el.style.background=ok!==false?'#16a34a':'#ef4444';el.textContent=msg;document.body.appendChild(el);setTimeout(function(){el.remove();},2500); }
function esc(s){ return String(s||'').replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;'); }
function val(id){ var e=document.getElementById(id);return e?e.value.trim():''; }
function checked(id){ var e=document.getElementById(id);return e&&e.checked; }

function openModal(title, body, onOK) {
	var ov=document.getElementById('trb-ov');
	if(!ov){
		ov=document.createElement('div');ov.id='trb-ov';ov.className='trb-overlay';
		ov.innerHTML='<div class="trb-modal"><div class="trb-modal-hdr"><span class="trb-modal-title" id="trb-mt"></span><button class="trb-modal-x" id="trb-mx">✕</button></div><div class="trb-modal-body" id="trb-mb"></div><div class="trb-modal-foot"><button class="trb-btn ghost" id="trb-mcancel">取消</button><button class="trb-btn pri" id="trb-mok">确认</button></div></div>';
		document.body.appendChild(ov);
		ov.addEventListener('click',function(e){if(e.target===ov)window.closeModal();});
		document.getElementById('trb-mx').onclick=function(){window.closeModal();};
		document.getElementById('trb-mcancel').onclick=function(){window.closeModal();};
		window.closeModal=function(){document.getElementById('trb-ov').classList.remove('open');};
	}
	document.getElementById('trb-mt').textContent=title;
	document.getElementById('trb-mb').innerHTML=body;
	document.getElementById('trb-mok').onclick=function(){if(onOK()!==false)window.closeModal();};
	ov.classList.add('open');
	setTimeout(function(){var f=ov.querySelector('input,select');if(f)f.focus();},80);
}

var cfg = null;

function saveCfg(cb) {
	fetch(apiURL('set_config'),{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(cfg)})
		.then(function(r){return r.json();})
		.then(function(res){
			if(res.ok){toast('✅ 已保存');if(cb)cb();}
			else toast('❌ 保存失败: '+(res.error||''),false);
		}).catch(function(e){toast('❌ '+e.message,false);});
}

function renderTaskRow(t, type, i) {
	var topics = (t.topics && t.topics.length)
		? t.topics.map(function(x){return '<span class="trb-badge blue">'+esc(x)+'</span>';}).join(' ')
		: '<span class="trb-badge gray">全部</span>';
	var js = t.use_remote_js
		? '<span class="trb-badge green">ON</span>'
		: '<span class="trb-badge gray">OFF</span>';
	var tok = (t.auth_token||'').substring(0,10) + '…';
	return '<tr>' +
		'<td><strong>'+esc(t.name||'—')+'</strong></td>' +
		'<td><code style="font-size:11px;background:#e2e8f0;padding:1px 6px;border-radius:3px">'+esc(t.url)+'</code></td>' +
		'<td style="max-width:200px">'+topics+'</td>' +
		'<td><code style="font-size:10px;background:#e2e8f0;padding:1px 5px;border-radius:3px">'+esc(tok)+'</code></td>' +
		'<td>'+js+'</td>' +
		'<td><div style="display:flex;gap:5px">' +
		'<button class="trb-btn ghost sm" onclick="editTask(\''+type+'\','+i+')">✏️</button>' +
		'<button class="trb-btn danger sm" onclick="delTask(\''+type+'\','+i+')">🗑️</button>' +
		'</div></td>' +
		'</tr>';
}

function renderTables() {
	var pullTb = document.getElementById('trb-pull-tb');
	var pushTb = document.getElementById('trb-push-tb');
	if (!pullTb || !pushTb) return;

	var pulls = (cfg && cfg.remote_pulls) || [];
	pullTb.innerHTML = pulls.length
		? pulls.map(function(t,i){return renderTaskRow(t,'pull',i);}).join('')
		: '<tr><td colspan="6" class="trb-empty">暂无 Pull 任务</td></tr>';

	var pushs = (cfg && cfg.remote_pushs) || [];
	pushTb.innerHTML = pushs.length
		? pushs.map(function(t,i){return renderTaskRow(t,'push',i);}).join('')
		: '<tr><td colspan="6" class="trb-empty">暂无 Push 任务</td></tr>';
}

function taskModalBody(type, t) {
	t = t || {};
	return '<div class="trb-help-box">' +
		(type==='pull'
			? '📥 <strong>Pull 模式</strong>：本路由器主动连接远端，订阅指定主题并转发到本地客户端'
			: '📤 <strong>Push 模式</strong>：本路由器主动连接远端，订阅本地指定主题并推送到远端') +
		'</div>' +
		'<div class="trb-fg"><label>任务名称</label><input class="trb-input" id="f-n" value="'+esc(t.name||'')+'" placeholder="如 云端视频拉取"></div>' +
		'<div class="trb-fg"><label>远程地址</label><input class="trb-input" id="f-u" value="'+esc(t.url||'')+'" placeholder="tcp://1.2.3.4:57987"><div class="hint">格式: tcp://IP:端口，未填 tcp:// 前缀时自动补全</div></div>' +
		'<div class="trb-fg"><label>认证 Token</label><input class="trb-input" id="f-t" value="'+esc(t.auth_token||'Xy7z9A2b3C4d5E6fG7h8I9j0KlMnOpQr')+'" placeholder="与对端配置一致"></div>' +
		'<div class="trb-fg"><label>订阅主题（逗号分隔，留空 = 订阅全部通道）</label>' +
		'<input class="trb-input" id="f-topics" value="'+esc((t.topics||[]).join(','))+'" placeholder="如 cam.001,audio.>"><div class="hint">支持通配符 &gt; 匹配所有子主题；留空将订阅所有通道的全部消息</div></div>' +
		'<div class="trb-fg"><label>本地绑定端口（可选）</label>' +
		'<input class="trb-input" id="f-port" type="number" value="'+(t.bind_local_port||'')+'" placeholder="留空不绑定" min="1" max="65535"><div class="hint">桥接连接成功后是否同时在本地监听此端口</div></div>' +
		'<div class="trb-fg"><div class="trb-tog-row"><label>使用远端 JetStream（订阅持久化消息流）</label>' +
		'<label class="trb-tog"><input type="checkbox" id="f-js" '+(t.use_remote_js?'checked':'')+'>'+
		'<span class="trb-tog-sl"></span></label></div>' +
		'<div class="hint" style="margin-top:4px">连接后订阅远端持久化消息流，需对端开启 JetStream</div></div>';
}

function buildTask(type) {
	var url = val('f-u');
	if (!url) { toast('请填写远程地址', false); return null; }
	if (!/^tcp:\/\//.test(url)) url = 'tcp://' + url;
	var name = val('f-n') || (type === 'pull' ? 'Pull任务' : 'Push任务');
	var tok = val('f-t');
	var topicStr = val('f-topics');
	var topics = topicStr ? topicStr.split(',').map(function(x){return x.trim();}).filter(Boolean) : [];
	var port = +val('f-port') || 0;
	var js = checked('f-js');
	return {name:name, url:url, auth_token:tok, topics:topics, bind_local_port:port, use_remote_js:js};
}

window.editTask = function(type, i) {
	var key = type==='pull'?'remote_pulls':'remote_pushs';
	var t = cfg[key][i];
	var lbl = type==='pull' ? '✏️ 编辑 Pull 任务' : '✏️ 编辑 Push 任务';
	openModal(lbl, taskModalBody(type, t), function() {
		var task = buildTask(type);
		if (!task) return false;
		Object.assign(cfg[key][i], task);
		saveCfg(renderTables);
	});
};

window.delTask = function(type, i) {
	var key = type==='pull'?'remote_pulls':'remote_pushs';
	var t = cfg[key][i];
	if (!confirm('删除任务 "'+t.name+'"？断线后不会再自动重连。')) return;
	cfg[key].splice(i,1);
	saveCfg(renderTables);
};

function addTask(type) {
	var lbl = type==='pull' ? '➕ 新增 Pull 任务' : '➕ 新增 Push 任务';
	openModal(lbl, taskModalBody(type), function() {
		var task = buildTask(type);
		if (!task) return false;
		var key = type==='pull'?'remote_pulls':'remote_pushs';
		(cfg[key] = cfg[key]||[]).push(task);
		saveCfg(renderTables);
	});
}

var THEAD = '<thead><tr><th>名称</th><th>远程地址</th><th>主题</th><th>Token</th><th>JS</th><th>操作</th></tr></thead>';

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
			'<!-- PULL -->' +
			'<div class="trb-section-bar">' +
			'  <div class="trb-section-title">📥 Pull 任务 <span style="font-size:12px;font-weight:400;color:#64748b">（主动向远端拉取数据）</span></div>' +
			'  <button class="trb-btn pri" id="trb-add-pull">➕ 新增 Pull</button>' +
			'</div>' +
			'<div class="trb-card" style="margin-bottom:24px"><div style="overflow-x:auto">' +
			'  <table class="trb-table">'+THEAD+'<tbody id="trb-pull-tb"></tbody></table>' +
			'</div></div>' +

			'<!-- PUSH -->' +
			'<div class="trb-section-bar">' +
			'  <div class="trb-section-title">📤 Push 任务 <span style="font-size:12px;font-weight:400;color:#64748b">（主动向远端推送数据）</span></div>' +
			'  <button class="trb-btn pri" id="trb-add-push">➕ 新增 Push</button>' +
			'</div>' +
			'<div class="trb-card"><div style="overflow-x:auto">' +
			'  <table class="trb-table">'+THEAD+'<tbody id="trb-push-tb"></tbody></table>' +
			'</div></div>' +

			'<div style="background:#f8fafc;border:1px solid #e2e8f0;border-radius:8px;padding:13px 16px;font-size:12px;color:#64748b;margin-top:4px;line-height:1.7">' +
			'  <strong>重连机制：</strong>所有远程任务在连接断开后每 5 秒自动重连，永不放弃。<br>' +
			'  <strong>认证：</strong>连接建立后首先发送 Token 认证帧（通道 0xFF），认证失败则断开。' +
			'</div>';

		el.querySelector('#trb-add-pull').addEventListener('click', function(){ addTask('pull'); });
		el.querySelector('#trb-add-push').addEventListener('click', function(){ addTask('push'); });
		setTimeout(renderTables, 0);
		return el;
	}
});
