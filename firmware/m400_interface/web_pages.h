// ESP32-M400-Interface — web pages
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>
#include "app_config.h"

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

// Shared <head>; pages use /touch.css and fetch JSON from /api/*
#define PAGE_HEAD(title) \
  "<!DOCTYPE html><html><head><meta charset='UTF-8'>" \
  "<meta name='viewport' content='width=device-width, initial-scale=1.0'>" \
  "<meta name='apple-mobile-web-app-capable' content='yes'><meta name='mobile-web-app-capable' content='yes'>" \
  "<meta name='apple-mobile-web-app-title' content='Monitor Mix'><meta name='theme-color' content='#111827'>" \
  "<link rel='manifest' href='/manifest.json'><link rel='apple-touch-icon' href='/icon-180.png?v=ICONVER0'>" \
  "<link rel='icon' type='image/png' sizes='32x32' href='/tab-32.png'>" \
  "<link rel='icon' type='image/png' sizes='48x48' href='/tab-48.png'>" \
  "<link rel='icon' type='image/png' sizes='192x192' href='/icon-192.png?v=ICONVER0'>" \
  "<title>" title "</title><script>if(!/^[0-9.]+$/.test(location.hostname))" \
  "document.title=document.title.split(' - ')[0]+' - '+location.hostname.replace(/\\.local$/,'');</script><link rel='stylesheet' href='/touch.css?v=" FW_VERSION "'>" \
  "<link rel='stylesheet' href='/theme.css'>" \
  "<script src='/nav.js?v=" FW_VERSION "' defer></script>" \
  "<script>var quietLost=false;" \
  "function lostContact(on){let b=document.getElementById('lostBanner');if(!on&&!b)return;" \
  "if(!b){b=document.createElement('div');b.id='lostBanner';b.className='status error';" \
  "b.style.cssText='position:sticky;top:0;z-index:9';" \
  "b.textContent='Lost contact with the device. Retrying\u2026';document.body.prepend(b);}" \
  "b.style.display=on&&!quietLost?'block':'none';}" \
  "{const f=window.fetch;window.fetch=async(u,o={})=>{" \
  "if(!o.signal)o={...o,signal:AbortSignal.timeout(6000)};let r;" \
  "try{r=await f(u,o);}catch(e){lostContact(true);throw e;}lostContact(false);" \
  "if(r.status==401&&!location.pathname.startsWith('/login'))" \
  "location.href='/login?next='+encodeURIComponent(location.pathname);return r;};" \
  "document.addEventListener('keydown',e=>{const t=e.target;" \
  "if(e.key!='Enter'||t.tagName!='INPUT'||t.type=='checkbox'||t.type=='file')return;" \
  "const c=t.closest('.card');if(!c)return;e.preventDefault();" \
  "const f=[...c.querySelectorAll('input')].filter(i=>i.type!='checkbox'&&i.type!='file'),n=f.indexOf(t);" \
  "if(n<f.length-1){f[n+1].focus();f[n+1].select();return;}" \
  "const b=c.querySelector('button.touch-button:not(.secondary):not(.danger)');" \
  "if(b&&!b.disabled)b.click();});}" \
  "function steppers(){document.querySelectorAll('input[type=number]:not(.stepped)').forEach(inp=>{" \
  "inp.classList.add('stepped');const w=document.createElement('div');w.className='stepper';" \
  "inp.parentNode.insertBefore(w,inp);const dn=document.createElement('button'),up=document.createElement('button');" \
  "dn.type=up.type='button';dn.textContent='\u2212';up.textContent='+';w.append(dn,inp,up);" \
  "const step=d=>{const s=parseFloat(inp.dataset.bstep||inp.step)||1,mn=inp.min===''?-1e9:+inp.min,mx=inp.max===''?1e9:+inp.max;" \
  "let v=inp.value===''?(parseFloat(inp.placeholder)||0):parseFloat(inp.value);" \
  "v=Math.min(mx,Math.max(mn,Math.round((v+d*s)/s)*s));inp.value=+v.toFixed(3);" \
  "inp.dispatchEvent(new Event('input',{bubbles:true}));};" \
  "[[dn,-1],[up,1]].forEach(([b,d])=>{let t=null,on=false,rep=false,x0=0,y0=0;const stop=()=>{on=false;clearTimeout(t);clearInterval(t);t=null;};" \
  "b.onpointerdown=e=>{if(e.pointerType=='mouse')e.preventDefault();x0=e.clientX;y0=e.clientY;on=true;rep=false;" \
  "t=setTimeout(()=>{if(!on)return;rep=true;step(d);t=setInterval(()=>step(d),80);},500);};" \
  "b.onpointermove=e=>{if(on&&Math.hypot(e.clientX-x0,e.clientY-y0)>10)stop();};" \
  "b.onpointerup=()=>{if(on&&!rep)step(d);stop();};" \
  "b.onpointerleave=b.onpointercancel=stop;});});}" \
  "document.addEventListener('DOMContentLoaded',steppers);" \
  "function pwShows(){document.querySelectorAll('input[type=password]:not(.pwx)').forEach(i=>{" \
  "i.classList.add('pwx');const n=i.nextElementSibling;if(n&&n.tagName=='BUTTON')return;" \
  "const w=document.createElement('div'),b=document.createElement('button');w.className='row';" \
  "b.type='button';b.className='touch-button secondary';b.style.cssText='min-height:52px;min-width:84px;padding:10px 16px';b.textContent='Show';" \
  "b.onclick=()=>{const h=i.type=='password';i.type=h?'text':'password';b.textContent=h?'Hide':'Show';i.focus();};" \
  "i.before(w);w.append(i,b);});}" \
  "document.addEventListener('DOMContentLoaded',()=>{pwShows();new MutationObserver(pwShows).observe(document.body,{childList:true,subtree:true});});" \
  "try{history.scrollRestoration='manual';}catch(e){}" \
  "addEventListener('pagehide',()=>{try{sessionStorage.setItem('y:'+location.pathname,scrollY);}catch(e){}});" \
  "addEventListener('load',()=>{let y=0,nav=performance.getEntriesByType('navigation')[0];" \
  "try{y=+sessionStorage.getItem('y:'+location.pathname)||0;}catch(e){}" \
  "if(!y||!nav||nav.type!=='back_forward')return;let n=0;" \
  "const f=()=>{if(document.documentElement.scrollHeight-innerHeight>=y||n++>90){scrollTo(0,y);return;}requestAnimationFrame(f);};f();});" \
  "function sigHtml(r){if(!r)return '—';" \
  "const L=r>=-55?['Excellent','#27ae60']:r>=-67?['Good','#7cb342']:r>=-75?['Weak','#f39c12']:['Poor','#e74c3c'];" \
  "const w=Math.max(5,Math.min(100,(r+90)*2));" \
  "return '<span class=\"sig\"><span class=\"sigbar\"><i style=\"width:'+w+'%;background:'+L[1]+'\"></i></span>'+L[0]+' · '+r+' dBm</span>';}" \
  "</script></head>"

const char NETWORK_PAGE[] PROGMEM = PAGE_HEAD("Network - " APP_NAME) R"rawliteral(
<body><div class="container">
  <div id="msg" class="status"></div>

  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Ethernet</h2>
    <div class="tiles">
      <div class="status-item"><span>Cable</span><span id="eLink">…</span></div>
      <div class="status-item"><span>Address</span><span id="eAddr">…</span></div>
      <div class="status-item"><span>MAC</span><span id="eMac">…</span></div>
    </div>
    <p class="hint">Ethernet comes first. Wi-Fi is only used while the cable is unplugged or gets no address.</p>
  </div>

  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Wi-Fi</h2>
    <div class="tiles">
      <div class="status-item"><span>In use</span><span id="mode">…</span></div>
      <div class="status-item"><span>Saved network</span><span id="saved">…</span></div>
      <div class="status-item"><span>Signal</span><span id="rssi">…</span></div>
      <div class="status-item"><span>Access point</span><span id="ap">…</span></div>
      <div class="status-item"><span>Address</span><span id="addr">…</span></div>
    </div>
    <button class="touch-button secondary" id="pinBtn" onclick="navSetPin(!navPinned())">Pin to top of every page</button>
    <p class="hint">Keeps the connection and address under the tabs on every page. Only on this browser.</p>
  </div>

  <div class="card-cols">
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Join a network</h2>
    <button class="touch-button secondary" id="scanBtn" onclick="scan()">Scan for networks</button>
    <ul class="net-list" id="nets"></ul>
    <div class="form-group">
      <label for="ssid">Network name (SSID)</label>
      <input type="text" id="ssid" autocapitalize="none" autocorrect="off" maxlength="32">
    </div>
    <div class="form-group">
      <label for="pass">Password</label>
      <div class="row">
        <input type="password" id="pass" maxlength="63">
        <button class="touch-button secondary" style="min-height:52px;padding:10px 16px"
                onclick="togglePw()" id="pwBtn">Show</button>
      </div>
      <p class="hint">Leave blank to keep the saved password for the same network.</p>
    </div>
    <button class="touch-button" onclick="join()">Save &amp; connect</button>
  </div>

  <div class="col">
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Device name</h2>
    <div class="form-group">
      <label for="host">Name on the network</label>
      <div class="row"><input type="text" id="host" autocapitalize="none" maxlength="32"><span>.local</span></div>
      <p class="hint">Letters, numbers and dashes.</p>
    </div>
    <button class="touch-button" onclick="saveHost()">Save name</button>
  </div>

  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Saved network</h2>
    <button class="touch-button danger" onclick="forget()">Forget saved network</button>
    <p class="hint">Without Ethernet, the device will start its setup hotspot.</p>
  </div>
  </div>
  </div>
</div>
<script>
document.addEventListener('pinchange',()=>{ const b=document.getElementById('pinBtn'); if(b) b.textContent=navPinned()?'Unpin from the top':'Pin to top of every page'; });
const $=id=>document.getElementById(id);
let joining=null, last=null, filled=false;
function addrLinks(s){
  if(!s.linked && s.mode=='hotspot') return '<a class="addr" href="http://'+s.ip+'/">'+s.ip+'</a>';
  return '<a class="addr" href="http://'+s.host+'.local/">'+s.host+'.local</a>'+
         '<a class="addr" href="http://'+s.ip+'/">'+s.ip+'</a>';
}
function badgeFor(s){
  if(s.mode=='ethernet') return '<span class="badge ok">Ethernet</span>';
  if(s.mode=='connected') return '<span class="badge ok">Connected</span>';
  if(s.mode=='hotspot' && s.linked) return '<span class="badge ok">Joined '+esc(s.ssid)+'</span>';
  if(s.mode=='hotspot') return '<span class="badge ap">Setup hotspot</span>';
  return '<span class="badge warn">Connecting…</span>';
}
function esc(t){const d=document.createElement('div');d.textContent=t;return d.innerHTML;}

function msg(t,ok){const m=$('msg');m.textContent=t;m.className='status '+(ok?'success':'error');m.style.display='block';
  window.scrollTo(0,0);}
