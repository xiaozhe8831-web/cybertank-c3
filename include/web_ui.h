#pragma once

#include <pgmspace.h>

static const char kWebUiHtml[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<title>CyberTank C3</title>
<style>
:root{--bg:#060b18;--card:#0c1528;--bd:#143852;--cy:#00f5ff;--pk:#ff2aa8;--am:#ffb830;--tx:#dff8ff;--dim:#6aa3b8;--ok:#3dff82}
*{box-sizing:border-box;margin:0;padding:0;-webkit-tap-highlight-color:transparent}
body{background:radial-gradient(circle at 50% 0%,#0f2242 0%,var(--bg) 62%);color:var(--tx);font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;padding:14px;min-height:100vh}
.wrap{max-width:440px;margin:0 auto;display:flex;flex-direction:column;gap:12px}
header{display:flex;justify-content:space-between;align-items:center;border-bottom:1px solid var(--bd);padding-bottom:10px}
.logo{font-size:18px;font-weight:700;letter-spacing:1.5px;color:var(--cy);text-shadow:0 0 10px rgba(0,245,255,.45)}
.badge{font-size:11px;padding:3px 8px;border:1px solid var(--bd);border-radius:999px;color:var(--dim)}
.badge.ok{color:var(--ok);border-color:rgba(61,255,130,.35)}
.card{background:rgba(12,21,40,.92);border:1px solid var(--bd);border-radius:12px;padding:12px;box-shadow:0 0 20px rgba(0,0,0,.35)}
.sec{font-size:11px;color:var(--dim);letter-spacing:1px;margin-bottom:8px;text-transform:uppercase}
.stats{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;text-align:center}
.st{background:#081020;border:1px solid rgba(0,245,255,.15);border-radius:8px;padding:8px 4px}
.st b{display:block;font-size:15px;color:var(--cy)}
.st span{font-size:10px;color:var(--dim)}
.scenes{display:grid;grid-template-columns:repeat(4,1fr);gap:6px}
.sbtn{font-size:12px;padding:10px 4px;border-radius:9px;border:1px solid var(--bd);background:#081020;color:var(--tx)}
.sbtn.on{border-color:var(--cy);background:var(--cy);color:#04101a;box-shadow:0 0 10px rgba(0,245,255,.4)}
.acts{display:grid;grid-template-columns:1fr 1fr;gap:8px}
button{font-family:inherit;font-size:13px;font-weight:700;border-radius:10px;padding:11px 8px;cursor:pointer;border:1px solid var(--cy);background:rgba(0,245,255,.1);color:var(--cy);transition:.15s}
button:active{transform:scale(.97);background:rgba(0,245,255,.25)}
button.pk{border-color:var(--pk);color:var(--pk);background:rgba(255,42,168,.1)}
button.am{border-color:var(--am);color:var(--am);background:rgba(255,184,48,.1)}
.themes{display:grid;grid-template-columns:repeat(5,1fr);gap:6px}
.tbtn{font-size:10px;padding:8px 2px;border-radius:8px;border:1px solid var(--bd);background:#081020;color:var(--dim)}
.tbtn.on{border-color:var(--cy);color:#04101a;background:var(--cy);box-shadow:0 0 10px rgba(0,245,255,.4)}
.row{display:flex;justify-content:space-between;align-items:center;gap:10px;margin:8px 0;font-size:13px}
input[type=range]{flex:1;accent-color:var(--cy)}
select,input[type=text],input[type=password],input[type=number]{width:100%;background:#081020;border:1px solid var(--bd);border-radius:8px;color:var(--tx);padding:8px 10px;font-family:inherit;font-size:13px}
.sw{display:flex;gap:10px}
.sw label{flex:1;display:flex;align-items:center;gap:6px;background:#081020;border:1px solid var(--bd);border-radius:8px;padding:8px 10px;font-size:12px;cursor:pointer}
.sw input{accent-color:var(--cy)}
.grid2{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin-top:8px}
.save{width:100%;margin-top:10px;padding:10px}
.toast{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:#071324;border:1px solid var(--cy);color:var(--cy);padding:7px 14px;border-radius:999px;font-size:12px;opacity:0;pointer-events:none;transition:.2s}
.toast.show{opacity:1}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div class="logo">CYBERTANK//C3</div>
    <div id="netBadge" class="badge">SYNC...</div>
  </header>

  <div class="card">
    <div class="stats">
      <div class="st"><b id="sTime">--:--</b><span>CLOCK</span></div>
      <div class="st"><b id="sWeather">CLR 24C</b><span>WEATHER</span></div>
      <div class="st"><b id="sHum">62%</b><span>HUMIDITY</span></div>
    </div>
  </div>

  <div class="card">
    <div class="sec">Scene Switcher</div>
    <div class="scenes" id="scenes">
      <button class="sbtn" data-s="0" onclick="setCfg({scene:0})">鲨鱼鱼缸</button>
      <button class="sbtn" data-s="1" onclick="setCfg({scene:1})">天气看板</button>
      <button class="sbtn" data-s="2" onclick="setCfg({scene:2})">烟花孔明灯</button>
      <button class="sbtn" data-s="3" onclick="setCfg({scene:3})">矩阵时钟</button>
    </div>
  </div>

  <div class="card">
    <div class="sec">Quick Actions</div>
    <div class="acts">
      <button onclick="act('feed')">+ 投喂 FEED</button>
      <button class="pk" onclick="act('knock')">! 敲缸 KNOCK</button>
      <button class="pk" onclick="act('firework')">* 放烟花 BURST</button>
      <button class="am" onclick="act('lantern')">^ 放孔明灯</button>
    </div>
  </div>

  <div class="card">
    <div class="sec">Neon Theme & Parameters</div>
    <div class="themes" id="themes">
      <button class="tbtn" data-t="0" onclick="setCfg({theme:0})">CYBER</button>
      <button class="tbtn" data-t="1" onclick="setCfg({theme:1})">TOKYO</button>
      <button class="tbtn" data-t="2" onclick="setCfg({theme:2})">MATRIX</button>
      <button class="tbtn" data-t="3" onclick="setCfg({theme:3})">ABYSS</button>
      <button class="tbtn" data-t="4" onclick="setCfg({theme:4})">SUNSET</button>
    </div>

    <div class="row" style="margin-top:14px">
      <span>鱼群 <b id="vFish">5</b></span>
      <input id="rFish" type="range" min="1" max="10" value="5" oninput="vFish.textContent=this.value" onchange="setCfg({fishCount:+this.value})">
    </div>
    <div class="row">
      <span>亮度 <b id="vBright">85</b>%</span>
      <input id="rBright" type="range" min="10" max="100" value="85" oninput="vBright.textContent=this.value" onchange="setCfg({brightness:+this.value})">
    </div>
    <div class="row">
      <span>天气特效</span>
      <select id="selW" style="max-width:170px" onchange="setCfg({weatherMode:+this.value})">
        <option value="0">自动联动 (Open-Meteo)</option>
        <option value="1">晴朗 Clear</option>
        <option value="2">多云 Cloudy</option>
        <option value="3">赛博细雨 Rain</option>
        <option value="4">雷暴 Storm</option>
        <option value="5">飘雪 Snow</option>
      </select>
    </div>
    <div class="sw" style="margin-top:10px">
      <label><input id="cHud" type="checkbox" onchange="setCfg({showHud:this.checked})"> HUD 叠加</label>
      <label><input id="cGlitch" type="checkbox" onchange="setCfg({glitchFx:this.checked})"> Glitch 故障</label>
    </div>
  </div>

  <div class="card">
    <div class="sec">Wi-Fi & Weather Location</div>
    <div style="display:flex;flex-direction:column;gap:8px">
      <input id="nSsid" type="text" placeholder="Wi-Fi SSID">
      <input id="nPass" type="password" placeholder="Wi-Fi 密码（留空则保持不变）">
    </div>
    <div class="grid2">
      <input id="nLat" type="number" step="0.0001" placeholder="纬度 Lat">
      <input id="nLon" type="number" step="0.0001" placeholder="经度 Lon">
    </div>
    <div class="row">
      <span>时区偏移 (UTC)</span>
      <input id="nTz" type="number" min="-12" max="14" style="max-width:90px">
    </div>
    <button class="save" onclick="saveNet()">保存并重连</button>
    <div id="ipHint" style="font-size:11px;color:var(--dim);margin-top:8px;text-align:center"></div>
  </div>
</div>
<div id="toast" class="toast">OK</div>

<script>
const $=id=>document.getElementById(id);
let netDirty=false;
function toast(m){const t=$('toast');t.textContent=m;t.classList.add('show');clearTimeout(t._h);t._h=setTimeout(()=>t.classList.remove('show'),1800)}
function applyState(s){
  $('sTime').textContent=s.time||'--:--';
  $('sWeather').textContent=`${s.weather} ${Math.round(s.temp)}C`;
  $('sHum').textContent=`${Math.round(s.humidity||0)}%`;
  const b=$('netBadge');
  b.textContent=s.wifiConnected?'WIFI OK':(s.apActive?'AP MODE':'OFFLINE');
  b.className='badge'+(s.wifiConnected?' ok':'');
  $('ipHint').textContent=`IP: ${s.ip}  |  FEED: ${s.feedCount}  |  FW: ${s.launchCount||0}`;
  document.querySelectorAll('.sbtn').forEach(el=>el.classList.toggle('on',+el.dataset.s===s.scene));
  document.querySelectorAll('.tbtn').forEach(el=>el.classList.toggle('on',+el.dataset.t===s.theme));
  $('rFish').value=s.fishCount;$('vFish').textContent=s.fishCount;
  $('rBright').value=s.brightness;$('vBright').textContent=s.brightness;
  $('selW').value=s.weatherMode;
  $('cHud').checked=!!s.showHud;
  $('cGlitch').checked=!!s.glitchFx;
  if(!netDirty){
    $('nSsid').value=s.ssid||'';
    $('nLat').value=s.lat;$('nLon').value=s.lon;$('nTz').value=s.tz;
  }
}
async function poll(){try{const r=await fetch('/api/state');applyState(await r.json())}catch(e){}}
async function act(cmd){
  const labels={feed:'已投喂霓虹饲料',knock:'咚！敲击玻璃',firework:'烟花升空！',lantern:'孔明灯已放飞'};
  try{
    const r=await fetch('/api/action',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({cmd})});
    applyState(await r.json());
    toast(labels[cmd]||'OK');
  }catch(e){toast('请求失败')}
}
async function setCfg(patch){
  try{
    const r=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(patch)});
    applyState(await r.json());
    toast('已切换并保存');
  }catch(e){toast('保存失败')}
}
async function saveNet(){
  const body={ssid:$('nSsid').value.trim(),pass:$('nPass').value,lat:+$('nLat').value,lon:+$('nLon').value,tz:+$('nTz').value};
  try{
    const r=await fetch('/api/network',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});
    const j=await r.json();
    netDirty=false;$('nPass').value='';
    toast(j.msg||'已保存，正在重连');
  }catch(e){toast('网络配置失败')}
}
['nSsid','nPass','nLat','nLon','nTz'].forEach(id=>$(id).addEventListener('input',()=>netDirty=true));
poll();setInterval(poll,4000);
</script>
</body>
</html>)rawliteral";
