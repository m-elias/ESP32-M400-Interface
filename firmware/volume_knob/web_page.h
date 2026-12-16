// Volume knob: its own pages (Knob, Settings, sign-in, first setup), in the soundboard's style.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "web_pages_base.h"

#define H2 "<h2 style=\"color:#2c3e50;border-color:#ecf0f1\">"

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
  <div class="card">
    )rawliteral" H2 R"rawliteral(Accent colour</h2>
    <div class="status-item"><span>Colour</span>
      <input type="color" id="accent" style="width:72px;height:44px;border:0;background:none;padding:0" oninput="pickAccent()"></div>
    <div class="form-group">
      <label for="accentHex">Hex code</label>
      <input type="text" id="accentHex" maxlength="7" autocapitalize="none" autocomplete="off" placeholder="#4a8fcc" oninput="typeAccent()">
      <p class="hint">Buttons and highlights on these pages. Default is #4a8fcc.</p>
    </div>
    <div class="btn-row" style="margin-top:10px">
      <button class="touch-button" onclick="saveAccent()">Save colour</button>
      <button class="touch-button secondary" onclick="resetAccent()">Default</button>
    </div>
  </div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Change admin password</h2>
    <div class="form-group"><label for="cur">Current admin password</label>
      <input type="password" id="cur" maxlength="64" autocomplete="current-password"></div>
    <div class="form-group"><label for="nw">New admin password (at least 8 characters)</label>
      <input type="password" id="nw" maxlength="64" autocomplete="new-password"></div>
    <div class="form-group"><label for="nw2">Type it again</label>
      <input type="password" id="nw2" maxlength="64" autocomplete="new-password"></div>
    <button class="touch-button" onclick="setAdmin()">Change admin password</button>
  </div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(This device</h2>
    <div class="status-item"><span>Signed in as</span><span>Admin</span></div>
    <button class="touch-button secondary" onclick="navSignOut()">Sign out</button>
  </div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Signed-in devices</h2>
    <div class="status-item"><span>Devices signed in</span><span id="sess">…</span></div>
    <button class="touch-button danger" onclick="signOutAll()">Sign out all devices</button>
    <p class="hint">Includes this one. Sign-ins otherwise last 30 days from last use.</p>
  </div>
  <div class="card" id="device">
    )rawliteral" H2 R"rawliteral(Device</h2>
    <p class="hint">Factory reset erases every setting: Wi-Fi, name, the admin password and the soundboard link. The firmware stays. The knob restarts with its open setup hotspot.</p>
    <button class="touch-button secondary" onclick="restart()">Restart</button>
    <button class="touch-button danger" style="margin-top:10px" onclick="factoryReset()">Factory reset…</button>
  </div>
  </div>
  <div class="info"><p>Forgot the admin password? Hold the knob's push while it starts (power it off and on) and keep holding for 10 seconds: the password is cleared (network and settings stay).</p></div>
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
async function setAdmin(){
  const next=$('nw').value;
  if(next.length<8){msg('Use at least 8 characters.',false);return;}
  if(next!==$('nw2').value){msg('The new passwords don\'t match.',false);return;}
  const r=await post('/api/users/admin',{current:$('cur').value,next});
  msg(r.ok?'Admin password changed.':r.text,r.ok);
  if(r.ok){$('cur').value='';$('nw').value='';$('nw2').value='';}
}
async function loadSess(){ try{ const m=await (await fetch('/api/me')).json(); $('sess').textContent=m.sessions; }catch(e){} }
loadSess();
async function signOutAll(){
  if(!confirm('Sign out every device, including this one?'))return;
  await post('/api/users/signoutall',{}); location.href='/login';
}
async function restart(){ const r=await post('/api/restart',{}); msg(r.ok?'Restarting…':r.text,r.ok); }
async function factoryReset(){
  const c=prompt('This erases ALL settings, including Wi-Fi and the admin password. Type RESET to confirm.');
  if(c===null)return;
  const r=await post('/api/users/factoryreset',{confirm:c.trim().toUpperCase()});
  if(!r.ok){msg(r.text,false);return;}
  msg('Erasing and restarting. Join the )rawliteral" APP_HOTSPOT_PREFIX R"rawliteral(… hotspot and open http://192.168.4.1/ to set it up again.',true);
}
let accentDefault='#4a8fcc';
function previewAccent(){ document.documentElement.style.setProperty('--accent',$('accent').value); }
function pickAccent(){ $('accentHex').value=$('accent').value; previewAccent(); }
function typeAccent(){
  let v=$('accentHex').value.trim(); if(v&&v[0]!='#') v='#'+v;
  if(/^#[0-9a-f]{6}$/i.test(v)){ $('accent').value=v.toLowerCase(); previewAccent(); }
}
async function loadAccent(){ try{ const u=await (await fetch('/api/settings/ui')).json(); accentDefault=u.default; $('accent').value=u.accent; $('accentHex').value=u.accent; }catch(e){} }
async function saveAccent(){
  const r=await fetch('/api/settings/ui',{method:'POST',body:new URLSearchParams({accent:$('accent').value})});
  msg(r.ok?'Accent colour saved.':await r.text(),r.ok);
}
function resetAccent(){ $('accent').value=accentDefault; $('accentHex').value=accentDefault; previewAccent(); saveAccent(); }
load(); loadAccent();
</script></body></html>)rawliteral";

// ---- Sign in ----
static const char LOGIN_PAGE[] PROGMEM = PAGE_HEAD("Sign in - " APP_NAME) R"rawliteral(
<body><div class="container">
  <h1>)rawliteral" APP_NAME R"rawliteral(</h1>
  <div id="msg" class="status"></div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Sign in</h2>
    <div class="form-group">
      <label for="pw">Password</label>
      <input type="password" id="pw" maxlength="64" autocomplete="current-password">
      <p class="hint">Admin password.</p>
    </div>
    <button class="touch-button" id="go" onclick="login()">Sign in</button>
  </div>
</div>
<script>
const $=id=>document.getElementById(id);
const q=new URLSearchParams(location.search);
const next=(q.get('next')||'/').startsWith('/')&&!(q.get('next')||'').startsWith('//')?(q.get('next')||'/'):'/';
function msg(t,ok){const m=$('msg');m.textContent=t;m.className='status '+(ok?'success':'error');m.style.display='block';window.scrollTo(0,0);}
async function login(){
  $('go').disabled=true;
  const r=await fetch('/api/login',{method:'POST',body:new URLSearchParams({pw:$('pw').value})});
  $('go').disabled=false;
  if(!r.ok){msg(await r.text(),false);$('pw').select();return;}
  location.href=next;
}
$('pw').focus();
</script></body></html>)rawliteral";

// ---- First start: create the admin password ----
static const char SETUP_PAGE[] PROGMEM = PAGE_HEAD("Setup - " APP_NAME) R"rawliteral(
<body><div class="container">
  <h1>Welcome</h1>
  <div id="msg" class="status"></div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Create the admin password</h2>
    <p class="hint">The admin manages the knob's network, firmware and soundboard link. Keep this password somewhere safe.</p>
    <div class="form-group">
      <label for="pw">Admin password (at least 8 characters)</label>
      <input type="password" id="pw" maxlength="64" autocomplete="new-password">
    </div>
    <div class="form-group">
      <label for="pw2">Type it again</label>
      <input type="password" id="pw2" maxlength="64" autocomplete="new-password">
    </div>
    <button class="touch-button" id="go" onclick="create()">Create &amp; continue</button>
  </div>
  <div class="card">
    )rawliteral" H2 R"rawliteral(Replacing a knob?</h2>
    <p class="hint">Create the admin password above first, then restore a backup file from the old knob on the Update page.</p>
  </div>
  <div class="info"><p>Keep it safe. A forgotten admin password: hold the knob's push while it starts and keep holding for 10 seconds.</p></div>
</div>
<script>
const $=id=>document.getElementById(id);
function msg(t,ok){const m=$('msg');m.textContent=t;m.className='status '+(ok?'success':'error');m.style.display='block';window.scrollTo(0,0);}
async function create(){
  const pw=$('pw').value;
  if(pw.length<8){msg('Use at least 8 characters.',false);return;}
  if(pw!==$('pw2').value){msg('The two passwords don\'t match.',false);return;}
  $('go').disabled=true; msg('Saving…',true);
  let r;
  try{ r=await fetch('/api/setup',{method:'POST',body:new URLSearchParams({pw}),signal:AbortSignal.timeout(10000)}); }
  catch(e){ $('go').disabled=false; msg('Lost contact with the knob.',false); return; }
  if(!r.ok){$('go').disabled=false;msg(await r.text(),false);return;}
  let s=null; try{s=await (await fetch('/api/status')).json();}catch(e){}
  location.href=(s&&!s.ssid)?'/network':'/settings';
}
</script></body></html>)rawliteral";
