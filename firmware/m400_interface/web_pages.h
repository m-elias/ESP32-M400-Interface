// ESP32-M400-Interface — web pages
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>
#include "app_config.h"
#include "src/webui/pages.h"   // PAGE_HEAD, WEBUI_H2 and the shared cards

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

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
  <div class="col">)rawliteral" WEBUI_CARD_THIS_DEVICE WEBUI_CARD_SIGNED_IN R"rawliteral(</div>
  )rawliteral" WEBUI_CARD_ADMIN_PASSWORD R"rawliteral(
  </div>
  )rawliteral" WEBUI_RECOVERY_INFO R"rawliteral(
</div>
<script>
const $=id=>document.getElementById(id);
async function post(url,data){const r=await fetch(url,{method:'POST',body:new URLSearchParams(data)});return {ok:r.ok,text:await r.text()};}

// ---- musicians ----
const esc=t=>{const d=document.createElement('div');d.textContent=t;return d.innerHTML;};
let auxNames=[], mus=[], open=-1;
// The M-400's aux name alone (e.g. IEM1 L); the number only for unnamed auxes.
// 17 is the main (FOH) mix: listed first.
function auxLabel(a){ if(a==17) return 'Main (FOH)'; const n=(auxNames[a-1]||'').trim(); return n||'AUX '+a; }
// The main mix on a row of its own, apart from the in-ear auxes, with a warning: it moves
// and mutes the house channels, which every in-ear mix hears too.
function auxTicks(box,sel){
  const tick=a=>{const on=sel.includes(a);
    return `<label class="${on?'on':''}"><input type="checkbox" value="${a}"${on?' checked':''} onchange="this.parentNode.classList.toggle('on',this.checked)">${esc(auxLabel(a))}</label>`;};
  box.innerHTML=Array.from({length:16},(_,k)=>tick(k+1)).join('')+
    `<div class="mainrow">${tick(17)}<span class="hint">Moves and mutes the house channels, for everyone's mixes too. Only for people who mix the house.</span></div>`;
}
(()=>{const st=document.createElement('style');st.textContent='.auxgrid .mainrow{grid-column:1/-1;display:flex;align-items:center;gap:12px;flex-wrap:wrap;margin-top:6px;padding-top:10px;border-top:1px solid #3a4658}.auxgrid .mainrow label{flex:none;min-width:130px}.auxgrid .mainrow .hint{flex:1;min-width:180px;margin:0}';document.head.appendChild(st);})();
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
// Each list asks with the version it has and gets just {"same":1} when nothing changed.
let musV=-1, namesV=-1;
async function loadMus(){
  try{
    const l=await (await fetch('/api/users?v='+musV)).json();   // one after another: less memory at once
    const n=await (await fetch('/api/mixer/names?v='+namesV)).json();
    if(l.same&&n.same) return;
    if(!l.same){ mus=l.users; musV=l.v; }
    if(!n.same){ auxNames=n.aux||[]; namesV=n.v; }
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
window.wuiPageLoad=loadMus();   // the shared cards (sign-ins) load after the list
// Keep the list current (e.g. a musician finishing their first sign-in), but
// not while one is open for editing, so typing isn't wiped.
wuiEvery(()=>open<0?loadMus():0,5000);
</script></body></html>)rawliteral";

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
// opt.onMute(i, 0|1): each strip also gets a Mute button, shown while mutes(true).
function Strips(box,bar,onChange,opt){
  opt=opt||{};
  let N=0, muteOn=false; const lv=[], pos=[], rows=[], faders=[], mu=[];
  let held=-1, layout='auto';
  try{ layout=localStorage.getItem('faderLayout')||'auto'; }catch(e){}
  function apply(){
    // Columns per row follow the M-400's 24-fader layers: 24 on wide screens, 12 on
    // desktops and tablets, 8 on phones (so 1x24, 2x12 or 3x8).
    const w=box.clientWidth, fits=n=>w>=n*44+(n-1)*4;
    const cols=!opt.rows&&(layout=='cols'||(layout=='auto'&&fits(8)));
    const n=N>12&&fits(24)?24:N>8&&w>=12*50+11*4?12:8;
    box.className='strips '+(cols?'cols c'+n:'rows')+(opt.cls?' '+opt.cls:'')+(muteOn?' withmute':'');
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
      `<div class="fader"><div class="fill"></div><div class="knob"></div></div><span class="v" title="Tap to type a level">—</span>`+
      (opt.onMute?'<button class="mutebtn cmute" type="button">Mute</button>':'')+`</div>`).join('');
    box.querySelectorAll('.strip').forEach((row,i)=>{ rows[i]=row; faders[i]=row.querySelector('.fader');
      drag(i); show(i);
      const mb=row.querySelector('.cmute');
      if(mb){ showMute(i); mb.onclick=()=>{ if(!(mu[i]>=0)) return; mu[i]=mu[i]?0:1; showMute(i); opt.onMute(i,mu[i]); }; }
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
  function showMute(i){ const b=rows[i]&&rows[i].querySelector('.cmute'); if(!b) return;
    b.textContent=mu[i]===1?'Muted':'Mute'; b.classList.toggle('on',mu[i]===1); b.disabled=!(mu[i]>=0);
    rows[i].classList.toggle('chmuted',muteOn&&mu[i]===1); }
  function setMute(i,m){ mu[i]=m; showMute(i); }
  function mutes(on){ muteOn=on; apply(); for(let i=0;i<N;i++) showMute(i); }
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
  return { build, set, setMute, mutes, held:()=>held, count:()=>N };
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
        <button class="touch-button" data-dirty="off" onclick="saveMix()">Save</button>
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
    <div class="btn-row"><button class="touch-button" data-dirty="off" onclick="saveMix()">Save my mix</button>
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
<style>
/* channel mutes (main mix) */
.strips .cmute { display:none; }
.strips.withmute .cmute { display:block; }
.strips.rows .cmute { margin-left:0; min-width:64px; height:32px; padding:0 8px; }
.strips.cols .cmute { margin:0; min-width:0; width:100%; max-width:56px; height:30px; padding:0; font-size:.8em; }
.strip.chmuted .fader, .strip.chmuted .v { opacity:.45; }
</style>
<script src="/strips.js?v=)rawliteral" FW_VERSION R"rawliteral("></script>
<script>
const $=id=>document.getElementById(id);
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
const MAIN=17;   // the main (FOH) mix: channel faders and mutes, MAIN L as its master
const strips=Strips($('faders'),$('layout'),(i,l)=>{ pend['s'+i]='s:'+shown[i]+','+aux+','+l; },
  {onMute:(i,m)=>{ if(canMix()&&aux===MAIN) live.send('k:'+shown[i]+','+aux+','+m); }});
const master=Strips($('master'),null,(i,l)=>{ pend.m='m:'+aux+','+l; },{rows:true,cls:'master'});
master.build([{num:'',name:'Master Output'}]);
// Mute for the aux master (MUC), beside its fader; follows the console like the levels.
let muted=-1;   // -1 not read yet, 0 on, 1 muted
{ const b=document.createElement('button'); b.id='muteBtn'; b.className='mutebtn'; b.type='button';
  b.onclick=()=>{ if(muted<0||!canMix()) return; muted=muted?0:1; live.send('u:'+aux+','+muted); drawMute(); };
  $('master').querySelector('.strip').appendChild(b); }
function drawMute(){ const b=$('muteBtn'); b.textContent=muted===1?'Muted':'Mute';
  b.classList.toggle('on',muted===1); b.disabled=muted<0; $('master').parentNode.classList.toggle('muted',muted===1);   // on the card: the strips' class is rewritten on layout
  b.style.display=aux===MAIN?'none':''; }   // the main master has no mute here: it would silence the room
drawMute();
function auxLabel(a){ if(a===MAIN) return 'Main (FOH)'; const n=names&&names.aux[a-1]; return 'AUX '+a+(n?' · '+n:''); }
// the main mix first, then the auxes
function auxList(){ const l=me?me.auxes:[MAIN,...Array.from({length:16},(_,k)=>k+1)]; return l.includes(MAIN)?[MAIN,...l.filter(a=>a!==MAIN)]:l; }
function auxShort(a){ if(a===MAIN) return 'Main'; const n=names&&(names.aux[a-1]||'').trim(); return n||'AUX '+a; }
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
  for(let i=0;i<strips.count();i++){ strips.set(i,null); strips.setMute(i,-1); }
  strips.mutes(a===MAIN);
  master.set(0,null); muted=-1; drawMute(); drawSaveVis();
  if(canMix()) live.send('w:'+aux);
  setTitle();
}
function onNames(m){
  const rebuild=!names||names.shown.join()!==m.shown.join()||names.in.join()!==m.in.join();
  names=m; shown=m.shown;
  if(rebuild){ strips.build(shown.map(ch=>({num:'CH '+ch,name:m.in[ch-1]||'CH '+ch}))); strips.mutes(aux===MAIN); }
  if(ready) fillAux(); setTitle(); drawSaved();
  $('scene').textContent=m.scene>=0?'Scene '+String(m.scene).padStart(3,'0')+(m.sceneName?' · '+m.sceneName:''):'';
}
function onAux(m){
  if(m.a!==aux) return;
  m.s.forEach((l,i)=>strips.set(i,l));
  if(m.cm) m.cm.forEach((v,i)=>strips.setMute(i,v));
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
// Save / Recall are for monitor mixes: not on the main mix.
function drawSaveVis(){ const on=!!me&&aux!==MAIN;
  $('savedCard').style.display=on?'':'none'; $('quickSave').style.display=on?'':'none'; }
function drawMe(){
  drawSaveVis();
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
      <button class="touch-button secondary" data-dirty="off" onclick="saveCard()">Save as picture</button></div>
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
      <button class="mini" onclick="clearLog()">Clear log</button>
      <a class="mini" href="/api/mixer/log.txt">Download</a>
    </div>
    <div id="log" class="log mono"></div>
    <p class="hint">→ sent · ← received (round trip in ms) · ! problem. The device keeps the last 80 lines; routine polls only while "Show polls" is on.</p>
  </div>
</div>
<script src="/strips.js?v=)rawliteral" FW_VERSION R"rawliteral("></script>
<script>
const $=id=>document.getElementById(id);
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
  $('lWatch').textContent=m.watch.length?m.watch.map(a=>a==17?'Main':'AUX '+a).join(', '):'nothing (keep-alive only)';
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
// Clears the log on the device too, so it stays cleared after a reload (and for other admin pages).
async function clearLog(){
  $('log').innerHTML='';
  try{ await fetch('/api/mixer/clear',{method:'POST',body:new URLSearchParams({what:'log'})}); }catch(e){}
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
  <div class="cards">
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
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Channels on the mix pages</h2>
    <div class="form-group"><label for="shown">Input channels, in order (up to 24)</label>
      <input type="text" id="shown" autocapitalize="none" autocorrect="off" placeholder="1-8,11-18">
      <p class="hint">Ranges and single channels, e.g. <b>1-8,11-18</b> or <b>1,2,5-9</b>. Names come from the M-400.</p></div>
    <button class="touch-button" onclick="saveShown()">Save channels</button>
  </div>
  <div class="card" id="sched" style="scroll-margin-top:110px">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Mute at M-400 power-up</h2>
    <p class="hint">These auxes are muted every time the M-400 powers up: it answers again after at least the time below without an answer. A shorter gap (a bumped cable) and turning the soundboard off and on while the M-400 stays on don't mute anything.</p>
    <div class="auxgrid" id="puAux"></div>
    <div class="form-group"><label for="puSecs">Counts as a power-up after (seconds without an answer)</label>
      <input type="number" id="puSecs" min="5" max="21600" step="1" inputmode="numeric" oninput="puCheck()">
      <p class="hint"><b id="puSecsAs"></b> A power cycle is the time it's off plus its own start-up. 30 is the shortest safe value; up to 21600 (6 hours), e.g. to mute only after it was off overnight.</p></div>
    <p class="hint" id="puLast" hidden></p>
    <button class="touch-button" id="puSave" data-dirty="own" style="display:block;margin:10px auto 0" onclick="savePu()" disabled>Save power-up mutes</button>
  </div>
  <div class="card">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Unmute times</h2>
    <div class="status-item"><span>Clock</span><span id="clk">…</span></div>
    <div class="form-group"><label for="tz">Time zone</label>
          <select id="tz">
            <optgroup label="Same time all year">
            <option value="MBT5">Manitoba Standard Time (UTC−5)</option>
            <option value="&lt;-06&gt;6">UTC−6 (Saskatchewan, Alberta)</option>
            <option value="&lt;-07&gt;7">UTC−7 (British Columbia)</option>
            <option value="UTC0">UTC</option>
            </optgroup>
            <optgroup label="Clocks change in March and November">
            <option value="PST8PDT,M3.2.0,M11.1.0">Pacific</option>
            <option value="MST7MDT,M3.2.0,M11.1.0">Mountain</option>
            <option value="CST6CDT,M3.2.0,M11.1.0">Central</option>
            <option value="EST5EDT,M3.2.0,M11.1.0">Eastern</option>
            <option value="AST4ADT,M3.2.0,M11.1.0">Atlantic</option>
            <option value="NST3:30NDT,M3.2.0,M11.1.0">Newfoundland</option>
            </optgroup>
          </select>
      <p class="hint">Saved when you pick it.</p></div>
    <p class="hint" id="timesHint">No unmute times yet.</p>
    <button class="touch-button secondary" style="display:block;margin:10px auto 0" onclick="addTime()">Add an unmute time</button>
  </div>
  <div id="times" style="display:contents"></div>
  )rawliteral" WEBUI_CARD_ACCENT R"rawliteral(
  )rawliteral" WEBUI_CARD_ICON R"rawliteral(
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
  )rawliteral" WEBUI_CARD_DEVICE(" and the mixer settings") R"rawliteral(
  </div>
</div>
<script>
const $=id=>document.getElementById(id);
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
// ---- aux mute schedule ----
// Each part saves on its own; its Save button lights up when it has changes to save.
const DAYS=['Sun','Mon','Tue','Wed','Thu','Fri','Sat'];
let schAux=[], saved=[], rows=[], puSaved=0;
const schEsc=t=>{const d=document.createElement('div');d.textContent=t;return d.innerHTML;};
const schLabel=a=>{ const n=(schAux[a-1]||'').trim(); return 'AUX '+a+(n&&n.replace(/\s/g,'').toUpperCase()!='AUX'+a?' · '+n:''); };
function schGrid(id,mask,on){
  return '<div class="auxgrid" id="'+id+'">'+Array.from({length:16},(_,k)=>{const c=mask&(1<<k);
    return `<label class="${c?'on':''}"><input type="checkbox" value="${k}"${c?' checked':''} onchange="this.parentNode.classList.toggle('on',this.checked);${on}">${schEsc(schLabel(k+1))}</label>`;}).join('')+'</div>';
}
const schMask=box=>[...box.querySelectorAll('input:checked')].reduce((m,i)=>m|(1<<+i.value),0);
const same=(a,b)=>a&&b&&a.days==b.days&&a.minute==b.minute&&a.auxes==b.auxes;
// power-up mutes
let pcsSaved=30;
function puCheck(){ const v=+$('puSecs').value, h=Math.floor(v/3600), m=Math.round(v%3600/60); $('puSecsAs').textContent=v>=60?'= '+[h?h+' h':'',m?m+' min':''].filter(Boolean).join(' ')+'.':'';
  const d=schMask($('puAux'))!=puSaved||v!=pcsSaved; $('puSave').disabled=!d; }
async function savePu(){
  const pu=schMask($('puAux')), pcs=+$('puSecs').value;
  if(!(pcs>=5&&pcs<=21600)){ msg('Power-up time: 5 to 21600 seconds (6 hours).',false); return; }
  const r=await post('/api/schedule',{pu,pcs});
  if(!r.ok){msg(r.text,false);return;}
  puSaved=pu; pcsSaved=pcs; puCheck(); showClock(JSON.parse(r.text)); msg('Power-up mutes saved.',true);
}
// unmute times: rows[i] = {saved: index into saved or -1 (new)}
function rowHtml(t,i){
  const hh=String(Math.floor(t.minute/60)).padStart(2,'0'), mm=String(t.minute%60).padStart(2,'0');
  return `<div class="card" id="r${i}">
    <h2 style="color:#2c3e50;border-color:#ecf0f1">Unmute time ${i+1}</h2>
    <div class="seg" id="d${i}">${DAYS.map((d,k)=>`<button type="button" style="padding:10px 0;min-width:0" class="${t.days&(1<<k)?'on':''}" onclick="this.classList.toggle('on');rowCheck(${i})">${d}</button>`).join('')}</div>
    <div class="form-group" style="margin-top:10px"><label for="t${i}">Unmute at</label><input type="time" id="t${i}" value="${hh}:${mm}" style="width:100%;min-height:48px;font-size:18px" oninput="rowCheck(${i})"></div>
    ${schGrid('a'+i,t.auxes,'rowCheck('+i+')')}
    <div class="btn-row" style="margin-top:8px">
      <button class="touch-button" id="s${i}" data-dirty="own" style="flex:1;min-width:150px" onclick="saveRow(${i})" disabled>Save</button>
      <button class="touch-button danger" style="align-self:flex-start" onclick="delRow(${i})">Remove</button></div></div>`;
}
function readRow(i){
  const days=[...$('d'+i).querySelectorAll('button')].reduce((m,b,k)=>m|(b.classList.contains('on')?1<<k:0),0);
  const [h,m]=($('t'+i).value||'00:00').split(':').map(Number);
  return {days,minute:h*60+m,auxes:schMask($('a'+i))};
}
function rowCheck(i){
  const r=rows[i], d=r.saved<0||!same(readRow(i),saved[r.saved]);
  $('s'+i).disabled=!d;
}
function drawTimes(drafts){
  $('times').innerHTML=rows.map((r,i)=>rowHtml(drafts[i],i)).join('');
  $('timesHint').textContent=rows.length?'Each unmute time has its own card ('+rows.length+' of 8).':'No unmute times yet.';
  rows.forEach((r,i)=>rowCheck(i));
}
const drafts=()=>rows.map((r,i)=>readRow(i));
async function postTimes(list){
  const r=await post('/api/schedule',{times:list.map(t=>[t.days,t.minute,t.auxes].join(',')).join(';')});
  if(!r.ok){msg(r.text,false);return null;}
  const s=JSON.parse(r.text); showClock(s); return s.times;
}
async function saveRow(i){
  const t=readRow(i);
  if(!t.days){msg('Pick at least one day.',false);return;}
  if(!t.auxes){msg('Pick at least one aux.',false);return;}
  const ds=drafts(), list=saved.slice();
  if(rows[i].saved<0) list.push(t); else list[rows[i].saved]=t;
  const now=await postTimes(list); if(!now) return;
  saved=now;
  if(rows[i].saved<0) rows[i].saved=saved.length-1;
  drawTimes(ds); msg('Unmute time saved.',true);
}
async function delRow(i){
  const ds=drafts(), r=rows[i];
  if(r.saved>=0){
    if(!confirm('Remove this unmute time?')) return;
    const list=saved.filter((_,k)=>k!=r.saved);
    const now=await postTimes(list); if(!now) return;
    saved=now;
    rows.forEach(x=>{ if(x.saved>r.saved) x.saved--; });
    msg('Unmute time removed.',true);
  }
  rows.splice(i,1); ds.splice(i,1); drawTimes(ds);
}
function addTime(){
  if(rows.length>=8){msg('At most 8 unmute times.',false);return;}
  const ds=drafts(); rows.push({saved:-1}); ds.push({days:1,minute:585,auxes:schMask($('puAux'))}); drawTimes(ds);
}
async function loadSched(){
  try{
    const n=await (await fetch('/api/mixer/names')).json(); schAux=n.aux||[];
    const s=await (await fetch('/api/schedule')).json();
    $('tz').value=s.tz; saved=s.times; puSaved=s.powerUp;
    $('puAux').outerHTML=schGrid('puAux',s.powerUp,'puCheck()'); pcsSaved=s.cycle||30; $('puSecs').value=pcsSaved; puCheck();
    $('puLast').hidden=!s.last; $('puLast').textContent=s.last?'Last time: '+s.last+'.':'';
    rows=saved.map((t,i)=>({saved:i})); drawTimes(saved);
    showClock(s);
  }catch(e){}
}
function showClock(s){ $('clk').textContent=s.clock||'not set yet (needs the internet)'; }
$('tz').onchange=async()=>{
  const r=await post('/api/schedule',{tz:$('tz').value});
  if(!r.ok){msg(r.text,false);return;}
  showClock(JSON.parse(r.text)); msg('Time zone saved.',true);
};
async function save(data,what){
  const r=await post('/api/mixer/settings',data);
  if(!r.ok){ msg(r.text,false); return; }
  show(JSON.parse(r.text)); msg(what+' saved.',true);
}
function saveLink(){ save({sim:sim?'1':'0',baud:$('baud').value,timeout:$('timeout').value,gap:$('gap').value},'Link settings'); }
function saveShown(){ save({shown:$('shown').value},'Channels'); }
function saveSim(){ save({simLatency:$('simLatency').value,simDrop:$('simDrop').value,simBusy:$('simBusy').value,simActivity:$('simActivity').value},'Simulator settings'); }
// One request after another (each open request holds memory on the soundboard): the
// link settings, then the schedule; the shared cards wait for this (wuiPageLoad).
window.wuiPageLoad=(async()=>{ await load(); await loadSched(); })();
wuiPageLoad.then(()=>wuiEvery(async()=>{ try{ showClock(await (await fetch('/api/schedule')).json()); }catch(e){} },30000));
</script></body></html>)rawliteral";
