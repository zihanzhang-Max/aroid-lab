#pragma once
const char PAGE[] PROGMEM=R"AROID(<!doctype html><html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Aroid 环境监测</title><style>
:root{color-scheme:light dark;--accent:#54856a}*{box-sizing:border-box}body{font:15px system-ui,sans-serif;margin:0;background:#edf1ed;color:#233a2d}main{max-width:850px;margin:auto;padding:18px}h1{font-size:24px;margin:0 0 6px}h2{font-size:17px;margin:18px 0 10px}p{margin:8px 0;color:#52665a;font-size:13px}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:10px}.tile,section{background:white;border:1px solid #dce5dd;border-radius:12px;padding:14px}.tile small{display:block;color:#62776a}.tile strong{display:block;font-size:26px;margin:7px 0 2px;font-variant-numeric:tabular-nums}.unit{font-size:12px;color:#62776a}section{margin-top:12px}button,a.button{background:#38684e;color:white;border:0;border-radius:6px;padding:10px 14px;display:inline-block;text-decoration:none;font:inherit;cursor:pointer}input,select{font:inherit;padding:8px;border:1px solid #bfcfc2;border-radius:6px;width:100%;background:white;color:#233a2d}label{display:block;font-size:13px}label input{margin-top:4px}progress{width:100%;accent-color:var(--accent)}canvas{width:100%;height:180px;display:block}#error{color:#a84330;white-space:pre-wrap}@media(prefers-color-scheme:dark){body{background:#17221b;color:#dce8de}p,.tile small,.unit{color:#a9bdb0}.tile,section,input,select{background:#25372b;border-color:#42574a;color:#dce8de}#error{color:#f4a18e}}
#man{margin-bottom:14px}.mrow{display:flex;align-items:center;gap:8px}.mrow h2,.mrow b{margin:0 auto 0 0}.mrow button{white-space:nowrap;padding:9px 12px}.mrow input{flex:1;min-width:0}.mrow output{width:46px;text-align:center}.mload{border-top:1px solid #849b904a;padding:10px 0}.slider{margin-top:6px}.slider input{padding:0;accent-color:#348859}#man button:disabled{opacity:.45;cursor:default}#offall{background:#a33326}.lit{font-weight:bold;color:#36a26d}.mrow span{font-size:13px}#man button[id^="stop"]{background:#586b71}@media(max-width:410px){main{padding:9px}#man{padding:10px}.mrow{gap:5px}.mrow button{padding:9px 8px}} [hidden]{display:none!important}.tabs{display:flex;padding:4px;gap:4px;background:#82998726;border-radius:12px;margin:16px 0}.tabs button{flex:1;font-weight:600;background:transparent;color:inherit;border-radius:9px}.tabs [aria-selected=true]{color:white;background:#30684c}.tabs button:focus-visible{outline:2px solid #d78c32}#man{margin-top:0}.mload{padding:16px 0}#tip{font-weight:600}#summary{margin:0 0 12px;font-size:14px;font-weight:600}.slider input{min-height:30px}#cause{margin-top:0}
#tiles{grid-template-columns:repeat(2,minmax(0,1fr))}#tiles .tile:nth-child(9){grid-column:1/-1}@media(min-width:710px){#tiles{grid-template-columns:repeat(6,minmax(0,1fr))}#tiles .tile{grid-column:span 2}#tiles .tile:nth-child(9){grid-column:span 2}#tiles .tile:nth-child(1){order:-3}#tiles .tile:nth-child(3){order:-2}#tiles .tile:nth-child(5){order:-1}}
</style></head><body><main><h1>Aroid · 微环境监测</h1><p>V0.6.0-rc1 / AL-001 · 本地手动控制</p><p id="status">正在连接设备…</p><nav class="tabs" role="tablist" aria-label="设备功能"><button role="tab" id="tEnv" aria-controls="env" aria-selected="true">环境监测</button><button role="tab" id="tMan" aria-controls="man" aria-selected="false" tabindex="-1">手动控制</button></nav><div role="tabpanel" id="env" aria-labelledby="tEnv"><p id="summary" hidden></p><p id="muxStatus">PCA9548A / CH0 箱内 · CH1 箱外 · CH2 光照</p><p id="calnote"></p><div id="error" role="status"></div><div class="grid" id="tiles"></div><section><h2>今日估算 DLI</h2><div id="daily">—</div><progress id="progress" value="0" max="100"></progress><p id="coverage">等待时钟同步。</p><p>光照按固定光谱系数估算；断电、故障与未同步时段不计入累计。</p></section><section><h2>历史监测（最近24小时内最多288点）</h2><select id="metric"><option value="1">箱内温度 ℃</option><option value="8">箱外温度 ℃</option><option value="2">箱内湿度 %</option><option value="9">箱外湿度 %</option><option value="6">箱内 VPD kPa</option><option value="11">箱外 VPD kPa</option><option value="7">箱内露点 ℃</option><option value="5">光照强度 lux</option></select><canvas id="chart"></canvas><p id="historyNote">每5分钟记录一个瞬时值；历史缓存重启后清空。</p><a class="button" href="/history.csv">导出 CSV</a></section><section><h2>养护配方（试验参数，仅展示）</h2><form id="settings"><div class="grid"><label>Lux / PPFD 系数<input name="factor" type="number" min="10" max="300" step="0.1" required></label><label>每日目标 DLI<input name="dli" type="number" min="0.1" max="20" step="0.1" required></label><label>白天目标温度 ℃<input name="day" type="number" min="15" max="35" step="0.1" required></label><label>夜间目标温度 ℃<input name="night" type="number" min="10" max="35" step="0.1" required></label><label>目标 VPD kPa<input name="vpd" type="number" min="0.1" max="3" step="0.1" required></label><label>光周期 h<input name="hours" type="number" min="1" max="23" step="0.1" required></label></div><p id="recipe"></p><button>保存参数</button> <span id="saved"></span></form></section></div><section id="man" role="tabpanel" aria-labelledby="tMan" hidden>
<div class="mrow"><h2>设备开关</h2><button type="button" id="offall">全部关闭</button></div>
<p>请现场确认实际运行状态。灯和排风扇关页后继续运行。</p>
<p id="tip" role="status">正在读取控制器…</p><div id="loads"></div>
<p id="cause"></p><p>加湿最长 120 秒，加热最长 60 秒，两者互锁。控制页心跳中断 12 秒会停止两者。百分比为占空比。PTC 风扇须独立运行。</p>
</section>
</main><script>
const $=id=>document.getElementById(id),fields=[['ti', '箱内温度', '℃'], ['to_cal', '箱外温度', '℃'], ['hi', '箱内湿度', '%'], ['ho_cal', '箱外湿度', '%'], ['vpd', '箱内 VPD', 'kPa'], ['vpd_out_cal', '箱外 VPD', 'kPa'], ['dew', '箱内露点', '℃'], ['lux', '光照强度', 'lux'], ['ppfd', '估算 PPFD', 'μmol/m²/s']];
$('tiles').innerHTML=fields.map(([k,n,u])=>`<div class="tile"><small>${n}</small><strong id="${k}">—</strong><span class="unit">${u}</span></div>`).join('');let initialized=false,points=[],zone=28800;
const form=$('settings'),mapping={factor:'factor',dli:'targetDli',day:'day',night:'night',vpd:'targetVpd',hours:'hours'};
function recipe(){let t=+form.elements.day.value,v=+form.elements.vpd.value,d=+form.elements.dli.value,h=+form.elements.hours.value;let rh=(1-v/(.6108*Math.exp(17.27*t/(t+237.3))))*100;$('recipe').textContent=`白天理论湿度 ${rh.toFixed(1)}% · 目标平均 PPFD ${(d/(h*.0036)).toFixed(1)}（仅参考）`;}
form.oninput=recipe;
form.onsubmit=async e=>{e.preventDefault();try{let r=await fetch('/api/config',{method:'POST',body:new URLSearchParams(new FormData(form))});if(!r.ok)throw Error('参数保存失败');$('saved').textContent='已保存';await refresh()}catch(e){$('saved').textContent=e.message}};
async function refresh(){try{let q=await fetch('/api/state',{cache:'no-store'});if(!q.ok)throw Error('读取失败');let s=await q.json();zone=s.tz;if(!s.epoch){await fetch('/api/time',{method:'POST',body:new URLSearchParams({epoch:Math.floor(Date.now()/1000)})});}for(const [k] of fields)$(k).textContent=s[k]==null?'—':s[k].toFixed(k==='lux'||k==='ppfd'?0:k.startsWith('vpd')?3:2);let cloud=s.cloudConfigured?(s.cloudConnected?'云端已连接':'云端待连接'):'云端未配置';$('status').textContent=(s.epoch?'设备在线 · '+new Date((s.epoch+s.tz)*1000).toISOString().slice(0,19).replace('T',' ')+'（设备本地时间）':'设备在线 · 正在同步时钟')+' · '+cloud;$('calnote').textContent=s.cal_range===1?'':s.cal_range===0?'箱外温湿度超出校正范围，读数仅供参考':'箱外读数暂不可用';let errors=[];$('muxStatus').textContent=`PCA9548A 0x70：${s.mux?'正常':'异常'} · 最近采样 ${(s.ageMs/1000).toFixed(1)} 秒前`;if(!s.mux)errors.push('复用器或I²C总线异常：检查3.3V、GND、SDA/SCL及地址');if(s.ti==null)errors.push('CH0 箱内 SHT30 (0x44) 无有效数据');if(s.to==null)errors.push('CH1 箱外 SHT30 (0x44) 无有效数据');if(s.lux==null)errors.push('CH2 BH1750 (0x23) 无有效数据或超量程');$('error').textContent=errors.join('\n');$('daily').textContent=s.dli==null?'等待有效光照累计':`${s.dli.toFixed(3)} / ${s.targetDli.toFixed(1)} mol/m²/day`;$('progress').value=s.dli==null?0:Math.min(100,s.dli/s.targetDli*100);$('coverage').textContent=`当日有效积分时长 ${(s.coverage/3600).toFixed(2)} 小时（非开灯时长）`;if(!initialized){for(let k in mapping)form.elements[k].value=s[mapping[k]];initialized=true;recipe()}}catch(e){$('status').textContent='设备连接中断，显示值可能过期';$('error').textContent=e.message}}
function draw(){let c=$('chart'),w=c.clientWidth,h=c.clientHeight,dpr=devicePixelRatio||1;c.width=w*dpr;c.height=h*dpr;let ctx=c.getContext('2d');ctx.scale(dpr,dpr);let j=+$('metric').value;let rows=points.filter(p=>p[0]>0);let vals=rows.map(p=>p[j]).filter(v=>v!=null);ctx.font='11px system-ui';ctx.fillStyle=getComputedStyle(document.body).color;ctx.strokeStyle=ctx.fillStyle;if(!vals.length){ctx.fillText('等待有效历史数据',10,25);return}let mn=Math.min(...vals),mx=Math.max(...vals);if(mx===mn){mn-=1;mx+=1}let l=44,r=w-12,t=10,b=h-26;for(let i=0;i<4;i++){let y=t+(b-t)*i/3;ctx.globalAlpha=.18;ctx.beginPath();ctx.moveTo(l,y);ctx.lineTo(r,y);ctx.stroke();ctx.globalAlpha=1;ctx.fillText((mx-(mx-mn)*i/3).toFixed(1),2,y+4)}let start=rows[0][0],end=rows[rows.length-1][0],span=Math.max(1,end-start);ctx.strokeStyle='#57916b';ctx.lineWidth=2;ctx.beginPath();let pen=false,prev=0;for(let p of rows){if(p[j]==null){pen=false;continue}let x=l+(r-l)*(p[0]-start)/span,y=b-(b-t)*(p[j]-mn)/(mx-mn);if(!pen||p[0]-prev>600){ctx.moveTo(x,y)}else ctx.lineTo(x,y);pen=true;prev=p[0]}ctx.stroke();if(vals.length===1){let p=rows.find(p=>p[j]!=null);ctx.beginPath();ctx.arc(l+(r-l)*(p[0]-start)/span,b-(b-t)*(p[j]-mn)/(mx-mn),3,0,Math.PI*2);ctx.fill()}let fmt=e=>new Date((e+zone)*1000).toISOString().slice(11,16);ctx.fillText(fmt(start),l,b+18);ctx.textAlign='right';ctx.fillText(fmt(end),r,b+18);ctx.textAlign='left';}
async function loadHistory(){try{let r=await fetch('/api/history',{cache:'no-store'});if(r.ok){points=await r.json();draw();$('historyNote').textContent=`已缓存 ${points.length} 点；未同步时钟的记录不绘图。每5分钟记录一个瞬时值，重启后清空。`}}catch(e){$('historyNote').textContent='历史数据读取失败'}}$('metric').onchange=draw;window.addEventListener('resize',draw);refresh();loadHistory();setInterval(refresh,2000);setInterval(loadHistory,30000);
</script><script>(()=>{
const get=id=>document.getElementById(id),rows=[['L','植物灯',100],['F','排风扇'],['M','加湿器'],['H','PTC 加热',10]];
get('loads').innerHTML=rows.map(([k,n,v])=>`<div class="mload"><div class="mrow"><b>${n}</b><span id="read${k}">—</span><button id="run${k}" disabled>开启</button><button id="stop${k}" disabled>关闭</button></div>${v?`<div class="mrow slider"><input type="range" id="set${k}" aria-label="${n}占空比" min="1" max="100" value="${v}" disabled><output id="pct${k}">${v}%</output><button id="apply${k}" disabled>应用</button></div>`:''}</div>`).join('');
let active=false,watch=false,revision=0;
const tabs=[get('tEnv'),get('tMan')];
function select(i){
 tabs.forEach((t,j)=>{t.setAttribute('aria-selected',String(i===j));t.tabIndex=i===j?0:-1;get(t.getAttribute('aria-controls')).hidden=i!==j});
 if(i===0)requestAnimationFrame(draw);
}
tabs.forEach((t,i)=>{t.onclick=()=>select(i);t.onkeydown=e=>{if(['ArrowRight','ArrowLeft','Home','End'].includes(e.key)){e.preventDefault();let j=e.key==='Home'?0:e.key==='End'?1:1-i;select(j);tabs[j].focus()}}});
const tell=s=>get('tip').textContent=s;
function render(s){
 if(s)active=!!s.canWrite;
 const running=rows.filter(([k])=>s&&s[k]).map(([k,n,v])=>n+(v?' '+s[k]+'%':''));
 get('summary').hidden=!!s&&!running.length;
 get('summary').textContent=s?'已下发开启指令 · '+running.join(' / '):'设备输出状态未知';
 if(s)tell(active?'调节滑块后按开启或应用':'仅查看 · 请连接 Aroid-Monitor 热点并打开 192.168.4.1');
 if(s&&!s.H&&!s.M)watch=false;
 const usable=s&&s.ready&&active;
 get('offall').disabled=!active;
 for(const [k,n,v] of rows){
  let lock=k==='H'&&!s?.heater, on=s?.[k]>0, rem=k==='H'?s?.hLeft:k==='M'?s?.mLeft:0;
  let blocked=(k==='H'&&(!s?.safeT||s?.M))||(k==='M'&&s?.H);
  get('read'+k).textContent=!s?'未知':!s.ready?'故障':lock?'硬件未启用':on?((v?s[k]+'%':'已开')+(rem?' · '+rem+' s':'')):(blocked?'联锁中':'已关');
  get('read'+k).classList.toggle('lit',!!on);
  get('run'+k).disabled=!usable||on||lock||!!blocked;
  get('stop'+k).disabled=!usable||!on;
  if(v){
    const fixed=k==='L'&&!s?.pwm;
    get('set'+k).disabled=!usable||lock||fixed||!!blocked;
    get('apply'+k).disabled=get('set'+k).disabled||!on;
    if(fixed&&s){get('setL').value=100;get('pctL').textContent='100%'}
  }
 }
 get('cause').textContent=s?(s.ready?s.note:'硬件初始化失败，输出已锁定'):'设备连接中断，输出状态未知';
}
async function command(k,v){
 const rev=++revision;
 try{
 const r=await fetch('/api/manual',{method:'POST',headers:{'X-Aroid-Action':'manual'},body:new URLSearchParams({k,v}),signal:AbortSignal.timeout(4000)});
 if(rev!==revision)return;
 if(r.status===403){active=watch=false;render(null);tell('请连接 Aroid-Monitor 热点并打开 192.168.4.1');return}
 if(!r.ok){tell('指令未执行，请检查互锁和传感器');return}
 const s=await r.json();if(rev!==revision)return;
 watch=!!(s.H||s.M);render(s);
 }catch(e){if(rev===revision){render(null);tell('未收到确认，请检查设备或切断负载电源')}}
}
get('offall').onclick=()=>command('X',0);
for(const [k,n,v] of rows){
 const send=()=>{const target=v?Number(get('set'+k).value):100;
 if(k==='H'&&!confirm('确认独立过温保护就绪且 PTC 风扇已运转，现场监护并输出 '+target+'%？'))return;
 command(k,target)};
 get('run'+k).onclick=send;
 get('stop'+k).onclick=()=>command(k,0);
 if(v){get('apply'+k).onclick=send;get('set'+k).oninput=e=>get('pct'+k).textContent=e.target.value+'%'}
}
async function poll(){
 if(active&&watch&&!document.hidden){await command('B',0);return}
 const rev=revision;
 try{const r=await fetch('/api/manual',{cache:'no-store',signal:AbortSignal.timeout(4000)});const s=await r.json();
 if(rev===revision){render(s)}
 }catch(e){if(rev===revision)render(null)}
}
render(null);(async function loop(){await poll();setTimeout(loop,2500)})();
})();
</script></body></html>)AROID";
