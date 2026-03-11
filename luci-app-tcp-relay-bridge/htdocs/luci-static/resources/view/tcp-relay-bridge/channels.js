'use strict';
'require view';

var CSS_ID = 'trb-css';
var TRB_CSS = `
.trb-wrap{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',sans-serif}
.trb-card{background:#fff;border:1px solid #dde;border-radius:8px;margin-bottom:14px;overflow:hidden;box-shadow:0 1px 3px rgba(0,0,0,.07)}
.trb-table{width:100%;border-collapse:collapse}
.trb-table th{padding:9px 14px;text-align:left;font-size:11px;font-weight:600;text-transform:uppercase;letter-spacing:.04em;color:#64748b;border-bottom:2px solid #e2e8f0;white-space:nowrap}
.trb-table td{padding:11px 14px;border-bottom:1px solid #f1f5f9;font-size:13px;vertical-align:middle}
.trb-table tbody tr:last-child td{border-bottom:none}
.trb-table tbody tr:hover td{background:#f8fafc}
.trb-badge{display:inline-flex;align-items:center;padding:2px 8px;border-radius:999px;font-size:11px;font-weight:600;margin:1px}
.trb-badge.blue{background:#dbeafe;color:#1d4ed8}
.trb-badge.gray{background:#f1f5f9;color:#64748b}
.trb-btn{display:inline-flex;align-items:center;gap:4px;padding:6px 13px;border-radius:6px;font-size:12px;font-weight:500;cursor:pointer;border:1px solid transparent;transition:all .15s;outline:none}
.trb-btn:active{transform:scale(.97)}
.trb-btn.pri{background:#3b82f6;color:#fff;border-color:#3b82f6}.trb-btn.pri:hover{background:#2563eb}
.trb-btn.danger{background:#ef4444;color:#fff}.trb-btn.danger:hover{background:#dc2626}
.trb-btn.ghost{background:#fff;color:#374151;border-color:#d1d5db}.trb-btn.ghost:hover{background:#f9fafb}
.trb-btn.sm{padding:3px 8px;font-size:11px}
.trb-overlay{display:none;position:fixed;inset:0;background:rgba(0,0,0,.5);z-index:9000;align-items:center;justify-content:center;padding:16px}
.trb-overlay.open{display:flex}
.trb-modal{background:#fff;border-radius:10px;box-shadow:0 20px 60px rgba(0,0,0,.25);width:100%;max-width:480px;max-height:90vh;overflow-y:auto}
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
.trb-empty{text-align:center;padding:28px;color:#94a3b8;font-size:13px}
.trb-toast{position:fixed;bottom:20px;right:20px;z-index:9999;padding:10px 16px;border-radius:8px;color:#fff;font-size:13px;font-weight:500;box-shadow:0 4px 20px rgba(0,0,0,.2)}
.trb-info-box{background:#eff6ff;border:1px solid #bfdbfe;border-radius:6px;padding:12px 14px;font-size:12px;color:#1d4ed8;margin-bottom:14px;line-height:1.6}
`;
function ensureCSS() { if (!document.getElementById(CSS_ID)) { var s=document.createElement('style');s.id=CSS_ID;s.textContent=TRB_CSS;document.head.appendChild(s); } }
function apiURL(a) { var p=window.location.pathname.split('/'); p[p.length-1]='api'; return p.join('/')+'/'+a; }
function toast(msg, ok) { var el=document.createElement('div');el.className='trb-toast';el.style.background=ok!==false?'#16a34a':'#ef4444';el.textContent=msg;document.body.appendChild(el);setTimeout(function(){el.remove();},2500); }
function esc(s){ return String(s||'').replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;'); }
function val(id){ var e=document.getElementById(id); return e?e.value.trim():''; }
function hex2(n){ return '0x'+Number(n).toString(16).padStart(2,'0').toUpperCase(); }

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

function saveCfg() {
	fetch(apiURL('set_config'),{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(cfg)})
		.then(function(r){return r.json();})
		.then(function(res){
			if(res.ok){toast('✅ 已保存');renderTable();}
			else toast('❌ 保存失败: '+(res.error||''),false);
		}).catch(function(e){toast('❌ '+e.message,false);});
}

function renderTable() {
	var tb = document.getElementById('trb-ch-tb');
	if (!tb) return;
	var maps = (cfg && cfg.channel_mappings) || [];
	if (!maps.length) {
		tb.innerHTML = '<tr><td colspan="4" class="trb-empty">暂无通道映射，点击「新增映射」添加</td></tr>';
		return;
	}
	tb.innerHTML = maps.map(function(m, i) {
		var pfxs = (m.topic_prefix||[]).map(function(p){ return '<span class="trb-badge blue">'+esc(p)+'</span>'; }).join(' ') || '<span class="trb-badge gray">无</span>';
		return '<tr>' +
			'<td><code style="background:#e2e8f0;padding:2px 8px;border-radius:4px;font-size:12px">'+hex2(m.id)+'</code></td>' +
			'<td><strong>'+esc(m.name)+'</strong></td>' +
			'<td>'+pfxs+'</td>' +
			'<td><div style="display:flex;gap:6px">' +
			'<button class="trb-btn ghost sm" onclick="editCh('+i+')">✏️ 编辑</button>' +
			'<button class="trb-btn danger sm" onclick="delCh('+i+')">🗑️</button>' +
			'</div></td>' +
			'</tr>';
	}).join('');
}

window.editCh = function(i) {
	var m = cfg.channel_mappings[i];
	openModal('✏️ 编辑通道映射',
		'<div class="trb-row2">' +
		'  <div class="trb-fg"><label>通道 ID（十六进制）</label><input class="trb-input" id="f-id" value="'+m.id.toString(16).padStart(2,'0').toUpperCase()+'" maxlength="2" style="text-transform:uppercase"><div class="hint">范围 01~FE，FF 系统保留</div></div>' +
		'  <div class="trb-fg"><label>通道名称</label><input class="trb-input" id="f-n" value="'+esc(m.name)+'"></div>' +
		'</div>' +
		'<div class="trb-fg"><label>主题前缀（逗号分隔）</label><input class="trb-input" id="f-pfx" value="'+esc((m.topic_prefix||[]).join(','))+'"><div class="hint">以该前缀开头的主题会路由到此通道</div></div>',
		function(){
			var id=parseInt(val('f-id'),16), name=val('f-n'), pfx=val('f-pfx');
			if(!id||id===0xFF||id>0xFE){toast('通道ID无效（01~FE）',false);return false;}
			if(!name){toast('请填写名称',false);return false;}
			var pfxArr = pfx?pfx.split(',').map(function(x){return x.trim();}).filter(Boolean):[];
			Object.assign(cfg.channel_mappings[i],{id:id,name:name,topic_prefix:pfxArr});
			saveCfg();
		}
	);
};

window.delCh = function(i) {
	if(!confirm('删除通道映射 "'+cfg.channel_mappings[i].name+'"？'))return;
	cfg.channel_mappings.splice(i,1);
	saveCfg();
};

function addChannel() {
	openModal('➕ 新增通道映射',
		'<div class="trb-info-box">通道映射定义主题前缀与协议通道ID的对应关系。<br>客户端根据发布主题自动路由到对应通道。</div>' +
		'<div class="trb-row2">' +
		'  <div class="trb-fg"><label>通道 ID（十六进制）</label><input class="trb-input" id="f-id" placeholder="如 05" maxlength="2" style="text-transform:uppercase"><div class="hint">范围 01~FE，FF 为认证通道保留</div></div>' +
		'  <div class="trb-fg"><label>通道名称</label><input class="trb-input" id="f-n" placeholder="如 传感器数据"></div>' +
		'</div>' +
		'<div class="trb-fg"><label>主题前缀（逗号分隔）</label><input class="trb-input" id="f-pfx" placeholder="如 sensor,data,imu"><div class="hint">主题以该前缀开头时路由到此通道</div></div>',
		function(){
			var id=parseInt(val('f-id'),16), name=val('f-n'), pfx=val('f-pfx');
			if(!id||id===0xFF||id>0xFE){toast('通道ID无效（十六进制 01~FE）',false);return false;}
			if(!name){toast('请填写通道名称',false);return false;}
			var pfxArr = pfx?pfx.split(',').map(function(x){return x.trim();}).filter(Boolean):[];
			(cfg.channel_mappings=cfg.channel_mappings||[]).push({id:id,name:name,topic_prefix:pfxArr});
			saveCfg();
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
			'  <button class="trb-btn pri" id="trb-add-ch-btn">➕ 新增映射</button>' +
			'</div>' +
			'<div class="trb-card"><div style="overflow-x:auto">' +
			'  <table class="trb-table"><thead><tr>' +
			'    <th>通道 ID</th><th>名称</th><th>主题前缀</th><th>操作</th>' +
			'  </tr></thead>' +
			'  <tbody id="trb-ch-tb"></tbody></table>' +
			'</div></div>' +
			'<div style="background:#f8fafc;border:1px solid #e2e8f0;border-radius:8px;padding:14px 16px;font-size:12px;color:#64748b;margin-top:4px">' +
			'  <strong>协议帧格式：</strong> [1B 通道ID][4B 总长度][1B 主题长度][N B 主题][M B 数据]<br>' +
			'  通道 <code>0xFF</code> 为认证保留，<code>0x01~0xFE</code> 可自定义，未匹配主题默认路由到 <code>0x01</code>' +
			'</div>';
		el.querySelector('#trb-add-ch-btn').addEventListener('click', addChannel);
		setTimeout(renderTable, 0);
		return el;
	}
});