function togglePw(){const p=$('pass');p.type=p.type=='password'?'text':'password';$('pwBtn').textContent=p.type=='password'?'Show':'Hide';}
async function post(url,data){
  const r=await fetch(url,{method:'POST',body:new URLSearchParams(data)});
  return {ok:r.ok,text:await r.text()};
}
async function load(){
  try{
    const s=await (await fetch('/api/status')).json(); last=s;
    const e=s.eth||{};
    $('eLink').innerHTML=e.link?'<span class="badge ok">'+e.speed+' Mbps</span><br>'+(e.full?'Full':'Half')+' duplex'
      :e.ok?'<span class="badge warn">No link</span>':'Not available';
    $('eAddr').innerHTML=e.ip?'<a class="addr" href="http://'+s.host+'.local/">'+s.host+'.local</a><a class="addr" href="http://'+e.ip+'/">'+e.ip+'</a>':(e.link?'Waiting for DHCP…':'—');
    $('eMac').textContent=e.mac||'—';
    $('mode').innerHTML=badgeFor(s);
    $('saved').textContent=s.ssid||'none';
    $('rssi').innerHTML=s.linked?sigHtml(s.rssi):'—';
    $('ap').textContent=s.bssid?s.bssid+' · channel '+s.channel:'—';
    $('addr').innerHTML=addrLinks(s);
    if(joining && s.linked && s.ssid==joining && s.mode=='hotspot'){
      const m=$('msg');m.className='status success';m.style.display='block';
      m.innerHTML='Joined "'+esc(s.ssid)+'". '+
        (s.closesIn>0?'This hotspot closes in '+s.closesIn+' s and your phone will return to your normal Wi-Fi. ':'')+
        'Then open <a href="http://'+s.host+'.local/">'+s.host+'.local</a> '+
        '(or <a href="http://'+s.ip+'/">'+s.ip+'</a> once you\'re back on "'+esc(s.ssid)+'").';
    } else if(joining && s.mode=='connected'){ joining=null; }
    if(!filled){ filled=true; $('host').value=s.host; if(s.ssid)$('ssid').value=s.ssid; }   // once: never over what's being typed
  }catch(e){}
}
async function scan(){
  $('scanBtn').disabled=true;$('scanBtn').textContent='Scanning…';$('nets').innerHTML='';
  for(let i=0;i<20;i++){
    const r=await (await fetch('/api/scan')).json();
    if(r.error){ msg(r.error,false); break; }
    if(i==19) msg('The scan took too long. Try again.',false);
    if(r.networks){
      r.networks.sort((a,b)=>b.rssi-a.rssi);
      $('nets').innerHTML=r.networks.map(n=>
        `<li data-ssid="${esc(n.ssid)}"><span>${esc(n.ssid)}${n.open?'':' 🔒'}${n.aps>1?` <small>(${n.aps} access points, best on ch ${n.ch})</small>`:` <small>(ch ${n.ch})</small>`}</span><span class="rssi">${sigHtml(n.rssi)}</span></li>`).join('')
        ||'<li>No networks found</li>';
      document.querySelectorAll('#nets li[data-ssid]').forEach(li=>li.onclick=()=>{
        $('ssid').value=li.dataset.ssid;$('pass').value='';$('pass').focus();});
      break;
    }
    await new Promise(r=>setTimeout(r,700));
  }
  $('scanBtn').disabled=false;$('scanBtn').textContent='Scan for networks';
}
async function join(){
  const ssid=$('ssid').value.trim();
  if(!ssid){msg('Enter or pick a network name first.',false);return;}
  const r=await post('/api/wifi',{ssid,pass:$('pass').value});
  if(r.ok&&last&&last.mode=='ethernet'){msg('Saved. The device uses "'+ssid+'" whenever Ethernet is down.',true);}
  else if(r.ok){joining=ssid;msg('Saved. Joining "'+ssid+'"… the address will appear here once it connects.',true);}
  else msg(r.text,false);
}
async function saveHost(){
  const name=$('host').value.trim().toLowerCase();
  const r=await post('/api/hostname',{name});
  if(!r.ok){msg(r.text,false);return;}
  // If this page was opened by its .local name, follow the device to its new
  // name. Sign-ins belong to an address, so the new name asks for sign-in again.
  if(location.hostname.endsWith('.local') && location.hostname!==name+'.local'){
    msg('Saved. Moving to http://'+name+'.local … you\'ll need to sign in again there.',true);
    setTimeout(()=>{location.href='http://'+name+'.local/';},2500);
  } else {
    msg('Saved. The device is now '+name+'.local',true);
    load();
  }
}
async function forget(){
  if(!confirm('Forget the saved network and start the setup hotspot?'))return;
  const r=await post('/api/forget',{});
  msg(r.ok?'Forgotten. Connect to the )rawliteral" APP_HOTSPOT_PREFIX R"rawliteral(… hotspot to set it up again.':r.text,r.ok);
}
load(); setInterval(load,2000);
</script></body></html>)rawliteral";

const char FIRMWARE_PAGE[] PROGMEM = PAGE_HEAD("Update - " APP_NAME) R"rawliteral(
<body><div class="container">
  <div id="msg" class="status"></div>

  <div class="card">
    <div class="tiles">
      <div class="status-item"><span>Running</span><span id="ver">…</span></div>
      <div class="status-item"><span>Built</span><span id="built">…</span></div>
      <div class="status-item"><span>Board</span><span id="chip">…</span></div>
      <div class="status-item"><span>State</span><span id="state">…</span></div>
    </div>
  </div>

  <div class="card-cols">
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Install an update</h2>
    <div class="form-group">
      <label>Firmware file (.bin)</label>
      <input type="file" id="file" accept=".bin,application/octet-stream" style="display:none"
             onchange="$('fileName').textContent=this.files[0]?this.files[0].name:'No file chosen'">
      <button class="touch-button secondary" style="display:flex;width:fit-content;margin:0 auto" onclick="$('file').click()">
        <svg width="22" height="22" viewBox="0 0 24 24" fill="white" style="margin-right:8px">
          <path d="M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8l-6-6m4 18H6V4h7v5h5v11Z"/></svg>Choose file</button>
      <p class="file-name" id="fileName">No file chosen</p>
      <p class="hint">Use the <b>-ota.bin</b> file. The -usb.bin file is for USB flashing only.</p>
    </div>
    <div class="progress" id="progWrap" style="display:none"><div class="bar" id="bar"></div></div>
    <p class="hint" id="progText"></p>
    <button class="touch-button" id="upBtn" onclick="upload()">Upload &amp; install</button>
  </div>

  <div class="card" id="slotCard" style="display:none">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Previous version</h2>
    <div class="status-item"><span>Stored version</span><span id="otherVer">…</span></div>
    <button class="touch-button secondary" id="rbBtn" onclick="rollback()">Switch back</button>
    <p class="hint" id="rbHint">Restarts into the previous firmware. Your settings are kept.</p>
  </div>
  </div>
  <div class="card" id="backup">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Backup &amp; restore</h2>
    <p class="hint">One file with the mixer link, channel list, appearance and the musicians (their mixes and saved mixes). Keep it somewhere safe; restoring it brings them back, on this device or a replacement.</p>
    <label class="row" style="justify-content:space-between;cursor:pointer;margin:10px 0">
      <span>Include Wi-Fi, device name and passwords</span>
      <input type="checkbox" id="bkSecrets" style="width:28px;height:28px;flex:none">
    </label>
    <p class="hint">Admin and musician passwords are stored scrambled (never readable), but the Wi-Fi password is in plain text: treat that file like a password. Without this, restored musicians' passwords go back to their names.</p>
    <div class="btn-row" style="margin-top:10px">
      <button class="touch-button" onclick="downloadBackup()">Download</button>
      <button class="touch-button secondary" onclick="$('rsFile').click()">Restore…</button>
    </div>
    <input type="file" id="rsFile" accept=".json,application/json" style="display:none" onchange="restoreFile(this.files[0]);this.value=''">
    <p class="ed-note" id="rsNote"></p>
  </div>
</div>
<script src="/restore.js?v=)rawliteral" FW_VERSION R"rawliteral("></script>
<script>
const $=id=>document.getElementById(id);
function msg(t,ok){const m=$('msg');m.textContent=t;m.className='status '+(ok?'success':'error');m.style.display='block';window.scrollTo(0,0);}
let info=null, busy=false;
async function load(){
  try{
    const f=await (await fetch('/api/fw',{cache:'no-store'})).json();
    render(f);
    return f;
  }catch(e){return null;}
}
function render(f){
    info=f;
    $('ver').textContent=f.version; $('built').textContent=f.built; $('chip').textContent=f.chip;
    $('state').innerHTML=f.pendingVerify?'<span class="badge warn" title="The new firmware is checking it runs properly; if it doesn\'t, the previous version comes back">Confirming…</span>':'<span class="badge ok">Confirmed</span>';
    const o=f.other;
    if(o&&o.hasImage){
      $('slotCard').style.display='block';
      const bad=o.state=='invalid'||o.state=='aborted';
      $('otherVer').innerHTML=(o.version||'unknown')+(bad?' <span class="badge warn">not confirmed</span>':'');
      $('rbBtn').style.display=bad?'none':'';
      $('rbBtn').textContent='Switch back to '+(o.version||'previous');
      $('rbHint').textContent=bad?'That version was never confirmed (it crashed, hung, or was switched away from within 30 s). Upload it again to use it.':
        'Restarts into the previous firmware. Your settings are kept.';
    } else $('slotCard').style.display='none';
}
function done(text,ok){
  msg(text,ok); busy=false; quietLost=false;
  $('progWrap').style.display='none'; $('progText').textContent=''; $('upBtn').disabled=false; load();
}
// Follow an update or switch-back through the restart and, for a new
// install, through the 30 s confirmation (or the automatic rollback).
// Compares firmware slots, not version names, so re-installing the same
// version (or a build with an unchanged name) is followed correctly.
function follow(prevVer,prevSlot){
  busy=true; quietLost=true;
  const t0=Date.now(); let wentDown=false, phase='restart', newVer=null;
  const tick=async()=>{
    const secs=Math.round((Date.now()-t0)/1000);
    let f=null;
    try{const r=await fetch('/api/fw',{cache:'no-store'}); if(r.ok) f=await r.json();}catch(e){}
    if(!f) wentDown=true;
    if(phase=='restart'){
      $('progText').textContent='Restarting… '+secs+' s';
      if(f && (wentDown||secs>8)){
        if(f.running.label===prevSlot){ done('Still running '+prevVer+'. The new firmware did not start and was rolled back.',false); return; }
        newVer=f.version; render(f);
        if(!f.pendingVerify){ done('Now running '+newVer+'.',true); return; }
        phase='confirm';
      }
    } else {
      $('progText').textContent='Started '+newVer+', confirming it runs properly… '+secs+' s';
      if(f) render(f);
      if(f && f.running.label===prevSlot){ done(newVer+' failed to start and was rolled back to '+prevVer+'.',false); return; }
      if(f && !f.pendingVerify){ done(newVer+' installed and confirmed.',true); return; }
    }
    if(secs>150){ done('The device hasn\'t settled after 150 s. Check its power and network, then reload this page.',false); return; }
    setTimeout(tick,1500);
  };
  setTimeout(tick,2500);
}
async function upload(){
  const f=$('file').files[0];
  if(!f){msg('Choose a .bin file first.',false);return;}
  if(/(\.merged|-usb)\.bin$/i.test(f.name)){msg('That\'s the USB image (-usb.bin). Choose the -ota.bin file.',false);return;}
  if(info && info.other && info.other.size && f.size>info.other.size){
    msg('File is too big for this board ('+Math.round(f.size/1024)+' KB; the limit is '+Math.round(info.other.size/1024)+' KB).',false);return;}
  const first=new Uint8Array(await f.slice(0,1).arrayBuffer());
  if(first[0]!==0xE9){msg('This isn\'t ESP32 firmware.',false);return;}
  const fd=new FormData(); fd.append('firmware',f,f.name);
  const x=new XMLHttpRequest();
  x.open('POST','/api/fw/upload');
  $('upBtn').disabled=true; busy=true; $('progWrap').style.display='block'; $('bar').style.width='0%';
  $('msg').style.display='none';
  x.upload.onprogress=e=>{ if(e.lengthComputable){const p=Math.round(e.loaded*100/e.total);
    $('bar').style.width=p+'%'; $('progText').textContent='Uploading… '+p+'%';}};
  x.onload=()=>{
    if(x.status==200){ $('bar').style.width='100%'; follow(info.version,info.running.label); }
    else done(x.responseText||('Upload failed ('+x.status+')'),false);
  };
  x.onerror=()=>done('Upload interrupted. Check the connection and try again.',false);
  x.send(fd);
}
async function rollback(){
  if(!confirm('Restart into the previous firmware?'))return;
  const prev=info.version, prevSlot=info.running.label;
  const r=await fetch('/api/fw/rollback',{method:'POST'});
  if(r.ok){ $('upBtn').disabled=true; $('progWrap').style.display='none'; follow(prev,prevSlot); } else msg(await r.text(),false);
}
load(); setInterval(()=>{ if(!busy) load(); },5000);
async function post(url,data){const r=await fetch(url,{method:'POST',body:new URLSearchParams(data)});return {ok:r.ok,text:await r.text()};}
// ---- backup / restore ----
function downloadBackup(){ location.href='/api/backup'+($('bkSecrets').checked?'?secrets=1':''); }
function restoreFile(f){ restoreBackup(f,{msg,note:t=>$('rsNote').textContent=t}); }
</script></body></html>)rawliteral";

const char SETUP_PAGE[] PROGMEM = PAGE_HEAD("Setup - " APP_NAME) R"rawliteral(
<body><div class="container">
  <h1>Welcome</h1>
  <div id="msg" class="status"></div>
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Create the admin password</h2>
    <p class="hint">The admin manages the network, firmware, the mixer link and who can sign in. Keep this password somewhere safe.</p>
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
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Replacing a device?</h2>
    <p class="hint">Restore a backup file instead. If the backup includes the admin password, it becomes this device's password: no need to create one above. If it doesn't, fill in a new admin password above first.</p>
    <button class="touch-button secondary" onclick="$('rsFile').click()">Restore a backup…</button>
    <input type="file" id="rsFile" accept=".json,application/json" style="display:none" onchange="restore(this.files[0]);this.value=''">
    <p class="ed-note" id="rsNote"></p>
  </div>
  <div class="info"><p>Keep it safe. A forgotten admin password: on the LilyGO board hold its BOOT button 10 seconds and let go; otherwise re-flash the device and restore a backup.</p></div>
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
  catch(e){ $('go').disabled=false; msg('Lost contact with the device. If it restarted with its setup hotspot, join ")rawliteral" APP_HOTSPOT_PREFIX R"rawliteral(…" and open http://192.168.4.1/',false); return; }
  if(!r.ok){$('go').disabled=false;msg(await r.text(),false);return;}
  next();
}
async function next(){
  let s=null; try{s=await (await fetch('/api/status')).json();}catch(e){}
  location.href=(s&&!s.ssid&&s.mode!='ethernet')?'/network':'/';
}
function newPw(){
  const pw=$('pw').value;
  if(pw.length<8 || pw!==$('pw2').value) return null;
  return pw;
}
async function restore(f){
  const ok=await restoreBackup(f,{msg,note:t=>$('rsNote').textContent=t,firstRun:true,setupPw:newPw});
  if(ok){ $('go').disabled=true; if(!/Wi-Fi/.test($('msg').textContent)) setTimeout(next,2500); }
}
</script>
<script src="/restore.js?v=)rawliteral" FW_VERSION R"rawliteral("></script></body></html>)rawliteral";

