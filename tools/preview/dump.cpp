// Writes the firmware's web pages to files so they can be previewed in a browser.
#include <cstdio>
#include <string>
#ifndef FW_VERSION
#define FW_VERSION "preview"
#endif
#include "src/webui/styles.h"
#include "web_pages.h"
static void put(const char *name, const char *s) {
  std::string path = std::string("out/") + name;
  FILE *f = fopen(path.c_str(), "w"); fputs(s, f); fclose(f);
}
int main() {
  put("touch.css", TOUCH_CSS); put("strips.js", STRIPS_JS); put("restore.js", WEBUI_RESTORE_JS); put("nav.js", WEBUI_NAV_JS);
  put("webui.js", WEBUI_JS);
  put("network.html", WEBUI_NETWORK_PAGE); put("firmware.html", WEBUI_FIRMWARE_PAGE);
  put("setup.html", WEBUI_SETUP_PAGE); put("login.html", WEBUI_LOGIN_PAGE); put("users.html", USERS_PAGE);
  put("mix.html", MIX_PAGE); put("card.html", CARD_PAGE); put("diag.html", DIAG_PAGE); put("settings.html", SETTINGS_PAGE);
}
