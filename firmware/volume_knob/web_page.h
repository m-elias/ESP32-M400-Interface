// The knob's web pages: Knob (status), Settings, Update. Same look as the soundboard:
// its stylesheet (web_styles.h, a copy kept identical by tests/host/run.sh) and tab bar.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "config.h"

// Shared <head> and tab bar. The script keeps the soundboard's helpers: the "lost contact"
// banner and the − / + buttons on number fields.
#define KNOB_HEAD(title) \
  "<!DOCTYPE html><html lang='en'><head><meta charset='UTF-8'>" \
  "<meta name='viewport' content='width=device-width, initial-scale=1.0'><meta name='theme-color' content='#111827'>" \
  "<title>" title "</title><link rel='stylesheet' href='/touch.css?v=" FW_VERSION "'>" \
  "<script>" \
  "const $=id=>document.getElementById(id);" \
  "function lostContact(on){let b=$('lostBanner');if(!on&&!b)return;" \
  "if(!b){b=document.createElement('div');b.id='lostBanner';b.className='status error';" \
  "b.style.cssText='position:sticky;top:0;z-index:9';" \
  "b.textContent='Lost contact with the knob. Retrying\u2026';document.body.prepend(b);}" \
  "b.style.display=on?'block':'none';}" \
  "{const f=window.fetch;window.fetch=async(u,o={})=>{" \
  "if(!o.signal)o={...o,signal:AbortSignal.timeout(6000)};let r;" \
  "try{r=await f(u,o);}catch(e){lostContact(true);throw e;}lostContact(false);return r;};}" \
  "function msg(t,ok){const m=$('msg');m.textContent=t;m.className='status '+(ok?'success':'error');m.style.display='block';window.scrollTo(0,0);}" \
  "async function post(url,body){try{const r=await fetch(url,{method:'POST',body});const t=await r.text();msg(t,r.ok);return r.ok;}" \
  "catch(e){msg('No answer from the knob',false);return false;}}" \
  "function steppers(){document.querySelectorAll('input[type=number]:not(.stepped)').forEach(inp=>{" \
  "inp.classList.add('stepped');const w=document.createElement('div');w.className='stepper';" \
  "inp.parentNode.insertBefore(w,inp);const dn=document.createElement('button'),up=document.createElement('button');" \
  "dn.type=up.type='button';dn.textContent='\u2212';up.textContent='+';w.append(dn,inp,up);" \
  "const step=d=>{const s=parseFloat(inp.step)||1,mn=inp.min===''?-1e9:+inp.min,mx=inp.max===''?1e9:+inp.max;" \
  "let v=inp.value===''?0:parseFloat(inp.value);v=Math.min(mx,Math.max(mn,Math.round((v+d*s)/s)*s));inp.value=+v.toFixed(3);};" \
  "dn.onclick=()=>step(-1);up.onclick=()=>step(1);});}" \
  "document.addEventListener('DOMContentLoaded',()=>{steppers();" \
  "const T=[['/','Knob'],['/settings','Settings'],['/update','Update']];" \
  "const n=document.createElement('nav');n.className='tabbar';" \
  "n.innerHTML='<div class=\"tabs\">'+T.map(t=>'<a href=\"'+t[0]+'\"'+(t[0]==location.pathname?' class=\"on\"':'')+'>'+t[1]+'</a>').join('')+'</div>';" \
  "document.body.prepend(n);});" \
  "function db(t){if(t===null||t===undefined)return'\u2014';if(t==='INF')return'\u2212\u221e dB';" \
  "return(t/10).toFixed(t%10?1:0).replace('-','\u2212')+' dB';}" \
  "function sigHtml(r){if(!r)return '\u2014';" \
  "const L=r>=-55?['Excellent','#27ae60']:r>=-67?['Good','#7cb342']:r>=-75?['Weak','#f39c12']:['Poor','#e74c3c'];" \
  "const w=Math.max(5,Math.min(100,(r+90)*2));" \
  "return '<span class=\"sig\"><span class=\"sigbar\"><i style=\"width:'+w+'%;background:'+L[1]+'\"></i></span>'+L[0]+' \u00b7 '+r+' dBm</span>';}" \
  "</script></head>"

#define H2 "<h2 style=\"color:#2c3e50;border-color:#ecf0f1\">"