const char LOGIN_PAGE[] PROGMEM = PAGE_HEAD("Sign in - " APP_NAME) R"rawliteral(
<body><div class="container">
  )rawliteral" "<h1>" APP_NAME "</h1>" R"rawliteral(
  <div id="msg" class="status"></div>
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Sign in</h2>
    <div class="form-group" id="whoG" style="display:none">
      <label for="who">Who are you?</label>
      <select id="who" onchange="hint()"></select>
    </div>
    <div class="form-group">
      <label for="pw">Password</label>
      <input type="password" id="pw" maxlength="64" autocomplete="current-password">
      <p class="hint" id="pwHint">Admin password.</p>
    </div>
    <button class="touch-button" id="go" onclick="login()">Sign in</button>
  </div>
</div>
<script>
const $=id=>document.getElementById(id);
const q=new URLSearchParams(location.search);
const next=(q.get('next')||'/').startsWith('/')?(q.get('next')||'/'):'/';
const esc=t=>{const d=document.createElement('div');d.textContent=t;return d.innerHTML;};
function msg(t,ok){const m=$('msg');m.textContent=t;m.className='status '+(ok?'success':'error');m.style.display='block';window.scrollTo(0,0);}
function who(){ return $('whoG').style.display=='none'?'admin':$('who').value; }
function hint(){
  $('pwHint').textContent=who()=='admin'?'Admin password.':'Forgot your password? Ask the sound desk to reset it.';
}
async function names(){
  try{
    const n=await (await fetch('/api/login/names')).json();
    if(!n.length) return;
    let last=''; try{ last=localStorage.getItem('signinName')||''; }catch(e){}
    $('who').innerHTML='<option value="" disabled>Pick your name</option>'+n.map(x=>`<option>${esc(x)}</option>`).join('')+'<option value="admin">Admin (sound desk)</option>';
    $('who').value=[...n,'admin'].includes(last)?last:'';
    $('whoG').style.display='';
    hint();
  }catch(e){}
}
async function login(){
  const name=who();
  if(!name){ msg('Pick your name first.',false); return; }
  $('go').disabled=true;
  const r=await fetch('/api/login',{method:'POST',body:new URLSearchParams({name:name=='admin'?'':name,pw:$('pw').value})});
  $('go').disabled=false;
  if(!r.ok){msg(await r.text(),false);$('pw').select();return;}
  try{ localStorage.setItem('signinName',name); }catch(e){}
  location.href=r.headers.get('X-Role')=='user'?'/':next;
}
names().then(()=>$('pw').focus());
</script></body></html>)rawliteral";


const char USERS_PAGE[] PROGMEM = PAGE_HEAD("Users - " APP_NAME) R"rawliteral(
<body><div class="container">
  <div id="msg" class="status"></div>
  <div class="card" id="musCard">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Musicians <span class="hint" id="musCount"></span></h2>
    <p class="hint">Each musician signs in with their name and sees only the mixes ticked for them. A new musician's password is their name; they choose their own the first time they sign in. Tap a musician to edit them.</p>
    <div id="musList"></div>
    <h3 class="sub">Add a musician</h3>
    <div class="form-group"><label for="addName">Name (as it shows on the sign-in list)</label>
      <input type="text" id="addName" maxlength="16" autocapitalize="words" autocorrect="off" spellcheck="false"></div>
    <label>Mixes they may use</label>
    <div class="auxgrid" id="addAux"></div>
    <button class="touch-button" onclick="addMus()">Add musician</button>
    <p class="hint" style="margin-top:14px"><a href="/card" style="color:var(--accent-lt)">Print a sign-in card</a> with a QR code for the stage.</p>
  </div>

  <div class="card-cols">
  <div class="col">
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">This device</h2>
    <div class="status-item"><span>Signed in as</span><span>Admin</span></div>
    <button class="touch-button secondary" onclick="navSignOut()">Sign out</button>
  </div>
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Signed-in devices</h2>
    <div class="status-item"><span>Devices signed in</span><span id="sess">…</span></div>
    <button class="touch-button danger" onclick="signOutAll()">Sign out all devices</button>
    <p class="hint">Includes this one. Sign-ins otherwise last 30 days from last use.</p>
  </div>
  </div>
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Change admin password</h2>
    <div class="form-group"><label for="cur">Current admin password</label>
      <input type="password" id="cur" maxlength="64" autocomplete="current-password"></div>
    <div class="form-group"><label for="nw">New admin password (at least 8 characters)</label>
      <input type="password" id="nw" maxlength="64" autocomplete="new-password"></div>
    <div class="form-group"><label for="nw2">Type it again</label>
      <input type="password" id="nw2" maxlength="64" autocomplete="new-password"></div>
    <button class="touch-button" onclick="setAdmin()">Change admin password</button>
  </div>
  </div>
  <div class="info"><p id="recov">Forgot the admin password? Re-flash the device and restore a backup.</p></div>
</div>
<script>
const $=id=>document.getElementById(id);
function msg(t,ok){const m=$('msg');m.textContent=t;m.className='status '+(ok?'success':'error');m.style.display='block';window.scrollTo(0,0);}
async function post(url,data){const r=await fetch(url,{method:'POST',body:new URLSearchParams(data)});return {ok:r.ok,text:await r.text()};}
async function load(){
  try{
    const m=await (await fetch('/api/me')).json();
    $('sess').textContent=m.sessions;
    if(m.button) $('recov').innerHTML='Forgot the admin password? Hold the board\'s <b>BOOT</b> button for 10 seconds and let go: the password is cleared and everyone is signed out (network and settings stay). Holding it 30 seconds erases every setting.';
  }catch(e){}
}
async function signOutAll(){
  if(!confirm('Sign out every device, including this one?'))return;
  await post('/api/users/signoutall',{}); location.href='/login';
}
async function setAdmin(){
  const next=$('nw').value;
  if(next.length<8){msg('Use at least 8 characters.',false);return;}
  if(next!==$('nw2').value){msg('The new passwords don\'t match.',false);return;}
  const r=await post('/api/users/admin',{current:$('cur').value,next});
  msg(r.ok?'Admin password changed.':r.text,r.ok);
  if(r.ok){$('cur').value='';$('nw').value='';$('nw2').value='';}
}
load(); setInterval(load,5000);

// ---- musicians ----
const esc=t=>{const d=document.createElement('div');d.textContent=t;return d.innerHTML;};
let auxNames=[], mus=[], open=-1;
// The M-400's aux name alone (e.g. IEM1 L); the number only for unnamed auxes.
function auxLabel(a){ const n=(auxNames[a-1]||'').trim(); return n||'AUX '+a; }
function auxTicks(box,sel){
  box.innerHTML=Array.from({length:16},(_,k)=>{const a=k+1,on=sel.includes(a);
    return `<label class="${on?'on':''}"><input type="checkbox" value="${a}"${on?' checked':''} onchange="this.parentNode.classList.toggle('on',this.checked)">${esc(auxLabel(a))}</label>`;}).join('');
}
const ticked=box=>[...box.querySelectorAll('input:checked')].map(i=>i.value).join(',');
function when(t){ if(!t) return ''; const d=new Date(t*1000); return d.toLocaleDateString(undefined,{month:'short',day:'numeric'})+' '+d.toLocaleTimeString(undefined,{hour:'numeric',minute:'2-digit'}); }
function drawMus(){
  $('musCount').textContent=mus.length?'('+mus.length+')':'';
  if(!mus.length){ $('musList').innerHTML='<p class="hint">No musicians yet.</p>'; return; }
  $('musList').innerHTML=mus.map(u=>{
    const badges=(u.on?'':'<span class="badge">Off</span>')+(u.must?'<span class="badge warn">New password needed</span>':'');
    const sub=(u.aux.length?u.aux.map(auxLabel).join(', '):'No mixes ticked')+
      (u.mix?' · saved mix from AUX '+u.mix.aux+(u.mix.at?' ('+when(u.mix.at)+')':''):'');
    return `<div class="mus${open===u.id?' open':''}"><div class="mus-head" role="button" tabindex="0" onclick="edit(${u.id})"><b>${esc(u.name)}</b>${badges}<span class="mus-edit">${open===u.id?'Close':'Edit'}</span><span class="mus-sub">${esc(sub)}</span></div>`+
      (open===u.id?`<div class="mus-ed">
        <div class="form-group"><label>Name</label><input type="text" id="edName" maxlength="16" value="${esc(u.name)}" autocorrect="off" spellcheck="false"></div>
        <label class="row" style="justify-content:space-between;cursor:pointer;margin:6px 0"><span>Can sign in</span>
          <input type="checkbox" id="edOn" style="width:28px;height:28px;flex:none"${u.on?' checked':''}></label>
        <label>Mixes they may use</label><div class="auxgrid" id="edAux"></div>
        <div class="btn-row"><button class="touch-button" onclick="saveMus(${u.id})">Save changes</button>
          <button class="touch-button secondary" onclick="resetMus(${u.id})">Reset password</button></div>
        <div class="btn-row" style="margin-top:10px"><button class="touch-button secondary" onclick="signOutMus(${u.id})">Sign out</button>
          <button class="touch-button danger" onclick="delMus(${u.id})">Delete</button></div>
      </div>`:'')+'</div>';
  }).join('');
  const u=mus.find(x=>x.id===open); if(u) auxTicks($('edAux'),u.aux);
}
async function loadMus(){
  try{
    const [l,n]=await Promise.all([fetch('/api/users').then(r=>r.json()),fetch('/api/mixer/names').then(r=>r.json())]);
    mus=l.users; auxNames=n.aux||[];
    if(open>=0&&!mus.find(x=>x.id===open)) open=-1;
    drawMus();
    if(!$('addAux').children.length) auxTicks($('addAux'),[]);
  }catch(e){}
}
function edit(id){ open=open===id?-1:id; drawMus(); }
async function addMus(){
  const name=$('addName').value.trim();
  if(!name){ msg('Type a name first.',false); return; }
  const r=await post('/api/users/add',{name,aux:ticked($('addAux'))});
  if(!r.ok){ msg(r.text,false); return; }
  msg(name+' added. Their first password is their name: "'+name+'".',true);
  $('addName').value=''; auxTicks($('addAux'),[]); loadMus();
}
async function saveMus(id){
  const r=await post('/api/users/update',{id,name:$('edName').value,on:$('edOn').checked?'1':'0',aux:ticked($('edAux'))});
  msg(r.ok?'Saved.':r.text,r.ok); if(r.ok){ open=-1; loadMus(); }
}
async function resetMus(id){
  const u=mus.find(x=>x.id===id);
  if(!confirm('Reset '+u.name+'\'s password to their name ("'+u.name+'")? Their phones are signed out and they pick a new one at the next sign-in.')) return;
  const r=await post('/api/users/reset',{id}); msg(r.ok?u.name+'\'s password is now "'+u.name+'".':r.text,r.ok); loadMus();
}
async function signOutMus(id){
  const r=await post('/api/users/signout',{id}); msg(r.ok?'Signed out.':r.text,r.ok);
}
async function delMus(id){
  const u=mus.find(x=>x.id===id);
  if(!confirm('Delete '+u.name+' and their saved mix?')) return;
  const r=await post('/api/users/delete',{id}); msg(r.ok?u.name+' deleted.':r.text,r.ok); open=-1; loadMus();
}
loadMus();
// Keep the list current (e.g. a musician finishing their first sign-in), but
// not while one is open for editing, so typing isn't wiped.
setInterval(()=>{ if(open<0&&document.visibilityState=='visible') loadMus(); },5000);
</script></body></html>)rawliteral";


