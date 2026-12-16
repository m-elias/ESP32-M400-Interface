// Volume knob: the soundboard's page head, tab bar, Network and Update pages, adapted.
// Copied from firmware/m400_interface/web_pages.h; keep the two looking alike.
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
  "<meta name='theme-color' content='#111827'>" \
  "<title>" title "</title><script>if(!/^[0-9.]+$/.test(location.hostname))" \
  "document.title=document.title.split(' - ')[0]+' - '+location.hostname.replace(/\\.local$/,'');</script><link rel='stylesheet' href='/touch.css?v=" FW_VERSION "'>" \
  "<link rel='stylesheet' href='/theme.css'>" \
  "<script src='/nav.js?v=" FW_VERSION "' defer></script>" \
  "<script>var quietLost=false;" \
  "function lostContact(on){let b=document.getElementById('lostBanner');if(!on&&!b)return;" \
  "if(!b){b=document.createElement('div');b.id='lostBanner';b.className='status error';" \
  "b.style.cssText='position:sticky;top:0;z-index:9';" \
  "b.textContent='Lost contact with the knob. Retrying\u2026';document.body.prepend(b);}" \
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

const char NAV_JS[] PROGMEM = R"rawliteral(
// Volume knob tab bar (the soundboard's, with the knob's tabs). SPDX-License-Identifier: GPL-3.0-or-later
(function(){
  const TABS=[['/','Status','Status'],['/settings','Settings','Settings'],['/network','Network','Net'],['/update','Update','Update']];
  const here=location.pathname;
  // Browser tab: "<page> - <device name>"
  const PAGE={'/login':'Sign in','/setup':'Setup'}; TABS.forEach(t=>PAGE[t[0]]=t[1]);
  const setTitle=n=>{ if(n&&PAGE[here]) document.title=PAGE[here]+' - '+n; };
  // (with a .local name, the page head already set it before the page showed)
  if(/^[0-9.]+$/.test(location.hostname)&&here!='/login'&&here!='/setup') fetch('/api/status').then(r=>r.json()).then(s=>setTitle(s.host)).catch(()=>{});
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

const char NETWORK_PAGE[] PROGMEM = PAGE_HEAD("Network - " APP_NAME) R"rawliteral(
<body><div class="container">
  <div id="msg" class="status"></div>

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
    <p class="hint">The knob will start its setup hotspot.</p>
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
  if(r.ok){joining=ssid;msg('Saved. Joining "'+ssid+'"… the address will appear here once it connects.',true);}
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
    msg('Saved. The knob is now '+name+'.local',true);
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
    <p class="hint">One file with the knob's settings: the soundboard link, max level, brightness and appearance. Keep it somewhere safe; restoring it brings them back, on this knob or a replacement.</p>
    <label class="row" style="justify-content:space-between;cursor:pointer;margin:10px 0">
      <span>Include Wi-Fi, device name and passwords</span>
      <input type="checkbox" id="bkSecrets" style="width:28px;height:28px;flex:none">
    </label>
    <p class="hint">The admin password is stored scrambled (never readable), but the Wi-Fi and soundboard account passwords are in plain text: treat that file like a password.</p>
    <div class="btn-row" style="margin-top:10px">
      <button class="touch-button" onclick="downloadBackup()">Download</button>
      <button class="touch-button secondary" onclick="$('rsFile').click()">Restore…</button>
    </div>
    <input type="file" id="rsFile" accept=".json,application/json" style="display:none" onchange="restoreFile(this.files[0]);this.value=''">
    <p class="ed-note" id="rsNote"></p>
  </div>
</div>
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
async function restoreFile(f){
  if(!f) return;
  let txt; try{ txt=await f.text(); JSON.parse(txt); }catch(e){ msg('That file isn\'t a knob backup.',false); return; }
  if(!confirm('Replace this knob\'s settings with the ones in '+f.name+'?')) return;
  const r=await fetch('/api/restore',{method:'POST',headers:{'Content-Type':'application/json'},body:txt});
  msg(await r.text(),r.ok); $('rsNote').textContent='';
}
</script></body></html>)rawliteral";
