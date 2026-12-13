// The knob's settings page (one page: status, settings, update).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

static const char PAGE[] = R"rawliteral(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Volume knob</title>
<style>
:root{--bg:#0b0f14;--card:#151c26;--line:#263040;--text:#eef2f6;--dim:#9aa4b2;--accent:#3b82f6;--warn:#f5b740;--bad:#ff6b6b}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--text);font:16px/1.45 system-ui,-apple-system,Segoe UI,Roboto,sans-serif}
main{max-width:560px;margin:0 auto;padding:16px}
h1{font-size:22px;margin:4px 0 14px;text-align:center}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:16px;margin-bottom:14px}
h2{font-size:17px;margin:0 0 12px;text-align:center;color:var(--dim);font-weight:600}
.row{display:flex;justify-content:space-between;gap:12px;padding:5px 0;border-bottom:1px solid var(--line)}
.row:last-child{border:0}.row span:first-child{color:var(--dim)}
label{display:block;margin:10px 0 4px;color:var(--dim);font-size:14px}
input,select{width:100%;padding:11px 12px;border-radius:10px;border:1px solid var(--line);background:#0e141c;color:var(--text);font-size:16px}
.check{display:flex;align-items:center;gap:10px;margin:12px 0;color:var(--text);font-size:16px}.check input{width:22px;height:22px}
button{width:100%;min-height:46px;border:0;border-radius:10px;background:var(--accent);color:#fff;font-size:16px;font-weight:600;margin-top:14px;cursor:pointer}
button.second{background:#2a3546}
.hint{color:var(--dim);font-size:13px;margin:6px 0 0}
.msg{text-align:center;margin-top:10px;min-height:1.4em}
.ok{color:#5fd38d}.bad{color:var(--bad)}.warn{color:var(--warn)}
.two{display:grid;grid-template-columns:1fr 1fr;gap:10px}
progress{width:100%;margin-top:10px}
</style></head><body><main>
<h1 id="title">Volume knob</h1>

<div class="card"><h2>Status</h2>
<div class="row"><span>Soundboard</span><span id="conn">…</span></div>
<div class="row"><span>Mixer</span><span id="mixer">…</span></div>
<div class="row"><span>Level</span><span id="level">…</span></div>
<div class="row"><span>Wi-Fi</span><span id="wifi">…</span></div>
<div class="row"><span>Firmware</span><span id="fw">…</span></div>
</div>

<form class="card" id="f"><h2>Settings</h2>
<label for="ssid">Wi-Fi network</label><input id="ssid" name="ssid" autocomplete="off">
<label for="wpw">Wi-Fi password</label><input id="wpw" name="wpw" type="password" autocomplete="new-password">
<p class="hint" id="wpwHint"></p>
<label for="host">Soundboard address</label><input id="host" name="host" placeholder="soundboard.local">
<div class="two">
<div><label for="user">Account name</label><input id="user" name="user" autocomplete="off"></div>
<div><label for="aux">Mix (AUX)</label><select id="aux" name="aux"></select></div>
</div>
<label for="upw">Account password</label><input id="upw" name="upw" type="password" autocomplete="new-password">
<p class="hint">The musician account on the soundboard, allowed only this mix. Choose a new password here (4–32 letters and numbers, not the name): when the account is new or its password was reset, the knob sets it to this one by itself.</p>
<div class="two">
<div><label for="max">Max level (dB)</label><input id="max" name="max" type="number" min="-80" max="10" step="0.5"></div>
<div><label for="bri">Brightness (%)</label><input id="bri" name="bri" type="number" min="5" max="100" step="5"></div>
</div>
<p class="hint">The knob can't go above Max level. The foyer's loudest level is best set on the M-400 (the aux output's attenuation).</p>
<label class="check"><input type="checkbox" id="off" name="off" value="1">Screen off while the mixer is off</label>
<label class="check"><input type="checkbox" id="rev" name="rev" value="1">Reverse the knob's direction</label>
<label for="name">Knob name (name.local)</label><input id="name" name="name" autocomplete="off">
<label for="apw">Admin password for this page</label><input id="apw" name="apw" type="password" autocomplete="new-password">
<p class="hint" id="apwHint"></p>
<button type="submit">Save</button>
<p class="msg" id="saveMsg"></p>
</form>

<div class="card"><h2>Update</h2>
<input type="file" id="file" accept=".bin">
<p class="hint">Choose the volume knob's <b>-ota.bin</b> file. Settings are kept.</p>
<button id="upd" class="second" type="button">Update firmware</button>
<progress id="prog" max="100" value="0" hidden></progress>
<p class="msg" id="updMsg"></p>
</div>

<div class="card"><h2>Device</h2>
<button class="second" type="button" id="restart">Restart</button>
<label for="confirm">Erase all settings (type RESET)</label><input id="confirm" autocomplete="off">
<button class="second" type="button" id="factory">Erase settings</button>
<p class="msg" id="devMsg"></p>
</div>
</main>
<script>
const $=id=>document.getElementById(id);
let filled=false;
for(let a=1;a<=16;a++){const o=document.createElement('option');o.value=a;o.textContent='AUX '+a;$('aux').appendChild(o);}
function db(t){if(t===null)return'—';if(t==='INF')return'−∞ dB';return(t/10).toFixed(t%10?1:0).replace('-','−')+' dB';}
async function refresh(){
  try{
    const j=await (await fetch('/api/status',{cache:'no-store'})).json();
    $('title').textContent=j.name+'.local';
    $('conn').textContent=j.conn+(j.msg?': '+j.msg:'');$('conn').className=j.up?'ok':'bad';
    $('mixer').textContent=!j.up?'—':j.mixerOk?(j.sim?'Simulated':'Answering'):'Not answering';
    $('mixer').className=!j.up?'':j.mixerOk?(j.sim?'warn':'ok'):'bad';
    $('level').textContent=j.up?(j.muted==1?'Muted ('+db(j.level)+')':db(j.level)):'—';
    $('wifi').textContent=j.ip?(j.ip+' ('+j.rssi+' dBm)'):(j.hotspot?'Setup hotspot '+j.hotspot:'Not connected');
    $('fw').textContent=j.fw;
    if(!filled){
      const s=j.s;filled=true;
      $('ssid').value=s.ssid;$('host').value=s.host;$('user').value=s.user;$('aux').value=s.aux;
      $('max').value=s.max/10;$('bri').value=s.bri;$('off').checked=s.off;$('rev').checked=s.rev;$('name').value=j.name;
      $('wpwHint').textContent=s.wpwSet?'Saved. Leave empty to keep it.':'';
      $('upw').placeholder=s.upwSet?'Saved. Leave empty to keep it.':'Not set';
      $('apwHint').textContent=s.apwSet?'Set. Leave empty to keep it.':'Not set: anyone on this network can change these settings.';
      if(!s.apwSet)$('apwHint').className='hint warn';
    }
  }catch(e){$('conn').textContent='No answer from the knob';$('conn').className='bad';}
}
async function post(url,body,out){
  out.textContent='…';out.className='msg';
  try{const r=await fetch(url,{method:'POST',body});const t=await r.text();out.textContent=t;out.className='msg '+(r.ok?'ok':'bad');return r.ok;}
  catch(e){out.textContent='No answer from the knob';out.className='msg bad';return false;}
}
$('f').onsubmit=async e=>{e.preventDefault();
  const b=new URLSearchParams(new FormData($('f')));if(!$('off').checked)b.set('off','0');if(!$('rev').checked)b.set('rev','0');
  if(await post('/api/settings',b,$('saveMsg'))){$('wpw').value='';$('upw').value='';$('apw').value='';filled=false;refresh();}
};
$('restart').onclick=()=>post('/api/restart',new URLSearchParams(),$('devMsg'));
$('factory').onclick=()=>post('/api/factory',new URLSearchParams({confirm:$('confirm').value}),$('devMsg'));
$('upd').onclick=()=>{
  const f=$('file').files[0];if(!f){$('updMsg').textContent='Choose a file first.';return;}
  const fd=new FormData();fd.append('file',f,f.name);
  const x=new XMLHttpRequest();$('prog').hidden=false;$('updMsg').textContent='Uploading…';$('updMsg').className='msg';
  x.upload.onprogress=e=>{if(e.lengthComputable)$('prog').value=e.loaded*100/e.total;};
  x.onload=()=>{$('updMsg').textContent=x.responseText;$('updMsg').className='msg '+(x.status==200?'ok':'bad');
    if(x.status==200)setTimeout(()=>location.reload(),9000);};
  x.onerror=()=>{$('updMsg').textContent='Upload failed';$('updMsg').className='msg bad';};
  x.open('POST','/api/update');x.send(fd);
};
refresh();setInterval(refresh,2000);
</script></body></html>)rawliteral";