// Shared by the Firmware / Backup page and the first-run Setup page.
const char RESTORE_JS[] PROGMEM = R"rawliteral(
// Restores a backup file by replaying it through the normal settings APIs.
// ui: {msg(text,ok), note(text), firstRun, setupPw} where setupPw() returns
// a new admin password (first run, backup without passwords) or null.
async function restoreBackup(f,ui){
  if(!f) return false;
  const msg=ui.msg, note=ui.note||(()=>{});
  const post=async(url,data)=>{const r=await fetch(url,{method:'POST',body:new URLSearchParams(data)});return {ok:r.ok,text:await r.text()};};
  let b; try{ b=JSON.parse(await f.text()); }catch(e){ msg('That file isn\'t a backup (not readable).',false); return false; }
  if(b.app!==")rawliteral" APP_NAME R"rawliteral(" || !b.mixer){ msg('That file isn\'t a backup from this kind of device.',false); return false; }
  if(b.format>1){ msg('That backup is from newer firmware. Update this device first, then restore.',false); return false; }
  let pw=null;
  if(ui.firstRun && !b.secrets){
    pw=ui.setupPw();
    if(pw===null){ msg('This backup has no admin password in it. Fill in a new admin password above, then press Restore again.',false); return false; }
  }
  const nu=(b.users||[]).length;
  const what='the mixer link and channel settings'+(b.users?', '+nu+' musician'+(nu==1?'':'s')+(b.secrets?'':' (their passwords go back to their names)'):'')+(b.secrets?', plus Wi-Fi ('+(b.secrets.ssid||'none')+'), the device name ('+b.host+') and the admin password':'');
  if(!confirm('Restore '+what+' from '+f.name+'?'+(ui.firstRun?'':' This replaces what is on the device now.'))) return false;
  try{
    if(ui.firstRun){
      note('Signing in…');
      const r=b.secrets ? await post('/api/setup/restore',{admin:b.secrets.admin})
                        : await post('/api/setup',{pw});
      if(!r.ok) throw r.text;
    }
    note('Restoring settings…');
    const m=b.mixer;
    let r=await post('/api/mixer/settings',{sim:m.sim?'1':'0',baud:m.baud,timeout:m.timeout,gap:m.gap,shown:m.shown,
      simLatency:m.simLatency,simDrop:m.simDrop,simBusy:m.simBusy,simActivity:m.simActivity});
    if(!r.ok) throw r.text;
    r=await post('/api/settings/ui',{accent:b.accent||''}); if(!r.ok) throw r.text;
    if(b.users){
      note('Restoring musicians…');
      r=await post('/api/users/clear',{}); if(!r.ok) throw r.text;
      for(const u of b.users){
        const mx=u.mix?[u.mix.at||0,u.mix.aux,u.mix.m,u.mix.s.map(x=>x[0]+':'+x[1]).join(',')].join(';'):'';
        r=await post('/api/users/import',{name:u.name,on:u.on?'1':'0',aux:u.aux.join(','),must:u.must?'1':'0',hash:u.hash||'',mix:mx});
        if(!r.ok) throw r.text;
      }
    }
    if(b.secrets){
      r=await post('/api/restore/secrets',{admin:b.secrets.admin,host:b.host,ssid:b.secrets.ssid,pass:b.secrets.pass});
      if(!r.ok) throw r.text;
    }
    note('');
    msg('Restored from '+f.name+'.'+(b.secrets&&b.secrets.ssid?' If the device isn\'t on Ethernet it joins "'+b.secrets.ssid+'"; find it at http://'+b.host+'.local/ (sign in with the backup\'s admin password).':''),true);
    return true;
  }catch(e){ note(''); msg('Restore stopped: '+e,false); return false; }
}
)rawliteral";


// Tab bar on every page and the optional pinned connection line (per browser).
const char NAV_JS[] PROGMEM = R"rawliteral(
// ESP32-M400-Interface tab bar. SPDX-License-Identifier: GPL-3.0-or-later
(function(){
  const TABS=[['/','Mix','Mix'],['/diag','Diagnostics','Diag'],['/settings','Settings','Settings'],
              ['/network','Network','Net'],['/update','Update','Update'],['/users','Users','Users']];
  const here=location.pathname;
  // Browser tab: "<page> - <device name>"
  const PAGE={'/login':'Sign in','/setup':'Setup','/card':'Sign-in card'}; TABS.forEach(t=>PAGE[t[0]]=t[1]);
  const setTitle=n=>{ if(n&&PAGE[here]) document.title=PAGE[here]+' - '+n; };
  // (with a .local name, the page head already set it before the page showed)
  if(/^[0-9.]+$/.test(location.hostname)&&here!='/login'&&here!='/setup') fetch('/api/me').then(r=>r.json()).then(m=>m.role=='admin'?fetch('/api/status').then(r=>r.json()).then(s=>setTitle(s.host)):0).catch(()=>{});
  if(here=='/login'||here=='/setup') return;
  const bar=document.createElement('nav'); bar.className='tabbar'; bar.id='tabbar';
  document.body.prepend(bar);
  let pinT=null;
  const esc=t=>{const d=document.createElement('div');d.textContent=t;return d.innerHTML;};
  window.navSignOut=async()=>{ try{ await fetch('/api/logout',{method:'POST'}); }catch(e){} location.href='/login'; };
  window.navPinned=()=>{ try{ return localStorage.getItem('pinNet')=='1'; }catch(e){ return false; } };
  window.navSetPin=on=>{ try{ localStorage.setItem('pinNet',on?'1':'0'); }catch(e){} pin(); };
  async function tick(){
    const l=document.getElementById('pinLine'); if(!l) return;
    try{
      const s=await (await fetch('/api/status')).json();
      const q=s.rssi>=-67?'ok':s.rssi>=-75?'mid':'bad';
      l.innerHTML=s.mode=='ethernet'?`<span class="dot ok"></span><b>Ethernet</b> ${s.eth.speed} Mbps · ${esc(s.ip)}`:
        s.mode=='hotspot'&&!s.linked?`<b>Hotspot</b> ${esc(s.hotspot)} · ${esc(s.ip)}`:
        s.linked?`<span class="dot ${q}"></span><b>${esc(s.ssid)}</b> · ${s.rssi} dBm · ${esc(s.ip)}`:
        '<span class="dot bad"></span>Connecting…';
      if(s.fw) l.innerHTML+=` <span class="pinfw">· ${esc(s.fw)}</span>`;
    }catch(e){ l.innerHTML='<span class="dot bad"></span>No answer'; }
  }
  function pin(){
    const l=document.getElementById('pinLine');
    clearInterval(pinT);
    if(l){ const on=navPinned(); l.style.display=on?'':'none'; if(on){ if(!l.innerHTML) l.innerHTML='&nbsp;'; tick(); pinT=setInterval(tick,3000); } }
    document.dispatchEvent(new Event('pinchange'));
  }
  window.navPassword=()=>{ if(window.pwFromNav) pwFromNav(); else location.href='/'; };
  function draw(role,name){
    if(role=='admin'){
      bar.innerHTML='<div class="tabs">'+TABS.map(t=>`<a href="${t[0]}"${t[0]==here?' class="on"':''}>`+
        `<span class="lg">${t[1]}</span><span class="sm">${t[2]}</span></a>`).join('')+'</div>'+
        '<div class="pinline" id="pinLine" style="display:none"></div>';
    } else if(role=='user'){
      // A musician: one slim bar, like the DMX Deck's operator bar.
      bar.innerHTML='<div class="tabs op"><span class="opname">User: <b>'+esc(name||'')+'</b></span>'+
        '<a href="#" onclick="navPassword();return false">Password</a>'+
        '<a href="#" class="on" onclick="navSignOut();return false">Sign out</a></div>';
    } else { bar.innerHTML=''; bar.style.display='none'; return; }
    bar.style.display='';
    pin();
  }
  let last=null, lastName=''; try{ last=localStorage.getItem('navRole'); lastName=localStorage.getItem('navName')||''; }catch(e){}
  if(last) draw(last,lastName);
  fetch('/api/me').then(r=>r.json()).then(m=>{
    const name=m.user?m.user.name:'';
    try{ localStorage.setItem('navRole',m.role); localStorage.setItem('navName',name); }catch(e){}
    if(m.role!==last||name!==lastName) draw(m.role,name);
  }).catch(()=>{});
})();
)rawliteral";

// Shared by the Mix and Diagnostics pages: fader strips, dB taper, live link.
const char STRIPS_JS[] PROGMEM = R"rawliteral(
// ESP32-M400-Interface fader strips. SPDX-License-Identifier: GPL-3.0-or-later
//
// Levels from the device are tenths of a dB (-800..100), "INF" for -inf, or
// null when not read yet. A fader works in positions 0..1000 with a
// console-like taper: 0 dB sits at 3/4 of the travel.
const TAPER=[[10,-800],[60,-600],[250,-300],[500,-100],[750,0],[1000,100]];
function dbToPos(l){
  if(l===null||l===undefined||l==='INF') return 0;
  if(l<=TAPER[0][1]) return TAPER[0][0];
  for(let k=1;k<TAPER.length;k++){ const [p1,d1]=TAPER[k-1],[p2,d2]=TAPER[k];
    if(l<=d2) return p1+(l-d1)*(p2-p1)/(d2-d1); }
  return 1000;
}
function posToDb(p){
  if(p<TAPER[0][0]) return 'INF';
  for(let k=1;k<TAPER.length;k++){ const [p1,d1]=TAPER[k-1],[p2,d2]=TAPER[k];
    if(p<=p2) return Math.round(d1+(p-p1)*(d2-d1)/(p2-p1)); }
  return 100;
}
function dbText(l){
  if(l===null||l===undefined) return '—';
  if(l==='INF') return '−∞';
  const v=l/10; return (v>0?'+':'')+v.toFixed(1);
}
// Typed dB ("-6.5", "-inf", "off") to a level, or undefined if not valid.
function parseDb(t){
  t=String(t).trim().toLowerCase().replace('−','-');
  if(t==='-inf'||t==='inf'||t==='off'||t==='-∞') return 'INF';
  const v=parseFloat(t); if(isNaN(v)||v<-80||v>10) return undefined;
  return Math.round(v*10);
}

// Strips(box, layoutBar, onChange, opt) -> {build(labels), set(i,level), held(), count()}
// labels: [{num, name}]. onChange(i, level) while a fader moves.
// Like a physical fader: grab the round handle and slide it; touches elsewhere
// scroll the page. Fader speed, remembered per browser in 'faderSpeed':
//   0 Adaptive (default): follows how fast the finger moves. Slow moves go
//              1/6 as far as the finger (fine trims), quick sweeps go all the way.
//   10 Slow    the handle always moves 1/10 as far as the finger (older 3 or 8 read as 10).
// Moving your finger away from the fader while dragging slows it a further
// 2, 4 or 8 times. Tap the value to type an exact level.
function faderSpeed(){ let v=0; try{ const t=localStorage.getItem('faderSpeed'); v=t===null?0:+t; }catch(e){} return v===10||v===8||v===3?10:0; }
// Handle travel per finger travel for Adaptive, from finger speed in px/ms:
// 1/6 below ~0.1 px/ms, rising with the square of the speed to 1 at ~1.2 px/ms.
function smartGain(v){ return Math.min(1, 1/6 + Math.pow(v/1.3,2)); }
// Layout: rows (phone) or columns, Auto / Rows / Columns remembered per browser.
function Strips(box,bar,onChange,opt){
  opt=opt||{};
  let N=0; const lv=[], pos=[], rows=[], faders=[];
  let held=-1, layout='auto';
  try{ layout=localStorage.getItem('faderLayout')||'auto'; }catch(e){}
  function apply(){
    // Columns per row follow the M-400's 24-fader layers: 24 on wide screens, 12 on
    // desktops and tablets, 8 on phones (so 1x24, 2x12 or 3x8).
    const w=box.clientWidth, fits=n=>w>=n*44+(n-1)*4;
    const cols=!opt.rows&&(layout=='cols'||(layout=='auto'&&fits(8)));
    const n=N>12&&fits(24)?24:N>8&&w>=12*50+11*4?12:8;
    box.className='strips '+(cols?'cols c'+n:'rows')+(opt.cls?' '+opt.cls:'');
    let k=40, g=52;
    if(cols){ const pitch=(w-(n-1)*4)/n; k=Math.max(22,Math.min(40,pitch-8)); g=Math.min(1.5*k,pitch); }
    else { k=w<500?32:40; g=k+4; }
    box.style.setProperty('--k',k+'px'); box.style.setProperty('--g',g+'px');
    if(bar) bar.querySelectorAll('button').forEach(b=>b.className=b.dataset.l==layout?'on':'');
  }
  if(bar) bar.querySelectorAll('button').forEach(b=>b.onclick=()=>{
    layout=b.dataset.l; try{ localStorage.setItem('faderLayout',layout); }catch(e){} apply(); });
  window.addEventListener('resize',apply);
  const esc=t=>{const d=document.createElement('div');d.textContent=t;return d.innerHTML;};
  function build(labels){
    N=labels.length;
    box.innerHTML=labels.map(l=>`<div class="strip"><div class="lbl"><span class="num">${esc(l.num||'')}</span>`+
      `<span class="nm">${esc(l.name||'')}</span></div>`+
      `<div class="fader"><div class="fill"></div><div class="knob"></div></div><span class="v" title="Tap to type a level">—</span></div>`).join('');
    box.querySelectorAll('.strip').forEach((row,i)=>{ rows[i]=row; faders[i]=row.querySelector('.fader');
      drag(i); show(i);
      row.querySelector('.v').onclick=()=>{
        const t=prompt('Level in dB for '+(labels[i].name||labels[i].num)+' (-80 to +10, or "off"):',lv[i]==null||lv[i]==='INF'?'off':(lv[i]/10).toFixed(1));
        if(t===null) return; const l=parseDb(t);
        if(l===undefined){ alert('Use a number from -80 to +10, or "off".'); return; }
        lv[i]=l; pos[i]=dbToPos(l); show(i); onChange(i,l);
      };
    });
    apply();
  }
  function show(i){
    if(!rows[i]) return;
    faders[i].style.setProperty('--f',(pos[i]||0)/1000);
    rows[i].querySelector('.v').textContent=dbText(lv[i]);
    rows[i].classList.toggle('unknown',lv[i]===null||lv[i]===undefined);
  }
  function set(i,l){ if(i===held) return; lv[i]=l; pos[i]=dbToPos(l); show(i); }
  function drag(i){
    const el=faders[i], num=rows[i].querySelector('.num');
    let d=null, numText='';
    const gainFor=off=>{ off=Math.abs(off); return off<50?1:off<110?2:off<170?4:8; };
    el.onpointerdown=e=>{
      if(!e.target.closest('.knob')) return;
      const cols=box.classList.contains('cols'), r=el.getBoundingClientRect();
      d={id:e.pointerId,cols,x:e.clientX,y:e.clientY,p:pos[i]||0,speed:faderSpeed(),t:e.timeStamp,v:0,
         mid:cols?r.left+r.width/2:r.top+r.height/2, len:(cols?r.height:r.width)-el.querySelector('.knob').offsetWidth};
      numText=num.textContent; held=i; el.setPointerCapture(e.pointerId);
    };
    el.onpointermove=e=>{
      if(!d||e.pointerId!==d.id) return;
      const along=d.cols?d.y-e.clientY:e.clientX-d.x, g=gainFor((d.cols?e.clientX:e.clientY)-d.mid);
      const dt=Math.max(1,e.timeStamp-d.t); d.t=e.timeStamp;
      d.v=d.v*0.6+0.4*Math.abs(along)/dt;            // smoothed finger speed
      const k=d.speed?1/d.speed:smartGain(d.v);
      d.p=Math.max(0,Math.min(1000,d.p+along*1000/d.len/g*k)); d.x=e.clientX; d.y=e.clientY;
      num.textContent=g>1?'1/'+g+'×':numText;
      const l=posToDb(d.p);
      pos[i]=d.p;
      if(l!==lv[i]){ lv[i]=l; onChange(i,l); }
      show(i);
    };
    el.onpointerup=el.onpointercancel=()=>{ if(d) num.textContent=numText; d=null; if(held===i) held=-1; };
  }
  return { build, set, held:()=>held, count:()=>N };
}

