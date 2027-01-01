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
 * web_handlers_dmr_settings.cpp - DMR/Radio/Hotspot Settings Routes
 *
 * Extracted from web_handlers_settings.cpp.
 * All routes registered here use the global `server` object (extern WebServer server).
 *
 * Routes:
  *   /api/mode-toggle       - enable/disable radio modes
  *   /api/save-callsign + reset
  *   /api/save-station + reset
  *   /api/save-dmr-network + reset
  *   /api/save-hotspot + reset
  *   /api/dmr-text          - text message to the own radio
  *   /api/dmr-favs, /api/dmr-fav-add, /api/dmr-fav-del, /api/dmr-link  - favourite talkgroups
 */

#include "src/mmdvm/bm_policy.h"
#include <Preferences.h>
#include "src/web/handlers/web_handlers_dmr_settings.h"
#include "src/mmdvm/mmdvm_dmr.h"             // dmrSendText()
#include "src/system/system_webserver.h"
#include "src/system/system_logger.h"
#include "include/config.h"

extern String userCallsign;
extern uint32_t userDmrId;
extern uint8_t userDmrSsid;
extern uint32_t dmrRxFreq;
extern uint32_t dmrTxFreq;
extern uint8_t dmrColorCode;
extern uint8_t dmrRfPower;
extern bool   dmrServerEspNow;
extern String dmrServer;
extern String dmrServer2;
extern uint16_t dmrPort;
extern uint16_t dmrLocalPort;
extern String dmrPassword;
extern uint16_t dmrHistorySize;
extern uint16_t dmrActivityTimeout;
extern uint16_t dmrUserCacheSize;
extern uint16_t dmrCallsignCacheSize;
extern uint16_t dmrApiTimeout;
extern String hotspotCallsign;
extern String hotspotSuffix;
extern String hotspotLatitude;
extern String hotspotLongitude;
extern int hotspotHeight;
extern String hotspotLocation;
extern String hotspotDescription;
extern String hotspotUrl;
extern String dmrApiUrl;
extern bool   modeDmrEnabled;
extern volatile bool dmrTestTxRequested;
extern bool dmrSingleTg;
extern bool dmrTalkerAlias;
extern bool dmrSelfOnly;
extern void dmrRequestUnlink();
extern void dmrRequestReconnect();        // mmdvm_dmr.cpp: log out and in on the new master now
extern void mmdvmRadioSettingsChanged();  // mmdvm_mode.cpp: frequency / power to the modem now
extern String qrzLookupUrl;
extern void saveSettings();

// XLX reflector as the DMR network (src/mmdvm/mmdvm_dmr.h, src/system/system_xlxdir.h)
#include "src/mmdvm/xlx_logic.h"
#include "src/system/system_xlxdir.h"
#include "src/system/system_dmrfavs.h"      // favourite talkgroups
#include "src/mmdvm/mmdvm_mode.h"           // mmdvmActiveMode
#include "src/system/system_tgdir.h"        // BrandMeister talkgroup list (/api/bm-talkgroups)
String jsonEscape(const String &s);          // sdcard_handlers.cpp
extern bool   dmrXlxActive();
extern String dmrXlxLabel();
extern bool   dmrXlxLink(const char *num, char module, const char *from);
extern void   dmrXlxOff(const char *from);
extern volatile uint8_t dmrXlxLinkedModule;
extern String dmrXlxNum;

