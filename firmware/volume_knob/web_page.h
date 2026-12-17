// Volume knob: its own pages (Status, Settings). Sign-in, setup, Network and Update, and
// the shared Settings cards, come from esp-webui-core (src/webui).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "app_config.h"
#include "src/webui/pages.h"

#define H2 WEBUI_H2

// ---- Knob: what it's doing ----
static const char STATUS_PAGE[] PROGMEM = PAGE_HEAD("Status - " APP_NAME) R"rawliteral(
<body><div class="container">
  <div id="msg" class="status"></div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Mix</h2>
    <div class="tiles">
      <div class="status-item"><span>Level</span><span id="level">…</span></div>
      <div class="status-item"><span>Mute</span><span id="mute">…</span></div>
      <div class="status-item"><span>Mix</span><span id="aux">…</span></div>
      <div class="status-item"><span>Max level</span><span id="max">…</span></div>
    </div>
    <p class="hint">Turn the knob for the level, push to mute (any turn unmutes), hold 2 seconds for brightness.</p>
  </div>
  <div class="card-cols">
  <div class="card">
    )rawliteral" H2 R"rawliteral(Soundboard</h2>
    <div class="status-item"><span>Connection</span><span id="conn">…</span></div>
    <div class="status-item"><span>Mixer</span><span id="mixer">…</span></div>
    <div class="status-item"><span>Address</span><span id="sbHost">…</span></div>
    <div class="status-item"><span>Account</span><span id="sbUser">…</span></div>
  </div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Screen</h2>
    <div class="status-item"><span>Brightness</span><span id="bri">…</span></div>
    <div class="status-item"><span>While the mixer is off</span><span id="off">…</span></div>
    <div class="status-item"><span>Knob direction</span><span id="rev">…</span></div>
    <div class="status-item"><span>Firmware</span><span id="fw">…</span></div>
  </div>
  </div>
</div>
<script>
const $=id=>document.getElementById(id);
const esc=t=>{const d=document.createElement('div');d.textContent=t;return d.innerHTML;};
function auxLabel(k,a){const n=(k.auxNames||[])[a-1]||'';return 'AUX '+a+(n&&n.replace(/\s/g,'').toUpperCase()!='AUX'+a?' · '+n:'');}
function db(t){if(t===null||t===undefined)return'—';if(t==='INF')return'−∞ dB';return(t/10).toFixed(t%10?1:0).replace('-','−')+' dB';}
async function refresh(){
  try{
    const j=await (await fetch('/api/status',{cache:'no-store'})).json(), k=j.knob;
    $('level').textContent=k.up?db(k.level):'—';
    $('mute').innerHTML=!k.up||k.muted<0?'—':k.muted==1?'<span class="badge warn">Muted</span>':'<span class="badge ok">On</span>';
    $('aux').textContent=auxLabel(k,k.aux);
    $('max').textContent=k.max>=100?'+10 dB (no limit)':db(k.max);
    $('conn').innerHTML='<span class="dot '+(k.up?'ok':'bad')+'"></span>'+esc(k.conn+(k.msg?': '+k.msg:''));
    $('mixer').innerHTML=!k.up?'—':k.mixerOk?(k.sim?'<span class="badge warn">Simulated</span>':'<span class="badge ok">Answering</span>'):'<span class="badge warn">Not answering</span>';
    $('sbHost').innerHTML='<a class="addr" href="http://'+esc(k.host)+'/">'+esc(k.host)+'</a>';
    $('sbUser').textContent=k.user;
    $('bri').textContent=k.bri+' %';$('off').textContent=k.off?'Screen off':'Stays on';$('rev').textContent=k.rev?'Reversed':'Normal';
    $('fw').textContent=j.fw;
  }catch(e){}
}
refresh();setInterval(refresh,2000);
</script></body></html>)rawliteral";