// Live(onMessage) -> {send(text), up()}: the websocket to the device, with
// reconnecting. onMessage gets each parsed JSON message; onOpen re-sends what
// the page wants (the device forgets a page when its connection drops).
function Live(onMessage,onOpen){
  let ws=null, tries=0, open=false;
  function connect(){
    ws=new WebSocket((location.protocol=='https:'?'wss://':'ws://')+location.host+'/ws');
    ws.onopen=()=>{ open=true; tries=0; lostContact(false); if(onOpen) onOpen(); };
    ws.onmessage=e=>{ try{ onMessage(JSON.parse(e.data)); }catch(x){} };
    ws.onclose=()=>{ open=false; lostContact(true);
      // A closed socket may mean the sign-in ran out: check, then retry
      fetch('/api/me').then(r=>r.json()).then(m=>{ if(m.role=='none') location.href='/login?next='+encodeURIComponent(location.pathname); }).catch(()=>{});
      setTimeout(connect,Math.min(5000,500*(++tries))); };
  }
  connect();
  return { send:t=>{ if(open) ws.send(t); }, up:()=>open };
}
)rawliteral";

// The admin's Mix page (any aux) and a musician's page (their auxes, Save /
// Recall, their password). Which one depends on who's signed in.
const char MIX_PAGE[] PROGMEM = PAGE_HEAD("Mix - " APP_NAME) R"rawliteral(
<body><div class="container mixwide">
  <div id="a2hs" class="a2hs" style="display:none">
    <span class="a2hs-msg">Add to your home screen</span>
    <button class="mini" onclick="$('homeCard').scrollIntoView({behavior:'smooth'})">How</button>
    <button class="mini" onclick="a2hsDismiss()" aria-label="Dismiss">Dismiss</button>
  </div>
  <div class="banner-slot"><div id="banner" class="status ghost">&nbsp;</div></div>
  <div id="msg" class="status"></div>
  <div class="card" id="pwCard" style="display:none">
    <h2 style="color:#2c3e50;border-color:#ecf0f1" id="pwTitle">Change your password</h2>
    <p class="hint" id="pwWhy"></p>
    <div class="form-group" id="curG"><label for="cur">Current password</label>
      <input type="password" id="cur" maxlength="32" autocomplete="current-password"></div>
    <div class="form-group"><label for="nw">New password</label>
      <input type="password" id="nw" maxlength="32" autocomplete="new-password"></div>
    <div class="form-group"><label for="nw2">Type it again</label>
      <input type="password" id="nw2" maxlength="32" autocomplete="new-password"></div>
    <p class="hint">At least 4 letters or numbers, and not your name.</p>
    <div class="btn-row"><button class="touch-button" onclick="setPw()">Save password</button>
      <button class="touch-button secondary" id="pwCancel" onclick="showPw(false)">Cancel</button></div>
  </div>
  <div id="mixArea">
  <div class="card">
    <div class="auxrow">
      <label for="aux">Mix</label>
      <select id="aux" onchange="pick(+this.value)"></select>
    </div>
    <p class="hint" id="scene"></p>
  </div>
  <div class="card" id="noAux" style="display:none">
    <p>No mixes are set up for you yet. Ask the sound desk to tick the one your in-ear pack uses.</p>
  </div>
  <div id="faderArea">
  <div class="card">
    <div class="ftitlerow">
      <h2 style="color:#2c3e50;border-color:#ecf0f1" id="ftitle">Channels</h2>
      <div class="quicksave" id="quickSave" style="display:none">
        <button class="touch-button" onclick="saveMix()">Save</button>
        <button class="touch-button secondary" id="recallBtn2" onclick="recallMix()">Recall</button></div>
    </div>
    <div class="master-card master-in"><div id="master"></div></div>
    <div id="faders"></div>
    <div class="viewctl">
      <div><span class="hint">Fader speed</span>
        <div class="seg" id="speed"><button data-s="0">Adaptive</button><button data-s="10">Slow</button></div></div>
      <div><span class="hint">Layout</span>
        <div class="seg" id="layout"><button data-l="auto">Auto</button><button data-l="rows">Rows</button><button data-l="cols">Columns</button></div></div>
    </div>
    <p class="hint" id="howTo" style="text-align:center"></p>
  </div>
  <div class="card" id="savedCard" style="display:none">
    <div class="btn-row"><button class="touch-button" onclick="saveMix()">Save my mix</button>
      <button class="touch-button secondary" id="recallBtn" onclick="recallMix()">Recall my mix</button></div>
    <p class="hint" id="savedInfo"></p>
  </div>
  <div class="card" id="homeCard">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Home-screen icon</h2>
    <p class="hint" id="homeLead">Put this page on your home screen to open your mix with one tap, like an app:</p>
    <ol id="homeSteps" class="a2hs-steps"></ol>
    <p class="hint">Add it while this Mix page is open: the icon opens whichever page you add it from.</p>
  </div>
  </div>
  </div>
</div>
<script src="/strips.js?v=)rawliteral" FW_VERSION R"rawliteral("></script>
<script>
const $=id=>document.getElementById(id);
function msg(t,ok){const m=$('msg');m.textContent=t;m.className='status '+(ok?'success':'error');m.style.display='block';window.scrollTo(0,0);
  clearTimeout(msg.t); if(ok) msg.t=setTimeout(()=>m.style.display='none',4000);}
async function post(url,data){const r=await fetch(url,{method:'POST',body:new URLSearchParams(data)});return {ok:r.ok,text:await r.text()};}
let names=null, shown=[], aux=0, link=null, me=null, ready=false;   // me: the musician (null = admin)
try{ aux=+localStorage.getItem('mixAux')||1; }catch(e){ aux=1; }
const pend={};                                          // fader moves waiting to go out
setInterval(()=>{ for(const k in pend){ live.send(pend[k]); delete pend[k]; } },40);
const HOWTO={
  0:'Grab a round handle and slide it: slowly for small changes, quickly to go further.',
  10:'Grab a round handle and slide it. It moves a tenth as far as your finger, for very fine changes.'};
function drawSpeed(){
  const v=faderSpeed();
  $('speed').querySelectorAll('button').forEach(b=>b.className=+b.dataset.s==v?'on':'');
  $('howTo').textContent=HOWTO[v]+' Move your finger away from the fader while sliding for even finer control. Tap a level to type one.';
}
$('speed').querySelectorAll('button').forEach(b=>b.onclick=()=>{ try{ localStorage.setItem('faderSpeed',b.dataset.s); }catch(e){} drawSpeed(); });
drawSpeed();
const strips=Strips($('faders'),$('layout'),(i,l)=>{ pend['s'+i]='s:'+shown[i]+','+aux+','+l; });
const master=Strips($('master'),null,(i,l)=>{ pend.m='m:'+aux+','+l; },{rows:true,cls:'master'});
master.build([{num:'',name:'Master Output'}]);
// Mute for the aux master (MUC), beside its fader; follows the console like the levels.
let muted=-1;   // -1 not read yet, 0 on, 1 muted
{ const b=document.createElement('button'); b.id='muteBtn'; b.className='mutebtn'; b.type='button';
  b.onclick=()=>{ if(muted<0||!canMix()) return; muted=muted?0:1; live.send('u:'+aux+','+muted); drawMute(); };
  $('master').querySelector('.strip').appendChild(b); }
function drawMute(){ const b=$('muteBtn'); b.textContent=muted===1?'Muted':'Mute';
  b.classList.toggle('on',muted===1); b.disabled=muted<0; $('master').parentNode.classList.toggle('muted',muted===1); }   // on the card: the strips' class is rewritten on layout
drawMute();
function auxLabel(a){ const n=names&&names.aux[a-1]; return 'AUX '+a+(n?' · '+n:''); }
function auxList(){ return me?me.auxes:Array.from({length:16},(_,k)=>k+1); }
function auxShort(a){ const n=names&&(names.aux[a-1]||'').trim(); return n||'AUX '+a; }
function setTitle(){ $('ftitle').textContent=auxLabel(aux);
  const nm=$('master').querySelector('.nm'); if(nm) nm.textContent=auxShort(aux)+' Master Output'; }