void registerDmrSettingsRoutes()
{
  server.on("/api/bm-quality", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", bmDiagnostics());
  });
  server.on("/api/bm-quality", HTTP_POST, []() {
    String value = server.arg("adaptive");
    if (value != "0" && value != "1") { server.send(400, "text/plain", "Expected 0 or 1"); return; }
    Preferences prefs;
    bool ok = prefs.begin("mmdvm", false) && prefs.putBool("bm_adaptive", value == "1");
    prefs.end();
    if (!ok) { server.send(500, "text/plain", "NVS error"); return; }
    bmSetAdaptive(value == "1");
    server.send(200, "application/json", bmDiagnostics());
  });
  server.on("/api/save-callsign", HTTP_POST, []()
            {
    if (!server.hasArg("callsign")) {
      server.send(400, "text/plain", "ERROR: Missing callsign");
      return;
    }

    String callsign = server.arg("callsign");
    callsign.toUpperCase();

    if (callsign.length() < 3 || callsign.length() > 10) {
      server.send(400, "text/plain", "ERROR: Callsign must be 3-10 characters");
      return;
    }

    userCallsign = callsign;
    saveSettings();

    addLogMessage("[Settings] Callsign updated to: " + userCallsign);
    server.send(200, "text/plain", "Callsign saved: " + userCallsign); });

  server.on("/api/save-station", HTTP_POST, []()
            {
    if (!server.hasArg("callsign") || !server.hasArg("dmrid") || !server.hasArg("ssid")) {
      server.send(400, "text/plain", "ERROR: Missing parameters");
      return;
    }

    String callsign = server.arg("callsign");
    callsign.toUpperCase();
    uint32_t dmrid = server.arg("dmrid").toInt();
    uint8_t ssid = server.arg("ssid").toInt();

    if (callsign.length() < 3 || callsign.length() > 10) {
      server.send(400, "text/plain", "ERROR: Callsign must be 3-10 characters");
      return;
    }

    if (dmrid < 1 || dmrid > 9999999) {
      server.send(400, "text/plain", "ERROR: DMR ID must be 1-7 digits");
      return;
    }

    if (ssid > 99) {
      server.send(400, "text/plain", "ERROR: SSID must be 0-99");
      return;
    }

    userCallsign = callsign;
    userDmrId = dmrid;
    userDmrSsid = ssid;
    saveSettings();

    addLogMessage("[Settings] Station info updated: " + userCallsign + "-" + String(userDmrSsid) + " / " + String(userDmrId));
    server.send(200, "text/plain", "Saved: " + userCallsign + "-" + String(userDmrSsid) + " / " + String(userDmrId)); });

  server.on("/api/reset-station", HTTP_POST, []()
            {
    userCallsign = DMR_CALLSIGN;
    userDmrId = DMR_ID;
    userDmrSsid = DMR_SSID;
    saveSettings();

    addLogMessage("[Settings] Station info reset to defaults: " + userCallsign + "-" + String(userDmrSsid) + " / " + String(userDmrId));
    server.send(200, "text/plain", "Reset to defaults: " + userCallsign + "-" + String(userDmrSsid) + " / " + String(userDmrId)); });

  // DMR Network Settings (server, password, frequencies, color code, rf power)
  server.on("/api/save-dmr-network", HTTP_POST, []()
            {
    String primary = server.arg("server"), backup = server.arg("server2");
    primary.trim();
    backup.trim();
    if ((server.hasArg("source") && server.arg("source") != "brandmeister") ||
        !bmHostAllowed(primary.c_str()) || (backup.length() && !bmHostAllowed(backup.c_str())) ||
        (server.hasArg("port") && server.arg("port") != "62031")) {
      server.send(400, "text/plain", "Use a BrandMeister master on port 62031");
      return;
    }
    long cc = server.arg("colorcode").toInt(), power = server.arg("rfpower").toInt();
    long rx = server.arg("rxfreq").toInt(), tx = server.arg("txfreq").toInt();
    if (server.arg("password").isEmpty() || cc < 1 || cc > 15 ||
        server.arg("rfpower").isEmpty() || power < 0 || power > 255 ||
        rx < 100000000 || rx > 1000000000 || tx < 100000000 || tx > 1000000000) {
      server.send(400, "text/plain", "Check the hotspot password, frequency, color code and power");
      return;
    }
    if (!server.hasArg("server2")) backup = dmrServer2;
    dmrServer = primary;
    dmrServer2 = backup.equalsIgnoreCase(primary) ? String("") : backup;
    dmrPassword = server.arg("password");
    dmrPort = 62031;
    dmrRxFreq = rx;
    dmrTxFreq = tx;
    dmrColorCode = cc;
    dmrRfPower = power;
    saveSettings();
    addLogMessage("[Settings] BrandMeister master: " + primary);
    mmdvmRadioSettingsChanged();
    dmrRequestReconnect();
    server.send(200, "text/plain", "DMR network saved: reconnecting");
  });

  server.on("/api/reset-dmr-network", HTTP_POST, []()
            {
    dmrServer = DMR_SERVER;
    dmrServer2 = DMR_SERVER2;
    dmrPassword = DMR_PASSWORD;
    dmrPort = DMR_PORT;
    dmrRxFreq = DMR_RX_FREQ;
    dmrTxFreq = DMR_TX_FREQ;
    dmrColorCode = DMR_COLOR_CODE;
    dmrRfPower = DMR_RF_POWER;
    saveSettings();

    addLogMessage("[Settings] DMR network reset to defaults");
    mmdvmRadioSettingsChanged();
    if (!dmrServerEspNow) dmrRequestReconnect();
    server.send(200, "text/plain", String("DMR network reset to defaults") + (dmrServerEspNow ? "" : ": reconnecting")); });

  // Disconnect talkgroups (call to 4000), sent by the DMR task; the log shows the result
  server.on("/api/dmr-unlink", HTTP_POST, []()
            {
    if (!modeDmrEnabled) { server.send(200, "text/plain", "DMR mode is off"); return; }
    dmrRequestUnlink();
    addLogMessage("[Settings] Disconnect talkgroups (4000) requested");
    server.send(200, "text/plain", "Disconnect (4000) queued. If your radio is transmitting or the network "
                "is not connected, the log says so."); });

  // Favourite talkgroups of the current network - after fernandofatech's Community Edition fork
  server.on("/api/dmr-favs", HTTP_GET, []()
            {
    extern uint32_t dmrLinkedTg[3];
    DmrFav f[DMR_MAX_FAVS];
    int n = dmrFavsList(f);
    String j = "{\"net\":\"" + jsonEscape(dmrFavsNet()) + "\",\"total\":" + String(dmrFavsTotal()) +
               ",\"max\":" + String(DMR_MAX_FAVS) + ",\"linked\":" + String(dmrLinkedTg[2]) + ",\"items\":[";
    for (int i = 0; i < n; i++) {
      if (i) j += ',';
      j += "{\"tg\":" + String(f[i].tg) + ",\"n\":\"" + jsonEscape(String(f[i].name)) + "\"}";
    }
    server.send(200, "application/json", j + "]}"); });

  server.on("/api/dmr-fav-add", HTTP_POST, []()
            {
    DmrFavResult r = dmrFavsAdd(strtoul(server.arg("tg").c_str(), nullptr, 10), server.arg("name"));
    server.send(r == DFR_ADDED || r == DFR_RENAMED ? 200 : 400, "text/plain", dmrFavsResultText(r)); });

  server.on("/api/dmr-fav-del", HTTP_POST, []()
            {
    bool ok = dmrFavsRemove(strtoul(server.arg("tg").c_str(), nullptr, 10));
    server.send(ok ? 200 : 400, "text/plain", ok ? "Removed from favourites" : "Could not be removed"); });

  // Link a talkgroup: a short key-up from the hotspot on TS2, sent by the DMR task
  server.on("/api/dmr-link", HTTP_POST, []()
            {
    extern void dmrRequestLinkTg(uint32_t tg);
    extern volatile bool dmrLoggedIn, dmrRfRxActive;
    uint32_t tg = strtoul(server.arg("tg").c_str(), nullptr, 10);
    const char *no = !dmrFavValidTg(tg) ? "Not a talkgroup that can be linked"
                   : !modeDmrEnabled || mmdvmActiveMode != MMDVM_MODE_DMR ? "DMR is not the active mode"
                   : !dmrFavsNet().length() ? "Not available on this network"
                   : !dmrLoggedIn ? "Not connected to the DMR network"
                   : dmrRfRxActive ? "Your radio is transmitting: try again after the call" : nullptr;
    if (no) { server.send(400, "text/plain", no); return; }
    dmrRequestLinkTg(tg);
    addLogMessage("[Settings] Link TG " + String(tg) + " requested");
    server.send(200, "text/plain", "Linking TG " + String(tg) + "..."); });

  // One talkgroup at a time: when the radio calls another TG, drop the old ones (4000) and keep the new one
  server.on("/api/dmr-single", HTTP_POST, []()
            {
    dmrSingleTg = server.arg("on") == "1";
    saveSettings();
    addLogMessage(String("[Settings] One talkgroup at a time: ") + (dmrSingleTg ? "on" : "off"));
    server.send(200, "application/json", String("{\"on\":") + (dmrSingleTg ? "true" : "false") + "}"); });

  // Talker Alias: send the looked-up callsign + name to the radio
  server.on("/api/dmr-ta", HTTP_POST, []()
            {
    dmrTalkerAlias = server.arg("on") == "1";
    saveSettings();
    addLogMessage(String("[Settings] Talker Alias to radio: ") + (dmrTalkerAlias ? "on" : "off"));
    server.send(200, "application/json", String("{\"on\":") + (dmrTalkerAlias ? "true" : "false") + "}"); });

  // SelfOnly: only the own DMR ID goes from RF to the network
  // BrandMeister talkgroup list: regions and the talkgroups that match (number or name), 200 at most
  server.on("/api/bm-talkgroups", HTTP_GET, []()
            {
    tgDirRequest();
    TgDirState st = tgDirState();
    const TgDirData *d = tgDirData();
    String q = server.arg("q");
    q.trim();
    q.toLowerCase();
    long g = server.hasArg("g") ? server.arg("g").toInt() : -1;
    String j = "{\"state\":\"";
    j += (d && d->count) ? "ready" : st == TGD_LOADING ? "loading" : st == TGD_FAILED ? "failed" : "empty";
    j += "\",\"total\":" + String(d ? d->count : 0) + ",\"groups\":[";
    for (int i = 0; d && i < d->groupCount; i++) {
      uint16_t k = d->groups[i].key;
      const char *cn = k == TGDIR_WORLDWIDE ? "Worldwide" : k == TGDIR_OTHER ? "Other" : tgDirCountryName(k);
      String name = cn ? String(cn) : "MCC " + String(k);
      if (i) j += ',';
      j += "{\"k\":" + String(k) + ",\"n\":\"" + jsonEscape(name) + "\",\"c\":" + String(d->groups[i].count) + "}";
    }
    j += "],\"items\":[";
    int n = 0, matched = 0;
    for (int i = 0; d && i < d->count; i++) {
      const TgEntry &e = d->entries[i];
      if (g >= 0 && !tgDirInGroup(e.tg, (uint16_t)g)) continue;
      if (q.length()) {
        String hay = String(e.tg) + " " + e.name;
        hay.toLowerCase();
        if (hay.indexOf(q) < 0) continue;
      }
      matched++;
      if (n >= 200) continue;
      if (n++) j += ',';
      j += "{\"tg\":" + String(e.tg) + ",\"n\":\"" + jsonEscape(String(e.name)) + "\"}";
    }
    j += "],\"matched\":" + String(matched) + "}";
    server.send(200, "application/json", j); });

  server.on("/api/dmr-self", HTTP_POST, []()
            {
    dmrSelfOnly = server.arg("on") == "1";
    saveSettings();
    addLogMessage(String("[Settings] DMR self only: ") + (dmrSelfOnly ? "on" : "off"));
    server.send(200, "application/json", String("{\"on\":") + (dmrSelfOnly ? "true" : "false") + "}"); });

  // DMR test transmission: the DMR task checks the modem state and logs the result
  server.on("/api/dmr-test-tx", HTTP_POST, []()
            {
    String cs = userCallsign;
    cs.trim();
    cs.toUpperCase();
    if (!modeDmrEnabled) { server.send(200, "text/plain", "DMR mode is off"); return; }
    if (cs.length() < 3 || cs == "N0CALL" || cs == "NOCALL") {
      server.send(200, "text/plain", "Set your callsign first (Hotspot Config)"); return;
    }
    if (userDmrId == 0 || userDmrId > 16776415) {
      server.send(200, "text/plain", "Set a valid DMR ID first (Hotspot Config)"); return;
    }
    dmrTestTxRequested = true;
    addLogMessage("[Settings] DMR test transmission requested");
    server.send(200, "text/plain", "DMR test transmission queued: " + userCallsign + " (" + String(userDmrId) +
                ") to TG 9, TS2. If the modem is busy, the log says so."); });

  // A text message to the own radio; the DMR task sends it when the radio is quiet
  server.on("/api/dmr-text", HTTP_POST, []() {
    String text = server.arg("text");
    text.trim();
    DmrTextState state = dmrTextState();
    const char *why = !text.length() ? "Type a text first" : state == DMR_TEXT_NOT_DMR ? "The hotspot is not in DMR mode now"
                    : state == DMR_TEXT_NO_ID ? "Set your callsign and DMR ID first (Hotspot Config)"
                    : !dmrSendText(text) ? "Not sent: no letters a radio can show, or too many texts waiting" : nullptr;
    server.send(why ? 400 : 200, "text/plain", why ? why : "The text goes out as soon as the radio is quiet.");
  });

  // Hotspot Info Settings
  server.on("/api/save-hotspot", HTTP_POST, []()
            {
    hotspotCallsign = server.arg("hs_callsign");
    hotspotSuffix = server.arg("hs_suffix");
    hotspotLatitude = server.arg("hs_latitude");
    hotspotLongitude = server.arg("hs_longitude");
    hotspotHeight = server.arg("hs_height").toInt();
    hotspotLocation = server.arg("hs_location");
    hotspotDescription = server.arg("hs_desc");
    hotspotUrl = server.arg("hs_url");
    saveSettings();

    addLogMessage("[Settings] Hotspot info updated: " + hotspotCallsign + "-" + hotspotSuffix);
    server.send(200, "text/plain", "Hotspot info saved: " + hotspotCallsign + "-" + hotspotSuffix); });

  server.on("/api/reset-hotspot", HTTP_POST, []()
            {
    hotspotCallsign = HOTSPOT_CALLSIGN;
    hotspotSuffix = HOTSPOT_SUFFIX;
    hotspotLatitude = HOTSPOT_LATITUDE;
    hotspotLongitude = HOTSPOT_LONGITUDE;
    hotspotHeight = HOTSPOT_HEIGHT;
    hotspotLocation = HOTSPOT_LOCATION;
    hotspotDescription = HOTSPOT_DESCRIPTION;
    hotspotUrl = HOTSPOT_URL;
    saveSettings();

    addLogMessage("[Settings] Hotspot info reset to defaults");
    server.send(200, "text/plain", "Hotspot info reset to defaults"); });

}
