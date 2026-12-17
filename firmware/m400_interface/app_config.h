// ESP32-M400-Interface — names that make this firmware "this project".
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Everything else in the network / firmware-update / sign-in core is generic.
// To reuse it in another project, change these.
#pragma once

#define APP_NAME            "M-400 Monitor Mix"   // page titles and headings
#define APP_BANNER          "ESP32-M400-Interface" // serial start-up banner
#define APP_HOSTNAME        "soundboard"            // default <name>.local
#define APP_HOTSPOT_PREFIX  "M400-Mix-"           // + last 4 hex digits of the MAC
#define APP_FW_MARKER       "M400MIX-FW-VERSION"  // must be in every firmware image
#define APP_COOKIE          "m400mix"             // sign-in cookie name

// ---- the shared web UI (src/webui, esp-webui-core): see its webui_config.h ----

#define WEBUI_TABS "[['/','Mix','Mix'],['/diag','Diagnostics','Diag'],['/settings','Settings','Settings']," \
                   "['/network','Network','Net'],['/update','Update','Update'],['/users','Users','Users']]"
#define WEBUI_EXTRA_TITLES "'/card':'Sign-in card'"
#define WEBUI_APP_NAMESPACES "sys", "mixer", "users", "sched"
#define WEBUI_ADMIN_LABEL "Admin (sound desk)"
#define WEBUI_ACCOUNT_FORGOT "Forgot your password? Ask the sound desk to reset it."

// Home-screen icon and app manifest (web.cpp serves them; ICONVER0 becomes the icon version).
#define WEBUI_HEAD_EXTRA \
  "<meta name='apple-mobile-web-app-capable' content='yes'><meta name='mobile-web-app-capable' content='yes'>" \
  "<meta name='apple-mobile-web-app-title' content='Monitor Mix'>" \
  "<link rel='manifest' href='/manifest.json'><link rel='apple-touch-icon' href='/icon-180.png?v=ICONVER0'>" \
  "<link rel='icon' type='image/png' sizes='32x32' href='/tab-32.png'>" \
  "<link rel='icon' type='image/png' sizes='48x48' href='/tab-48.png'>" \
  "<link rel='icon' type='image/png' sizes='192x192' href='/icon-192.png?v=ICONVER0'>"

// Backup & restore: the soundboard's part (web.cpp appBackup writes it).
#define WEBUI_BACKUP_WHAT "One file with the mixer link, channel list, aux mute schedule, appearance and the musicians " \
  "(their mixes and saved mixes). Without the passwords ticked, restored musicians' passwords go back to their names."
#define WEBUI_BACKUP_FORMAT "1"     // = settings::SCHEMA
#define WEBUI_RESTORE_APP_JS R"js(
    if(!b.mixer) throw 'That file isn\'t a backup from this kind of device.';
    const m=b.mixer;
    let r=await post('/api/mixer/settings',{sim:m.sim?'1':'0',baud:m.baud,timeout:m.timeout,gap:m.gap,shown:m.shown,
      simLatency:m.simLatency,simDrop:m.simDrop,simBusy:m.simBusy,simActivity:m.simActivity});
    if(!r.ok) throw r.text;
    if(b.schedule){
      const s=b.schedule;
      r=await post('/api/schedule',{tz:s.tz,pu:s.powerUp,times:s.times.map(t=>[t.days,t.minute,t.auxes].join(',')).join(';')});
      if(!r.ok) throw r.text;
    }
    if(b.users){
      note('Restoring musicians…');
      r=await post('/api/users/clear',{}); if(!r.ok) throw r.text;
      for(const u of b.users){
        const mx=u.mix?[u.mix.at||0,u.mix.aux,u.mix.m,u.mix.s.map(x=>x[0]+':'+x[1]).join(',')].join(';'):'';
        r=await post('/api/users/import',{name:u.name,on:u.on?'1':'0',aux:u.aux.join(','),must:u.must?'1':'0',hash:u.hash||'',mix:mx});
        if(!r.ok) throw r.text;
      }
    }
)js"