function canMix(){ return !me||!me.mustChange; }
function fillAux(){
  const l=auxList();
  $('aux').innerHTML=l.map(a=>`<option value="${a}">${auxLabel(a)}</option>`).join('');
  $('noAux').style.display=l.length?'none':'';
  $('faderArea').style.display=l.length?'':'none';
  if(l.length&&!l.includes(aux)) pick(l[0]);
  $('aux').value=aux;
}
function pick(a){
  aux=a; try{ localStorage.setItem('mixAux',a); }catch(e){}
  for(let i=0;i<strips.count();i++) strips.set(i,null);
  master.set(0,null); muted=-1; drawMute();
  if(canMix()) live.send('w:'+aux);
  setTitle();
}
function onNames(m){
  const rebuild=!names||names.shown.join()!==m.shown.join()||names.in.join()!==m.in.join();
  names=m; shown=m.shown;
  if(rebuild) strips.build(shown.map(ch=>({num:'CH '+ch,name:m.in[ch-1]||'CH '+ch})));
  if(ready) fillAux(); setTitle(); drawSaved();
  $('scene').textContent=m.scene>=0?'Scene '+String(m.scene).padStart(3,'0')+(m.sceneName?' · '+m.sceneName:''):'';
}
function onAux(m){
  if(m.a!==aux) return;
  m.s.forEach((l,i)=>strips.set(i,l));
  master.set(0,m.m);
  if(m.mu!==undefined){ muted=m.mu; drawMute(); }
}
function onLink(m){
  link=m;
  const b=$('banner');
  let t='', cls='';
  // Fixed text only (no names from the mixer), so innerHTML is safe here.
  if(m.state=='noreply'){ t='The mixer is not answering. Changes are not reaching it.'+(me?'':' <a href="/diag">Diagnostics</a>'); cls='error'; }
  else if(m.sim) { t=me?'Practice mode: not connected to the mixer.':'Simulated mixer, not the M-400. <a href="/settings#link">Change</a>'; cls='warn-box'; }
  b.innerHTML=t||'&nbsp;'; b.className='status '+(t?cls:'ghost');
}
// ---- the musician's own bits ----
function when(t){ if(!t) return ''; const d=new Date(t*1000); return d.toLocaleDateString(undefined,{weekday:'short',month:'short',day:'numeric'})+', '+d.toLocaleTimeString(undefined,{hour:'numeric',minute:'2-digit'}); }
function drawSaved(){     // also redrawn when the aux names arrive
  if(!me) return;
  const s=me.saved;
  $('savedInfo').textContent=s?'Saved from '+auxLabel(s.aux)+(s.at?', '+when(s.at):'')+'. Recall puts it on the mix shown above.':
    'Nothing saved yet. Save keeps this mix\'s levels so you can put them back later, even on another pack.';
  $('recallBtn').disabled=!s; $('recallBtn2').disabled=!s;
}
function drawMe(){
  $('savedCard').style.display=me?'':'none';
  $('quickSave').style.display=me?'':'none';
  if(!me) return;
  drawSaved();
  if(me.mustChange) showPw(true,true);
}
function pwFromNav(){ if(me&&!me.mustChange) showPw(true); }   // the bar's Password link
function showPw(on,forced){
  $('pwCard').style.display=on?'':'none';
  $('mixArea').style.display=on&&forced?'none':'';
  $('curG').style.display=forced?'none':'';
  $('pwCancel').style.display=forced?'none':'';
  $('pwTitle').textContent=forced?'Choose your own password':'Change your password';
  $('pwWhy').textContent=forced?'Welcome, '+me.name+'! Pick a password only you know before you start.':'';
  ['cur','nw','nw2'].forEach(i=>$(i).value='');
  if(on) setTimeout(()=>$(forced?'nw':'cur').focus(),50);
}
async function setPw(){
  const next=$('nw').value;
  if(next!==$('nw2').value){ msg('The two new passwords don\'t match.',false); return; }
  const r=await post('/api/me/password',{current:$('cur').value,next});
  if(!r.ok){ msg(r.text,false); return; }
  msg('Password saved.',true);
  showPw(false); await loadMe();
}
async function saveMix(){
  if(me.saved&&!confirm('Replace your saved mix with what '+auxLabel(aux)+' has now?')) return;
  const r=await post('/api/me/save',{aux});
  if(!r.ok){ msg(r.text,false); return; }
  me=JSON.parse(r.text); drawMe(); msg('Mix saved.',true);
}
async function recallMix(){
  if(!confirm('Put your saved mix on '+auxLabel(aux)+'? This replaces its current levels.')) return;
  const r=await post('/api/me/recall',{aux});
  msg(r.ok?'Your saved mix is on '+auxLabel(aux)+'.':r.text,r.ok);
}
async function loadMe(){
  try{
    const m=await (await fetch('/api/me')).json();
    me=m.role=='user'?m.user:null; tipOff=!!(m.role=='user'?m.user&&m.user.tipOff:m.tipOff);
    drawMe(); fillAux(); a2hsInit();
    if(link) onLink(link);
    ready=true;
    // (Re)open the mix: also after a first-time password change, when the
    // device starts allowing this musician's auxes.
    if(canMix()&&auxList().includes(aux)) live.send('w:'+aux);
  }catch(e){}
}
const live=Live(m=>{
  if(m.t=='names') onNames(m); else if(m.t=='aux') onAux(m); else if(m.t=='link') onLink(m);
  else if(m.t=='me') loadMe();
  else if(m.t=='err') msg(m.msg,false);
  else if(m.t=='full') msg('Too many phones have this page open right now. It keeps trying; closing it on a phone you\'re not using helps.',false);
},()=>{ if(ready&&canMix()&&auxList().includes(aux)) live.send('w:'+aux); });
// "Add to home screen": a small banner (How / Dismiss) and a card with the steps at
// the bottom. The browser's own install prompt needs HTTPS, so this explains the
// steps. Dismiss hides the banner for that musician (or the admin) on every phone; the card stays.
const A2HS_STEPS={
  ios:['Tap the Share button (square with an arrow) in Safari.','Scroll down and tap <b>Add to Home Screen</b>.','Tap <b>Add</b>.'],
  samsung:['Tap the menu (☰) at the bottom.','Tap <b>Add page to</b>, then <b>Home screen</b>.','Tap <b>Add</b>.'],
  firefox:['Tap the menu (⋮).','Expand the menu to show more options.','Tap <b>Add app to Home screen</b>.','Tap <b>Add</b>.'],
  chrome:['Tap the menu (⋮) at the top right.','Scroll down and tap <b>Add to Home screen</b> (or <b>Install and create shortcut</b>).','If it asks, pick <b>Create shortcut</b>.','Tap <b>Add</b>.'],
  desktop:['On a phone or tablet, open this page and use the browser menu’s <b>Add to Home screen</b>.','On a computer, Chrome and Edge can add it from the menu (<b>Cast, save and share</b> › <b>Create shortcut</b> or <b>Apps</b> › <b>Install</b>).']};
function a2hsKind(){ const u=navigator.userAgent;
  if(/iPhone|iPad|iPod/.test(u)||(/Macintosh/.test(u)&&navigator.maxTouchPoints>1)) return 'ios';
  if(/SamsungBrowser/.test(u)) return 'samsung';
  if(/Firefox|FxiOS/.test(u)&&/Android|Mobile/.test(u)) return 'firefox';
  if(/Android/.test(u)) return 'chrome';
  return 'desktop'; }
const fromIcon=()=>{ try{ return matchMedia('(display-mode: standalone)').matches||navigator.standalone===true; }catch(e){ return false; } };
let tipOff=false;   // kept on the device with the musician (or admin), so it follows them to every phone
function a2hsInit(){
  const k=a2hsKind(), icon=fromIcon();
  $('homeLead').textContent=icon?'You opened this from the home-screen icon. To add it on another device:':
    'Put this page on your home screen to open your mix with one tap, like an app:';
  $('homeSteps').innerHTML=A2HS_STEPS[k].map(t=>'<li>'+t+'</li>').join('');
  $('a2hs').style.display=(tipOff||icon||k=='desktop')?'none':''; }
function a2hsDismiss(){ tipOff=true; $('a2hs').style.display='none'; post('/api/me/hidetip',{}).catch(()=>{}); }
loadMe();
</script></body></html>)rawliteral";