// ---- Knob: what it's doing ----
static const char STATUS_PAGE[] = KNOB_HEAD("Volume knob") R"rawliteral(
<body><div class="container">
  <div id="msg" class="status"></div>
  <h1 id="title">Volume knob</h1>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Mix</h2>
    <div class="tiles">
      <div class="status-item"><span>Level</span><span id="level">…</span></div>
      <div class="status-item"><span>Mute</span><span id="mute">…</span></div>
      <div class="status-item"><span>Mix</span><span id="aux">…</span></div>
      <div class="status-item"><span>Max level</span><span id="max">…</span></div>
    </div>
  </div>
  <div class="card-cols">
  <div class="card">
    )rawliteral" H2 R"rawliteral(Soundboard</h2>
    <div class="status-item"><span>Connection</span><span id="conn">…</span></div>
    <div class="status-item"><span>Mixer</span><span id="mixer">…</span></div>
    <div class="status-item"><span>Address</span><span id="host">…</span></div>
    <div class="status-item"><span>Account</span><span id="user">…</span></div>
  </div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Network</h2>
    <div class="status-item"><span>Wi-Fi</span><span id="ssid">…</span></div>
    <div class="status-item"><span>Signal</span><span id="sig">…</span></div>
    <div class="status-item"><span>Address</span><span id="ip">…</span></div>
    <div class="status-item"><span>Firmware</span><span id="fw">…</span></div>
  </div>
  </div>
</div>
<script>
async function refresh(){
  try{
    const j=await (await fetch('/api/status',{cache:'no-store'})).json(), s=j.s;
    $('title').textContent=j.name+'.local';
    $('level').textContent=j.up?db(j.level):'—';
    $('mute').innerHTML=!j.up||j.muted<0?'—':j.muted==1?'<span class="badge warn">Muted</span>':'<span class="badge ok">On</span>';
    $('aux').textContent='AUX '+s.aux;
    $('max').textContent=s.max>=100?'+10 dB (no limit)':db(s.max);
    $('conn').innerHTML='<span class="dot '+(j.up?'ok':'bad')+'"></span>'+j.conn+(j.msg?': '+j.msg:'');
    $('mixer').innerHTML=!j.up?'—':j.mixerOk?(j.sim?'<span class="badge warn">Simulated</span>':'<span class="badge ok">Answering</span>'):'<span class="badge warn">Not answering</span>';
    $('host').textContent=s.host;$('user').textContent=s.user;
    $('ssid').textContent=j.ip?s.ssid:(j.hotspot?'Setup hotspot '+j.hotspot:'Not connected');
    $('sig').innerHTML=j.ip?sigHtml(j.rssi):'—';
    $('ip').textContent=j.ip||'—';$('fw').textContent=j.fw;
  }catch(e){}
}
refresh();setInterval(refresh,2000);
</script></body></html>)rawliteral";

// ---- Settings ----
static const char SETTINGS_PAGE[] = KNOB_HEAD("Settings - Volume knob") R"rawliteral(
<body><div class="container">
  <div id="msg" class="status"></div>
  <form id="f" onsubmit="return false">
  <div class="card-cols">
  <div class="card">
    )rawliteral" H2 R"rawliteral(Soundboard</h2>
    <div class="form-group"><label for="host">Address</label><input type="text" id="host" name="host" placeholder="soundboard.local"></div>
    <div class="form-group"><label for="user">Account name</label><input type="text" id="user" name="user" autocomplete="off"></div>
    <div class="form-group"><label for="upw">Account password</label><input type="password" id="upw" name="upw" autocomplete="new-password"></div>
    <p class="hint">A musician on the soundboard's Users page, allowed only this mix. Pick a new password here (4–32 letters and numbers, not the name): when the account is new or its password was reset, the knob sets it to this one by itself.</p>
    <div class="form-group"><label for="aux">Mix</label><select id="aux" name="aux"></select></div>
    <button class="touch-button" type="button" onclick="save()">Save</button>
  </div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Knob</h2>
    <div class="form-group"><label for="max">Max level (dB)</label><input type="number" id="max" name="max" min="-80" max="10" step="1"></div>
    <p class="hint">The knob can't turn the mix above this. The room's loudest level is best set on the M-400, by attenuating the AUX output.</p>
    <div class="form-group"><label for="bri">Brightness (%)</label><input type="number" id="bri" name="bri" min="5" max="100" step="5"></div>
    <p class="hint">Also on the knob: hold the push for 2 seconds.</p>
    <label class="row" style="justify-content:space-between;cursor:pointer;margin:10px 0">
      <span>Screen off while the mixer is off</span><input type="checkbox" id="off" name="off" value="1" style="width:28px;height:28px;flex:none"></label>
    <label class="row" style="justify-content:space-between;cursor:pointer;margin:10px 0">
      <span>Reverse the knob's direction</span><input type="checkbox" id="rev" name="rev" value="1" style="width:28px;height:28px;flex:none"></label>
    <button class="touch-button" type="button" onclick="save()">Save</button>
  </div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Wi-Fi</h2>
    <div class="form-group"><label for="ssid">Network</label><input type="text" id="ssid" name="ssid" autocomplete="off"></div>
    <div class="form-group"><label for="wpw">Password</label><input type="password" id="wpw" name="wpw" autocomplete="new-password"></div>
    <p class="hint">With several access points on one network, the knob joins the strongest.</p>
    <button class="touch-button" type="button" onclick="save()">Save</button>
  </div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Device</h2>
    <div class="form-group"><label for="name">Name (name.local)</label><input type="text" id="name" name="name" autocomplete="off"></div>
    <div class="form-group"><label for="apw">Admin password for these pages</label><input type="password" id="apw" name="apw" autocomplete="new-password"></div>
    <p class="hint" id="apwHint"></p>
    <button class="touch-button" type="button" onclick="save()">Save</button>
  </div>
  </div>
  </form>
</div>
<script>
for(let a=1;a<=16;a++){const o=document.createElement('option');o.value=a;o.textContent='AUX '+a;$('aux').appendChild(o);}
async function load(){
  try{
    const j=await (await fetch('/api/status',{cache:'no-store'})).json(), s=j.s;
    $('host').value=s.host;$('user').value=s.user;$('aux').value=s.aux;$('ssid').value=s.ssid;
    $('max').value=s.max/10;$('bri').value=s.bri;$('off').checked=s.off;$('rev').checked=s.rev;$('name').value=j.name;
    $('upw').value='';$('wpw').value='';$('apw').value='';
    $('upw').placeholder=s.upwSet?'Saved (leave empty to keep)':'Not set';
    $('wpw').placeholder=s.wpwSet?'Saved (leave empty to keep)':'';
    $('apw').placeholder=s.apwSet?'Set (leave empty to keep)':'Not set';
    $('apwHint').textContent=s.apwSet?'Sign in to these pages as "admin" with this password.':'Not set: anyone on the network can change these settings.';
  }catch(e){}
}
async function save(){
  const b=new URLSearchParams(new FormData($('f')));
  b.set('off',$('off').checked?'1':'0');b.set('rev',$('rev').checked?'1':'0');
  if(await post('/api/settings',b)) load();
}
load();
</script></body></html>)rawliteral";

