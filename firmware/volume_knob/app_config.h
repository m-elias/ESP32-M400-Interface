// Volume knob: the names that make this firmware "this project" (used by src/webui too).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#define APP_NAME            "Volume Knob"          // page titles and headings
#define APP_HOSTNAME        "volume-knob"          // default <name>.local
#define APP_HOTSPOT_PREFIX  "VolumeKnob-"          // + last 4 hex digits of the MAC
#define APP_FW_MARKER       "M400KNOB-FW-VERSION"  // must be in every knob firmware image (not the soundboard's)
#define APP_BANNER          "Volume Knob"          // serial start-up banner
#define APP_COOKIE          "volknob"              // sign-in cookie name

// ---- the shared web UI (src/webui, esp-webui-core): see its webui_config.h ----
#define WEBUI_TABS "[['/','Status','Status'],['/settings','Settings','Settings'],['/network','Network','Net'],['/update','Update','Update']]"
#define WEBUI_APP_NAMESPACES "knob"
#define WEBUI_HOMESCREEN 0           // only the admin opens these pages: no home-screen icon
#define WEBUI_RECOVERY_TEXT "Forgot the admin password? Hold the knob's push while it starts (power it off and on) " \
  "and keep holding for 10 seconds: the password is cleared (network and settings stay)."
#define WEBUI_BACKUP_WHAT "One file with the soundboard link, the knob's settings and the appearance."
#define WEBUI_RESTORE_APP_JS R"js(
    const k=b.knob;
    if(!k) throw 'That file isn\'t a backup from this kind of device.';
    let r=await post('/api/knob',Object.assign({host:k.host,user:k.user,aux:k.aux},k.upw?{upw:k.upw}:{}));
    if(!r.ok) throw r.text;
    r=await post('/api/knob',{max:k.max/10,bri:k.bri,off:k.off?'1':'0',rev:k.rev?'1':'0'});
    if(!r.ok) throw r.text;
)js"