// ---- Settings ----
static const char SETTINGS_PAGE[] PROGMEM = PAGE_HEAD("Settings - " APP_NAME) R"rawliteral(
<body><div class="container">
  <div id="msg" class="status"></div>
  <div class="card-cols">
  <div class="card">
    )rawliteral" H2 R"rawliteral(Soundboard</h2>
    <div class="form-group"><label for="host">Address</label>
      <input type="text" id="host" autocapitalize="none" autocorrect="off" maxlength="64" placeholder="soundboard.local">
      <p class="hint">The M-400 interface: its name (soundboard.local) or IP address.</p></div>
    <div class="form-group"><label for="user">Account name</label>
      <input type="text" id="user" autocapitalize="none" autocorrect="off" maxlength="16"></div>
    <div class="form-group"><label for="upw">Account password</label>
      <input type="password" id="upw" maxlength="32" autocomplete="new-password">
      <p class="hint">A musician on the soundboard's Users page, allowed only this mix. Pick a new password here (4–32 letters and numbers, not the name): when the account is new or its password was reset, the knob sets it to this one by itself. Leave blank to keep the saved one.</p></div>
    <div class="form-group"><label for="aux">Mix</label><select id="aux"></select></div>
    <button class="touch-button" onclick="saveLink()">Save</button>
  </div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Knob</h2>
    <div class="form-group"><label for="max">Max level (dB)</label><input type="number" id="max" min="-80" max="10" step="1">
      <p class="hint">The knob can't turn the mix above this. The room's loudest level is best set on the M-400, by attenuating the AUX output.</p></div>
    <div class="form-group"><label for="bri">Brightness (%)</label><input type="number" id="bri" min="5" max="100" step="5">
      <p class="hint">Also on the knob: hold the push for 2 seconds.</p></div>
    <label class="row" style="justify-content:space-between;cursor:pointer;margin:10px 0">
      <span>Screen off while the mixer is off</span><input type="checkbox" id="off" style="width:28px;height:28px;flex:none"></label>
    <label class="row" style="justify-content:space-between;cursor:pointer;margin:10px 0">
      <span>Reverse the knob's direction</span><input type="checkbox" id="rev" style="width:28px;height:28px;flex:none"></label>
    <button class="touch-button" onclick="saveKnob()">Save</button>
  </div>
  </div>

  <div class="card-cols">
  )rawliteral" WEBUI_CARD_ACCENT WEBUI_CARD_ADMIN_PASSWORD R"rawliteral(
  <div class="col">)rawliteral" WEBUI_CARD_THIS_DEVICE WEBUI_CARD_SIGNED_IN R"rawliteral(</div>
  )rawliteral" WEBUI_CARD_DEVICE(" and the soundboard link") R"rawliteral(
  </div>
  )rawliteral" WEBUI_RECOVERY_INFO R"rawliteral(
</div>
<script>
const $=id=>document.getElementById(id);
function msg(t,ok){const m=$('msg');m.textContent=t;m.className='status '+(ok?'success':'error');m.style.display='block';window.scrollTo(0,0);}
async function post(url,data){const r=await fetch(url,{method:'POST',body:new URLSearchParams(data)});return {ok:r.ok,text:await r.text()};}
for(let a=1;a<=16;a++){const o=document.createElement('option');o.value=a;o.textContent='AUX '+a;$('aux').appendChild(o);}
function auxLabel(k,a){const n=(k.auxNames||[])[a-1]||'';return 'AUX '+a+(n&&n.replace(/\s/g,'').toUpperCase()!='AUX'+a?' · '+n:'');}
function show(k){
  [...$('aux').options].forEach(o=>o.textContent=auxLabel(k,+o.value));
  $('host').value=k.host;$('user').value=k.user;$('aux').value=k.aux;$('upw').value='';
  $('upw').placeholder=k.upwSet?'Saved':'Not set';
  $('max').value=k.max/10;$('bri').value=k.bri;$('off').checked=k.off;$('rev').checked=k.rev;
}
async function load(){ try{ show((await (await fetch('/api/status',{cache:'no-store'})).json()).knob); }catch(e){} }
async function save(data,what){
  const r=await post('/api/knob',data);
  if(!r.ok){ msg(r.text,false); return; }
  show(JSON.parse(r.text)); msg(what+' saved.',true);
}
function saveLink(){ save({host:$('host').value.trim(),user:$('user').value.trim(),upw:$('upw').value,aux:$('aux').value},'Soundboard settings'); }
function saveKnob(){ save({max:$('max').value,bri:$('bri').value,off:$('off').checked?'1':'0',rev:$('rev').checked?'1':'0'},'Knob settings'); }
load();
</script></body></html>)rawliteral";