// ---- Update ----
static const char UPDATE_PAGE[] = KNOB_HEAD("Update - Volume knob") R"rawliteral(
<body><div class="container">
  <div id="msg" class="status"></div>
  <div class="card">
    <div class="tiles">
      <div class="status-item"><span>Running</span><span id="ver">…</span></div>
      <div class="status-item"><span>Board</span><span>Elecrow CrowPanel 2.1"</span></div>
    </div>
  </div>
  <div class="card-cols">
  <div class="card">
    )rawliteral" H2 R"rawliteral(Install an update</h2>
    <div class="form-group">
      <label>Firmware file (.bin)</label>
      <input type="file" id="file" accept=".bin,application/octet-stream" style="display:none"
             onchange="$('fileName').textContent=this.files[0]?this.files[0].name:'No file chosen'">
      <button class="touch-button secondary" type="button" style="display:flex;width:fit-content;margin:0 auto" onclick="$('file').click()">
        <svg width="22" height="22" viewBox="0 0 24 24" fill="white" style="margin-right:8px" aria-hidden="true">
          <path d="M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8l-6-6m4 18H6V4h7v5h5v11Z"/></svg>Choose file</button>
      <p class="file-name" id="fileName">No file chosen</p>
      <p class="hint">Use the volume knob's <b>-ota.bin</b> file. The -usb.bin file is for USB flashing only. Settings are kept.</p>
    </div>
    <div class="progress" id="progWrap" style="display:none"><div class="bar" id="bar"></div></div>
    <p class="hint" id="progText"></p>
    <button class="touch-button" id="upBtn" type="button" onclick="upload()">Upload &amp; install</button>
  </div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Device</h2>
    <button class="touch-button secondary" type="button" onclick="post('/api/restart',new URLSearchParams())">Restart</button>
    <div class="form-group" style="margin-top:16px"><label for="confirm">Erase all settings: type RESET</label><input type="text" id="confirm" autocomplete="off"></div>
    <button class="touch-button danger" type="button" onclick="post('/api/factory',new URLSearchParams({confirm:$('confirm').value}))">Erase settings</button>
    <p class="hint">Afterwards the knob opens its setup hotspot again.</p>
  </div>
  </div>
</div>
<script>
fetch('/api/status',{cache:'no-store'}).then(r=>r.json()).then(j=>$('ver').textContent=j.fw).catch(()=>{});
function upload(){
  const f=$('file').files[0];if(!f){msg('Choose a file first.',false);return;}
  const fd=new FormData();fd.append('file',f,f.name);
  const x=new XMLHttpRequest();$('progWrap').style.display='';$('upBtn').disabled=true;$('progText').textContent='Uploading…';
  x.upload.onprogress=e=>{if(e.lengthComputable){const p=Math.round(e.loaded*100/e.total);$('bar').style.width=p+'%';$('progText').textContent='Uploading… '+p+'%';}};
  x.onload=()=>{$('upBtn').disabled=false;msg(x.responseText,x.status==200);
    if(x.status==200){$('progText').textContent='Restarting…';setTimeout(()=>location.reload(),9000);}};
  x.onerror=()=>{$('upBtn').disabled=false;msg('Upload failed',false);};
  x.open('POST','/api/update');x.send(fd);
}
</script></body></html>)rawliteral";