// Printable sign-in card: QR code to the mix page (and optionally one to join
// the Wi-Fi). Nothing on it is saved on the device.
const char CARD_PAGE[] PROGMEM = PAGE_HEAD("Sign-in card - " APP_NAME) R"rawliteral(
<style>
.qcard { background:#fff; color:#111; border-radius:12px; padding:28px 24px; text-align:center; max-width:640px; margin:0 auto; }
.qcard h1 { color:#111; font-size:2em; margin:0 0 6px; text-shadow:none; }
.qcard p { color:#333; font-size:1.15em; margin:4px 0 14px; }
.qrow { display:flex; gap:24px; justify-content:center; flex-wrap:wrap; }
.qbox { flex:0 1 260px; }
.qbox img { width:100%; max-width:260px; display:block; margin:0 auto; }
.qbox b { display:block; font-size:1.1em; color:#111; }
.qstep { font-size:1.15em; font-weight:700; color:#111; margin:18px 0 0 !important; }
.qbox span { display:block; color:#444; font-size:.95em; word-break:break-all; min-height:1.3em; margin:2px 0 6px; }
/* Print only the card: no tabs, no status line, and no browser header/footer
   (a zero page margin leaves no room for them; the body supplies the margin). */
@page { margin:0; }
@media print {
  html, body { background:#fff !important; }
  body { padding:1.5cm !important; }
  .noprint, .tabbar, #tabbar, #lostBanner { display:none !important; }
  .container { padding:0 !important; margin:0 auto !important; max-width:none !important; }
  .qcard { box-shadow:none; border:2px solid #000; margin:0 auto; break-inside:avoid; }
}
</style>
<body><div class="container">
  <div id="msg" class="status noprint"></div>
  <div class="card noprint">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Sign-in card</h2>
    <div class="form-group"><label for="addr">The code opens</label><select id="addr" onchange="draw()"></select>
      <p class="hint">The name works on most phones. Pick the number if some Android phones can't open it; then reserve that address for the device in the router so it doesn't change.</p></div>
    <div class="form-group"><label for="ttl">Heading</label><input type="text" id="ttl" maxlength="40" value="Monitor mix" oninput="draw()"></div>
    <h3 class="sub">Wi-Fi code (optional)</h3>
    <p class="hint">A second code that joins the phone to the network the musicians use. Leave the name blank for none. Not saved anywhere.</p>
    <div class="form-group"><label for="wssid">Network name</label><input type="text" id="wssid" maxlength="32" autocapitalize="none" autocorrect="off" spellcheck="false" oninput="draw()"></div>
    <div class="form-group"><label for="wpass">Wi-Fi password</label><input type="text" id="wpass" maxlength="63" autocapitalize="none" autocorrect="off" spellcheck="false" oninput="draw()">
      <label class="row" style="gap:8px;margin-top:8px;cursor:pointer"><input type="checkbox" id="wshow" checked onchange="draw()" style="width:22px;height:22px;flex:none">Print the password under the code</label></div>
    <div class="btn-row"><button class="touch-button" onclick="print()">Print</button>
      <button class="touch-button secondary" onclick="saveCard()">Save as picture</button></div>
    <p class="hint">Save as picture makes a PNG of the card, for sending or for your photos. A long press on a code also saves it as a picture.</p>
  </div>
  <div class="qcard">
    <h1 id="cTtl"></h1>
    <div class="qrow">
      <div class="qbox" id="wBox" style="display:none"><b>1. Join the Wi-Fi</b><span id="wTxt"></span><img id="wImg" alt=""></div>
      <div class="qbox"><b id="mLbl">1. Open the mix page</b><span id="mTxt"></span><img id="mImg" alt=""></div>
    </div>
    <p class="qstep" id="cStep"></p>
    <div>
    </div>
  </div>
</div>
<script>
const $=id=>document.getElementById(id);
const qr=t=>'/api/qr.svg?t='+encodeURIComponent(t);
const wesc=t=>t.replace(/([\;,:"])/g,'\\$1');
// The device draws codes as SVG; turn them into PNG pictures in the browser,
// since photo apps can't show SVG files.
const loadImg=src=>new Promise((ok,no)=>{ const i=new Image(); i.onload=()=>ok(i); i.onerror=no; i.src=src; });
async function qrPng(text){
  // Give the SVG a size: without one, Firefox treats it as 300x150 and the
  // square code comes out squashed.
  // (The device sets one too; replace it rather than adding a second, which
  // makes the SVG invalid.)
  const svg=(await (await fetch(qr(text))).text()).replace(/<svg[^>]*>/,
    t=>t.replace(/\s(width|height)=(['"])[^'"]*\2/g,'').replace('<svg',"<svg width='600' height='600'"));
  const img=await loadImg('data:image/svg+xml;charset=utf-8,'+encodeURIComponent(svg));
  const c=document.createElement('canvas'); c.width=c.height=600;
  const g=c.getContext('2d'); g.imageSmoothingEnabled=false; g.drawImage(img,0,0,600,600);
  return c;
}
let tm, codes={m:null,w:null};
function draw(){
  clearTimeout(tm);
  tm=setTimeout(async()=>{
    const url=$('addr').value;
    $('cTtl').textContent=$('ttl').value;
    $('mTxt').textContent=url;
    const ss=$('wssid').value.trim(), pw=$('wpass').value;
    $('wBox').style.display=ss?'':'none';
    $('mLbl').textContent=(ss?'2. ':'1. ')+'Open the mix page';
    $('cStep').textContent=(ss?'3. ':'2. ')+'Pick your name and sign in.';
    try{
      codes.m=await qrPng(url); $('mImg').src=codes.m.toDataURL('image/png');
      if(ss){
        codes.w=await qrPng('WIFI:T:'+(pw?'WPA':'nopass')+';S:'+wesc(ss)+';'+(pw?'P:'+wesc(pw)+';':'')+';');
        $('wImg').src=codes.w.toDataURL('image/png');
        $('wTxt').textContent=ss+($('wshow').checked&&pw?' · '+pw:'');
      } else codes.w=null;
    }catch(e){ $('msg').textContent='Couldn\'t make the code.'; $('msg').className='status error'; $('msg').style.display='block'; }
  },250);
}
// The whole card as one PNG.
function wrapText(g,t,x,y,maxW,lh){
  const words=t.split(' '); let line='';
  for(const w of words){ const tryL=line?line+' '+w:w; if(g.measureText(tryL).width>maxW&&line){ g.fillText(line,x,y); y+=lh; line=w; } else line=tryL; }
  if(line){ g.fillText(line,x,y); y+=lh; }
  return y;
}
async function saveCard(){
  if(!codes.m) return;
  const boxes=[codes.w?{c:codes.w,l:'1. Join the Wi-Fi',t:$('wTxt').textContent}:null,{c:codes.m,l:$('mLbl').textContent,t:$('mTxt').textContent}].filter(Boolean);
  const Q=520, gap=60, W=Math.max(800,boxes.length*Q+(boxes.length+1)*gap), c=document.createElement('canvas');
  c.width=W; c.height=Q+520;
  const g=c.getContext('2d'); g.fillStyle='#fff'; g.fillRect(0,0,c.width,c.height);
  g.fillStyle='#111'; g.textAlign='center'; g.textBaseline='top';
  g.font='bold 64px system-ui,sans-serif'; let y=wrapText(g,$('ttl').value,W/2,50,W-80,74)+30;
  let bottom=y;
  boxes.forEach((b,i)=>{
    const x=gap+i*(Q+gap)+(W-(boxes.length*Q+(boxes.length+1)*gap))/2;
    g.fillStyle='#111'; g.font='bold 38px system-ui,sans-serif'; g.fillText(b.l,x+Q/2,y);   // step, then its detail, above the code
    g.fillStyle='#444'; g.font='30px system-ui,sans-serif'; wrapText(g,b.t,x+Q/2,y+50,Q,36);
    g.imageSmoothingEnabled=false; g.drawImage(b.c,x,y+100,Q,Q);
    bottom=Math.max(bottom,y+100+Q);
  });
  g.fillStyle='#111'; g.font='bold 40px system-ui,sans-serif'; bottom=wrapText(g,$('cStep').textContent,W/2,bottom+30,W-80,48);
  // trim to what was drawn
  const out=document.createElement('canvas'); out.width=W; out.height=bottom+50;
  out.getContext('2d').drawImage(c,0,0);
  const a=document.createElement('a'); a.download='sign-in-card.png'; a.href=out.toDataURL('image/png'); document.body.appendChild(a); a.click(); a.remove();
}
(async()=>{
  let host='soundboard', ip='';
  try{ const s=await (await fetch('/api/status')).json(); host=s.host; ip=s.ip; }catch(e){}
  const opts=['http://'+host+'.local/'].concat(ip?['http://'+ip+'/']:[]);
  $('addr').innerHTML=opts.map(o=>`<option>${o}</option>`).join('');
  draw();
})();
</script></body></html>)rawliteral";

const char DIAG_PAGE[] PROGMEM = PAGE_HEAD("Diagnostics - " APP_NAME) R"rawliteral(
<body><div class="container">
  <div id="msg" class="status"></div>
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Mixer link</h2>
    <div class="tiles">
      <div class="status-item"><span>Link</span><span id="lMode">…</span></div>
      <div class="status-item"><span>State</span><span id="lState">…</span></div>
      <div class="status-item"><span>M-400 version</span><span id="lVer">…</span></div>
      <div class="status-item"><span>Last answer</span><span id="lLast">…</span></div>
      <div class="status-item"><span>Scene</span><span id="lScene">…</span></div>
      <div class="status-item"><span>Round trip (last · avg · max)</span><span id="lRtt">…</span></div>
      <div class="status-item"><span>Commands / s · queue</span><span id="lRate">…</span></div>
      <div class="status-item"><span>Names read</span><span id="lNames">…</span></div>
      <div class="status-item"><span>Being polled</span><span id="lWatch">…</span></div>
    </div>
    <div class="tiles counters" id="counters"></div>
    <div class="btn-row">
      <button class="touch-button secondary" onclick="post('/api/mixer/clear',{what:'stats'})">Reset counters</button>
      <button class="touch-button secondary" onclick="live.send('n')">Read names again</button>
      <a class="touch-button secondary" href="/settings#link">Link settings</a>
    </div>
  </div>

  <div class="card-cols">
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Send a command</h2>
    <div class="form-group">
      <label for="cmd">Command (without STX and ";")</label>
      <div class="row"><input type="text" id="cmd" class="mono" autocapitalize="characters" autocorrect="off" spellcheck="false" maxlength="60" placeholder="AXQ:I1,AX1">
        <button class="touch-button" style="min-height:52px;padding:10px 18px" onclick="sendCmd()">Send</button></div>
      <p class="hint" id="cmdNote">Commands ending in C change the mixer (with the simulator off, the real one).</p>
    </div>
    <div class="chips" id="quick"></div>
    <h3 class="sub">Build one</h3>
    <div class="builder">
      <div class="form-group"><label for="bCmd">Command</label><select id="bCmd" onchange="bShow()"></select></div>
      <div class="form-group" id="bChG"><label for="bCh">Channel</label><select id="bCh" onchange="bMake()"></select></div>
      <div class="form-group" id="bAuxG"><label for="bAux">AUX</label><select id="bAux" onchange="bMake()"></select></div>
      <div class="form-group" id="bLvG"><label for="bLv">Level (dB or INF)</label><input type="text" id="bLv" class="mono" value="-10.0" oninput="bMake()"></div>
      <div class="form-group" id="bValG"><label for="bVal">Value</label><input type="text" id="bVal" class="mono" value="0" oninput="bMake()"></div>
    </div>
    <p class="hint" id="bHelp"></p>
    <h3 class="sub">Recent</h3>
    <div class="chips" id="hist"></div>
  </div>

  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Tests</h2>
    <div class="form-group"><label for="pingN">Round-trip test: VRQ commands to send</label>
      <div class="row"><input type="number" id="pingN" min="1" max="1000" value="50" inputmode="numeric">
      <button class="touch-button" style="min-height:52px;padding:10px 18px" onclick="ping()">Start round-trip test</button></div></div>
    <div class="form-group"><label for="swAux">Read one whole mix (every shown channel + its level)</label>
      <div class="row"><select id="swAux"></select>
      <button class="touch-button" style="min-height:52px;padding:10px 18px" onclick="sweep()">Start whole-mix read</button></div></div>
    <div class="tiles">
      <div class="status-item"><span>Round-trip test</span><span id="tPing">—</span></div>
      <div class="status-item"><span>Whole-mix read</span><span id="tSweep">—</span></div>
    </div>
    <p class="hint">Polls keep running alongside the tests, so close Mix pages on other devices for clean numbers.</p>
  </div>
  </div>

  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Traffic</h2>
    <div class="logbar">
      <label class="chk"><input type="checkbox" id="lgLive" checked onchange="logMode()"> Live</label>
      <label class="chk"><input type="checkbox" id="lgPolls" onchange="logMode()"> Show polls</label>
      <span style="flex:1"></span>
      <button class="mini" onclick="$('log').innerHTML=''">Clear view</button>
      <a class="mini" href="/api/mixer/log.txt">Download</a>
    </div>
    <div id="log" class="log mono"></div>
    <p class="hint">→ sent · ← received (round trip in ms) · ! problem. The device keeps the last 200 lines; routine polls only while "Show polls" is on.</p>
  </div>
</div>
<script src="/strips.js?v=)rawliteral" FW_VERSION R"rawliteral("></script>
<script>
const $=id=>document.getElementById(id);
function msg(t,ok){const m=$('msg');m.textContent=t;m.className='status '+(ok?'success':'error');m.style.display='block';window.scrollTo(0,0);}
async function post(url,data){const r=await fetch(url,{method:'POST',body:new URLSearchParams(data)});return {ok:r.ok,text:await r.text()};}
const esc=t=>{const d=document.createElement('div');d.textContent=t;return d.innerHTML;};
let names={in:[],aux:[]};

// ---- link status ----
const COUNTERS=[['tx','Sent'],['ack','ack'],['rep','Replies'],['err0','ERR 0 syntax'],['err2','ERR 2 busy'],
  ['err5','ERR 5 range'],['err6','ERR other'],['tmo','Timeouts'],['retry','Retries'],['fail','Failed'],['unexp','Unexpected']];
$('counters').innerHTML=COUNTERS.map(c=>`<div class="status-item"><span>${c[1]}</span><span id="c_${c[0]}">0</span></div>`).join('');
function onLink(m){
  $('lMode').innerHTML=m.sim?'<span class="badge warn">Simulated</span>':'Serial · TX '+m.tx+' RX '+m.rx+' · '+m.baud+' bps';
  $('lState').innerHTML={ok:'<span class="badge ok">Answering</span>',noreply:'<span class="badge bad">No reply</span>',
    waiting:'<span class="badge warn">Waiting</span>',starting:'Starting'}[m.state]+(m.xoff?' <span class="badge warn">Xoff</span>':'');
  $('lVer').textContent=m.version?m.version.split(',')[0]:'—'; $('lVer').title=m.version?'System, panel, fader: '+m.version:'';
  $('lLast').textContent=m.lastOk<0?'never':m.lastOk<1000?'now':(m.lastOk/1000).toFixed(0)+' s ago';
  $('lScene').textContent=m.scene>=0?String(m.scene).padStart(3,'0')+(m.sceneName?' · '+m.sceneName:''):m.scene==-1?'none recalled':'—';
  $('lRtt').textContent=m.rtt.last+' · '+m.rtt.avg+' · '+m.rtt.max+' ms';
  $('lRate').textContent=m.rate+' · '+m.queue;
  $('lNames').textContent=m.names+' / 64';
  $('lWatch').textContent=m.watch.length?m.watch.map(a=>'AUX '+a).join(', '):'nothing (keep-alive only)';
  for(const c of COUNTERS){ const e=$('c_'+c[0]); e.textContent=m.c[c[0]];
    e.parentNode.classList.toggle('bad',m.c[c[0]]>0&&['err0','err5','err6','tmo','fail','unexp'].includes(c[0])); }
}

// ---- traffic log ----
const ARROW=['→','←','·','!'];
function onLog(m){
  if(!$('lgLive').checked) return;
  const box=$('log'), atEnd=box.scrollHeight-box.scrollTop-box.clientHeight<30;
  const frag=document.createDocumentFragment();
  for(const [seq,ms,dir,poll,rtt,text] of m.e){
    const d=document.createElement('div'); d.className='l d'+dir+(poll?' poll':'');
    d.innerHTML=`<span class="t">${(ms/1000).toFixed(3)}</span><span class="a">${ARROW[dir]}</span><span class="x">${esc(text)}</span>`+
      (dir==1||dir==3?`<span class="r">${rtt?rtt+' ms':''}</span>`:'');
    frag.appendChild(d);
  }
  box.appendChild(frag);
  while(box.childNodes.length>400) box.removeChild(box.firstChild);
  if(atEnd) box.scrollTop=box.scrollHeight;
}
function logMode(){ live.send('l:'+($('lgLive').checked?1:0)+','+($('lgPolls').checked?1:0)); }

// ---- command console ----
const QUICK=['VRQ','SCQ','CNQ:I1','CNQ:AX1','AXQ:I1,AX1','FDQ:AX1','MUQ:AX1','PNQ:I1','XYZ'];
$('quick').innerHTML=QUICK.map(q=>`<button class="chip" title="${q=='XYZ'?'A bad command: expect ERR:0':''}">${q}</button>`).join('');
$('quick').querySelectorAll('button').forEach(b=>b.onclick=()=>{ $('cmd').value=b.textContent; sendCmd(); });
let hist=[]; try{ hist=JSON.parse(localStorage.getItem('cmdHist')||'[]'); }catch(e){}
function drawHist(){ $('hist').innerHTML=hist.map(h=>`<button class="chip">${esc(h)}</button>`).join('')||'<span class="hint">None yet.</span>';
  $('hist').querySelectorAll('button').forEach(b=>b.onclick=()=>{ $('cmd').value=b.textContent; $('cmd').focus(); }); }
drawHist();
function sendCmd(){
  let c=$('cmd').value.trim().toUpperCase(); if(!c) return;
  $('cmd').value=c;
  if(c.length>=3&&c[2]=='C'&&!(link&&link.sim)&&!confirm('Send '+c+' to the mixer? It changes a setting on the real M-400.')) return;
  live.send('r:'+c);
  hist=[c,...hist.filter(h=>h!==c)].slice(0,12); try{ localStorage.setItem('cmdHist',JSON.stringify(hist)); }catch(e){}
  drawHist();
  if(!$('lgLive').checked){ $('lgLive').checked=true; logMode(); }
}

// ---- command builder ----
const B={
  AXQ:['Read a send level','ch','aux'], AXC:['Set a send level','ch','aux','lv'],
  FDQ:['Read a fader (AUX master)','fch'], FDC:['Set a fader (AUX master)','fch','lv'],
  CNQ:['Read a name','nch'], MUQ:['Read a mute','fch'], MUC:['Set a mute (0/1)','fch','val'],
  PNQ:['Read a pan','ch'], SCQ:['Current scene'], SCC:['Recall a scene (000-299)','val'], VRQ:['Version']};
$('bCmd').innerHTML=Object.keys(B).map(k=>`<option value="${k}">${k} · ${B[k][0]}</option>`).join('');
function chOpts(withAux){
  let o=Array.from({length:48},(_,k)=>`<option value="I${k+1}">I${k+1}${names.in[k]?' · '+esc(names.in[k]):''}</option>`).join('');
  if(withAux) o=Array.from({length:16},(_,k)=>`<option value="AX${k+1}">AX${k+1}${names.aux[k]?' · '+esc(names.aux[k]):''}</option>`).join('')+o+'<option value="MAL">MAL</option>';
  return o;
}
function auxOpts(){ return Array.from({length:16},(_,k)=>`<option value="${k+1}">AUX ${k+1}${names.aux[k]?' · '+esc(names.aux[k]):''}</option>`).join(''); }
let bKind='';
function bShow(){
  const k=$('bCmd').value, f=B[k];
  const chKind=f.includes('ch')?'ch':f.includes('fch')?'fch':f.includes('nch')?'nch':'';
  if(chKind!==bKind){ const keep=$('bCh').value; $('bCh').innerHTML=chOpts(chKind!='ch'); $('bCh').value=keep; if(!$('bCh').value) $('bCh').selectedIndex=0; bKind=chKind; }
  $('bChG').style.display=chKind?'':'none';
  $('bAuxG').style.display=f.includes('aux')?'':'none';
  $('bLvG').style.display=f.includes('lv')?'':'none';
  $('bValG').style.display=f.includes('val')?'':'none';
  $('bHelp').textContent=f[0]+'.';
  bMake();
}
function bMake(){
  const k=$('bCmd').value, f=B[k], p=[];
  if($('bChG').style.display!='none') p.push($('bCh').value);
  if(f.includes('aux')) p.push('AX'+$('bAux').value);
  if(f.includes('lv')){ const l=parseDb($('bLv').value); p.push(l===undefined?$('bLv').value.trim():l==='INF'?'INF':(l/10).toFixed(1)); if(k=='AXC') p.push('C'); }
  if(f.includes('val')) p.push(k=='SCC'?String(parseInt($('bVal').value)||0).padStart(3,'0'):$('bVal').value.trim());
  $('cmd').value=k+(p.length?':'+p.join(','):'');
}
function fillPickers(){ $('bAux').innerHTML=auxOpts(); $('swAux').innerHTML=auxOpts(); bKind=''; bShow(); }

// ---- tests ----
let testT=null;
async function ping(){
  const r=await post('/api/mixer/ping',{n:$('pingN').value}); if(!r.ok){ msg(r.text,false); return; } pollTest();
}
async function sweep(){
  const r=await post('/api/mixer/sweep',{aux:$('swAux').value}); if(!r.ok){ msg(r.text,false); return; } pollTest();
}
async function pollTest(){
  clearTimeout(testT);
  try{
    const t=await (await fetch('/api/mixer/test')).json();
    $('tPing').innerHTML=t.total?`${t.ok+t.fail} / ${t.total}${t.done?'':' …'}<br>min ${t.min} · avg ${t.avg} · max ${t.max} ms`+
      (t.fail?`<br><b>${t.fail} without a reply</b>`:'')+(t.done&&t.ms?`<br>${(t.total*1000/t.ms).toFixed(0)} commands/s`:''):'—';
    const s=t.sweep;
    $('tSweep').innerHTML=s.aux?(s.left?'AUX '+s.aux+': '+s.left+' to go…':`AUX ${s.aux}: ${s.ms} ms`+(s.fail?`, <b>${s.fail} failed</b>`:'')):'—';
    if((t.total&&!t.done)||(s.aux&&s.left)) testT=setTimeout(pollTest,300);
  }catch(e){ testT=setTimeout(pollTest,1000); }
}

let link=null;
const live=Live(m=>{
  if(m.t=='link'){ link=m; onLink(m); }
  else if(m.t=='log') onLog(m);
  else if(m.t=='names'){ names=m; fillPickers(); }
  else if(m.t=='err') msg(m.msg,false);
},()=>{ logMode(); });
$('cmd').addEventListener('keydown',e=>{ if(e.key=='Enter'){ e.preventDefault(); e.stopPropagation(); sendCmd(); } },true);
fillPickers(); pollTest();
</script></body></html>)rawliteral";

const char SETTINGS_PAGE[] PROGMEM = PAGE_HEAD("Settings - " APP_NAME) R"rawliteral(
<body><div class="container">
  <div id="msg" class="status"></div>
  <div class="card-cols">
  <div class="card" id="link" style="scroll-margin-top:110px">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Mixer link</h2>
    <div class="seg" id="modeSeg"><button data-v="0">Serial port (M-400)</button><button data-v="1">Simulated mixer</button></div>
    <p class="hint" id="pins"></p>
    <div class="form-group"><label for="baud">Speed (must match the M-400; it starts at 115200)</label>
      <select id="baud"><option>4800</option><option>9600</option><option>14400</option><option>31250</option><option>38400</option><option>57600</option><option>115200</option></select></div>
    <div class="form-group"><label for="timeout">Wait for a reply (ms)</label>
      <input type="number" id="timeout" min="50" max="5000" step="50" inputmode="numeric">
      <p class="hint">After this the command is sent once more, then given up. Default 300.</p></div>
    <div class="form-group"><label for="gap">Pause between polls (ms)</label>
      <input type="number" id="gap" min="0" max="2000" step="5" inputmode="numeric">
      <p class="hint">Polls read the open mixes so the pages follow changes made at the console. Smaller = quicker to follow, busier link. Default 20.</p></div>
    <button class="touch-button" onclick="saveLink()">Save link settings</button>
  </div>
  <div class="col">
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Channels on the mix pages</h2>
    <div class="form-group"><label for="shown">Input channels, in order (up to 24)</label>
      <input type="text" id="shown" autocapitalize="none" autocorrect="off" placeholder="1-8,11-18">
      <p class="hint">Ranges and single channels, e.g. <b>1-8,11-18</b> or <b>1,2,5-9</b>. Names come from the M-400.</p></div>
    <button class="touch-button" onclick="saveShown()">Save channels</button>
  </div>
  <div class="card" id="simCard">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Simulator</h2>
    <p class="hint">A pretend M-400 inside the device, for testing the pages without the mixer. Used when the link is set to Simulated.</p>
    <div class="form-group"><label for="simLatency">Extra reply delay (ms)</label><input type="number" id="simLatency" min="0" max="2000" step="1" inputmode="numeric"></div>
    <div class="form-group"><label for="simDrop">Commands never answered (%)</label><input type="number" id="simDrop" min="0" max="100" step="5" inputmode="numeric"></div>
    <div class="form-group"><label for="simBusy">Commands answered "busy" (%)</label><input type="number" id="simBusy" min="0" max="100" step="5" inputmode="numeric"></div>
    <div class="form-group"><label for="simActivity">Someone at the console moves a fader every (s, 0 = never)</label><input type="number" id="simActivity" min="0" max="3600" step="1" inputmode="numeric">
      <p class="hint">Moves one channel's send by 3-12 dB, on a mix a page has open, so you can watch console changes arrive.</p></div>
    <button class="touch-button" onclick="saveSim()">Save simulator</button>
  </div>
  </div>
  </div>
  <div class="card-cols">
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Accent colour</h2>
    <div class="status-item"><span>Colour</span>
      <input type="color" id="accent" style="width:72px;height:44px;border:0;background:none;padding:0" oninput="pickAccent()"></div>
    <div class="form-group">
      <label for="accentHex">Hex code</label>
      <input type="text" id="accentHex" maxlength="7" autocapitalize="none" autocomplete="off" placeholder="#4a8fcc" oninput="typeAccent()">
      <p class="hint">Buttons, faders and highlights. Default is #4a8fcc.</p>
    </div>
    <div class="btn-row" style="margin-top:10px">
      <button class="touch-button" onclick="saveAccent()">Save colour</button>
      <button class="touch-button secondary" onclick="resetAccent()">Default</button>
    </div>
  </div>
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Home-screen icon</h2>
    <div class="row" id="iconShapes" style="gap:14px;align-items:center;flex-wrap:wrap">
      <img src="/icon-192.png" alt="" style="width:64px;height:64px;border-radius:22%;flex:none">
      <img src="/icon-192.png" alt="" style="width:64px;height:64px;border-radius:34%;flex:none">
      <img src="/icon-192.png" alt="" style="width:64px;height:64px;border-radius:50%;flex:none">
    </div>
    <p class="hint" id="iconHint">Shown when a phone adds this page to its home screen. Phones cut it to their own shape (as above), so keep what matters in the middle.</p>
    <div class="form-group" style="margin-top:10px">
      <input type="file" id="iconFile" accept="image/*" onchange="pickIcon()">
      <p class="hint">Any square-ish picture; it's cropped to a square. Fill the whole square with a background (transparent parts get the colour below) and keep the subject inside the middle 80%.</p>
    </div>
    <div class="status-item"><span>Background</span>
      <input type="color" id="iconBg" value="#ffffff" style="width:72px;height:44px;border:0;background:none;padding:0" oninput="drawIcon()"></div>
    <div class="btn-row" style="margin-top:10px">
      <button class="touch-button" id="iconSave" onclick="saveIcon()" disabled>Save icon</button>
      <button class="touch-button secondary" onclick="defaultIcon()">Default icon</button>
    </div>
  </div>
  <div class="card" id="device">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Device</h2>
    <p class="hint">Factory reset erases every setting: Wi-Fi, device name, passwords, sign-ins and the mixer settings. The firmware stays. Without Ethernet the device restarts with its open setup hotspot.</p>
    <button class="touch-button danger" onclick="factoryReset()">Factory reset…</button>
  </div>
  </div>
</div>
<script>
const $=id=>document.getElementById(id);
function msg(t,ok){const m=$('msg');m.textContent=t;m.className='status '+(ok?'success':'error');m.style.display='block';window.scrollTo(0,0);}
async function post(url,data){const r=await fetch(url,{method:'POST',body:new URLSearchParams(data)});return {ok:r.ok,text:await r.text()};}
let sim=false;
function seg(){ $('modeSeg').querySelectorAll('button').forEach(b=>b.className=(b.dataset.v=='1')==sim?'on':''); }
$('modeSeg').querySelectorAll('button').forEach(b=>b.onclick=()=>{ sim=b.dataset.v=='1'; seg(); });
function show(s){
  sim=s.sim; seg();
  $('pins').innerHTML='Serial port: TX GPIO'+s.tx+', RX GPIO'+s.rx+' (to the RS-232 level shifter, then a straight or null-modem DB9 cable to the M-400).';
  $('baud').value=s.baud; $('timeout').value=s.timeout; $('gap').value=s.gap; $('shown').value=s.shown;
  for(const k of ['simLatency','simDrop','simBusy','simActivity']) $(k).value=s[k];
}
async function load(){ try{ show(await (await fetch('/api/mixer/settings')).json()); }catch(e){} }
async function save(data,what){
  const r=await post('/api/mixer/settings',data);
  if(!r.ok){ msg(r.text,false); return; }
  show(JSON.parse(r.text)); msg(what+' saved.',true);
}
function saveLink(){ save({sim:sim?'1':'0',baud:$('baud').value,timeout:$('timeout').value,gap:$('gap').value},'Link settings'); }
function saveShown(){ save({shown:$('shown').value},'Channels'); }
function saveSim(){ save({simLatency:$('simLatency').value,simDrop:$('simDrop').value,simBusy:$('simBusy').value,simActivity:$('simActivity').value},'Simulator settings'); }
async function factoryReset(){
  const c=prompt('This erases ALL settings, including Wi-Fi and the admin password. Type RESET to confirm.');
  if(c===null)return;
  const r=await post('/api/users/factoryreset',{confirm:c.trim().toUpperCase()});
  if(!r.ok){msg(r.text,false);return;}
  msg('Erasing and restarting. Set it up again at its address, or join the )rawliteral" APP_HOTSPOT_PREFIX R"rawliteral(… hotspot and open http://192.168.4.1/',true);
}
let accentDefault='#4a8fcc';
function previewAccent(){ document.documentElement.style.setProperty('--accent',$('accent').value); }
function pickAccent(){ $('accentHex').value=$('accent').value; previewAccent(); }
function typeAccent(){
  let v=$('accentHex').value.trim(); if(v&&v[0]!='#') v='#'+v;
  if(/^#[0-9a-f]{6}$/i.test(v)){ $('accent').value=v.toLowerCase(); previewAccent(); }
}
let iconImg=null;
function pickIcon(){
  const f=$('iconFile').files[0]; if(!f) return;
  const img=new Image();
  img.onload=()=>{ iconImg=img; drawIcon(); $('iconSave').disabled=false; };
  img.onerror=()=>msg('That file isn\'t a picture this browser can read.',false);
  img.src=URL.createObjectURL(f);
}
function iconTo(size,bg){
  const c=document.createElement('canvas'); c.width=c.height=size;
  const g=c.getContext('2d');
  if(bg){ g.fillStyle=$('iconBg').value; g.fillRect(0,0,size,size); }
  const s=Math.min(iconImg.width,iconImg.height);
  g.drawImage(iconImg,(iconImg.width-s)/2,(iconImg.height-s)/2,s,s,0,0,size,size);
  return c;
}
function showIcon(url,note){
  $('iconShapes').querySelectorAll('img').forEach(i=>i.src=url);
  $('iconHint').textContent=note;
}
function drawIcon(){
  if(!iconImg) return;
  showIcon(iconTo(192,true).toDataURL(),'New icon (not saved yet), as round, squircle and rounded-square phones would cut it.');
}
async function saveIcon(){
  const blob=(c)=>new Promise(res=>c.toBlob(res,'image/png'));
  const fd=new FormData();
  // Android wants a large icon; JPEG keeps it small (the device has 128 kB for files).
  let big=null;
  for(const q of [0.92,0.85,0.75,0.6]){ big=await new Promise(res=>iconTo(512,true).toBlob(res,'image/jpeg',q)); if(big.size<64*1024) break; }
  fd.append('icon-512',big,'icon-512.jpg');
  fd.append('icon-180',await blob(iconTo(180,true)),'icon-180.png');
  const r=await fetch('/api/settings/icon',{method:'POST',body:fd});
  if(!r.ok){ msg(await r.text(),false); return; }
  msg('Icon saved. Phones pick it up when the page is added to the home screen again.',true);
  showIcon('/icon-192.png?'+Date.now(),'Saved. Phones cut it to their own shape (as above).'); $('iconSave').disabled=true;
}
async function defaultIcon(){
  const r=await post('/api/settings/icon/default',{});
  msg(r.ok?'Back to the built-in icon.':r.text,r.ok);
  showIcon('/icon-192.png?'+Date.now(),'Built-in icon.');
}
async function loadAccent(){ try{ const u=await (await fetch('/api/settings/ui')).json(); accentDefault=u.default; $('accent').value=u.accent; $('accentHex').value=u.accent; }catch(e){} }
async function saveAccent(){
  const r=await fetch('/api/settings/ui',{method:'POST',body:new URLSearchParams({accent:$('accent').value})});
  msg(r.ok?'Accent colour saved.':await r.text(),r.ok);
}
function resetAccent(){ $('accent').value=accentDefault; $('accentHex').value=accentDefault; previewAccent(); saveAccent(); }
load(); loadAccent();
</script></body></html>)rawliteral";
