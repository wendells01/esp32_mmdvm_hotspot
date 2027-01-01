/*
 * ESP32 MMDVM Hotspot
 * Copyright (c) 2025-2026 PD2EMC and PD8JO
 *
 * Amateur Radio Non-Commercial License: free for licensed radio amateurs,
 * no commercial use without the written consent of the authors.
 * See LICENSE in the project root:
 * https://github.com/javastraat/esp32_mmdvm_hotspot
 */

/*
 * web_handlers_modes.cpp - Multi-mode core and YSF routes. Same login as every other page (the
 * global auth middleware in system_webserver.cpp).
 *
 *   GET  /api/mode-core                 active mode, implemented modes, core counters (+ "ysf" block)
 *   POST /api/mode-select  mode=dmr|ysf|off   switch the active mode now (no reboot), saved
 *   GET  /api/mode-bar?mode=dstar       the mode bar on every mode page: active mode + this mode's state
 *   GET  /api/ysf-status                reflector, link state, counters, last callers
 *   GET  /api/ysf-reflectors?q=&cc=&fav=1&off=0   the list (number, name, description), 300 per page
 *   POST /api/ysf-link     id=12345  or  host=&port=&name=   link and remember a reflector
 *   POST /api/ysf-unlink                unlink (YSFU) and forget the reflector
 *   POST /api/ysf-fav      id=12345     favourite on/off
 *   POST /api/ysf-settings suffix=&hang=&txl=&lodev=&autolink=
 *   GET  /api/fcs-rooms?q=&server=&fav=1   FCS servers and named rooms (first 150 matches)
 *   POST /api/fcs-link     room=00290 (or FCS00290, FCS002-90)   link and remember an FCS room
 *   POST /api/fcs-fav      room=290     favourite on/off
 * FCS: ported from fernandofatech's Community Edition fork, all credit to him.
 */
#include "src/web/handlers/web_handlers_modes.h"
#include "src/system/system_webserver.h"
#include "src/system/system_logger.h"
#include "src/system/system_ysfdir.h"
#include "src/system/system_fcsdir.h"
#include "src/mmdvm/mmdvm_mode.h"
#include "src/mmdvm/mmdvm_ysf.h"
#include "src/mmdvm/mmdvm_dmr.h"
#include "src/mmdvm/mmdvm_dstar.h"
#include "src/mmdvm/mmdvm_m17.h"
#include "src/mmdvm/mmdvm_p25.h"
#include "src/mmdvm/mmdvm_nxdn.h"
#include "src/mmdvm/mmdvm_ysf2dmr.h"
#include "src/mmdvm/mmdvm_nxdn2dmr.h"
#include "src/mmdvm/mmdvm_dmr2nxdn.h"
#include "src/mmdvm/mmdvm_nxdn2ysf.h"
#include "src/mmdvm/mmdvm_p252ysf.h"
#include "src/mmdvm/mmdvm_dmr2ysf.h"

void registerModeRoutes() {
  server.on("/api/mode-core", HTTP_GET, []() { server.send(200, "application/json", mmdvmModeStatusJson()); });

  // The mode bar (web/include/mode_bar.h): is this page's mode the active one, and what is it doing.
  // level: "ok" (green), "warn" (orange: linking / not linked), "bad" (red: refused / failed)
  server.on("/api/mode-bar", HTTP_GET, []() {
    uint8_t mode = mmdvmModeFromName(server.arg("mode").c_str());
    bool on = mode != MMDVM_MODE_NONE && mmdvmActiveMode == mode;
    String state, level = "warn";
    if (on) {
      switch (mode) {
        case MMDVM_MODE_DMR: {
          extern bool dmrServerEspNow;
          String net = dmrXlxActive() ? dmrXlxLabel() : dmrServerInUse() + (dmrOnBackup() ? " (backup server)" : "");
          if (dmrServerEspNow)           { state = "via UniversalMesh"; level = "ok"; }
          else if (dmrLoggedIn)          { state = "connected to " + net; level = "ok"; }
          else if (dmrAuthRefused())     { state = "WRONG PASSWORD (" + net + ")"; level = "bad"; }
          else                           { state = "connecting to " + net + "..."; }
          break;
        }
        default:
          state = "running"; level = "ok";
          break;
      }
    }
    String j = String("{\"active\":\"") + mmdvmActiveModeKey() + "\",\"active_name\":\"" + mmdvmModeName(mmdvmActiveMode) +
               "\",\"switching\":" + (mmdvmModeSwitching() ? "true" : "false") + ",\"on\":" + (on ? "true" : "false") +
               ",\"state\":\"";
    for (unsigned i = 0; i < state.length(); i++) {   // names come from lists and settings: escape for JSON
      char c = state[i];
      if (c == '"' || c == '\\') j += '\\';
      if ((uint8_t)c >= 0x20) j += c;
    }
    j += "\",\"level\":\"" + level + "\"}";
    server.send(200, "application/json", j);
  });

  server.on("/api/mode-select", HTTP_POST, []() {
    String m = server.arg("mode");
    uint8_t mode = (m == "off" || m == "none") ? (uint8_t)MMDVM_MODE_NONE : mmdvmModeFromName(m.c_str());
    if (mode == MMDVM_MODE_NONE && m != "off" && m != "none") { server.send(400, "text/plain", "ERROR: unknown mode"); return; }
    if (!mmdvmRequestMode(mode, "web")) { server.send(400, "text/plain", "ERROR: this mode is not available yet"); return; }
    server.send(200, "text/plain", String("Switching to ") + mmdvmModeName(mode));
  });

}
