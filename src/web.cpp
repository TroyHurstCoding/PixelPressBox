#include "web.h"
#include <ESPmDNS.h>
#include <SD.h>
#include <WebServer.h>
#include <HTTPUpdateServer.h>
#include <Update.h>
#include "render.h"
#include "autoupdate.h"
#include <ArduinoJson.h>
#include "msgraph.h"
#include "settings.h"
#include "todo.h"
#include "webpage_gz.h"  // src/webpage.h, gzipped at build time by tools/gzip_webpage.py
#include "wifinet.h"
#include "motion.h"
#include "games.h"
#include "feeds5.h"

static WebServer server(80);
volatile bool webWantsRestart = false;
volatile bool webSettingsApplied = false;  // settings changed in place: rebuild the playlist
String webTestSound;
volatile bool webNext = false;
volatile bool webToggleFav = false;
volatile int webBusyMode = -1;
volatile int webFocusCmd = -1;
volatile bool webMsLogin = false;
volatile bool webDeskChanged = false;
String webStatusLine;
String webPinRequest;
volatile bool webPinChanged = false;
String webJumpRequest;
volatile bool webJumpChanged = false;
String webDriveJson = "{\"ok\":false,\"status\":\"Checking...\"}";
volatile bool webDriveRefresh = false;
volatile bool webCheckUpdate = false;
volatile int webGameCmd = -2;
String webCardsJson = "{\"pinned\":\"\",\"cards\":[]}";
volatile int webSandCmd = -1;
String webPickemJson = "[]";

static void handleRoot() {
  server.sendHeader("Content-Encoding", "gzip");
  server.send_P(200, "text/html", (const char *)WEB_PAGE_GZ, sizeof(WEB_PAGE_GZ));
}

// names of the sounds on the card, without extensions: ["td","fg","LV_td",...]
static String soundsJson() {
  JsonDocument d;
  JsonArray a = d.to<JsonArray>();
  File dir = SD.open("/sounds");
  if (dir) {
    for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
      String n = f.name();
      int slash = n.lastIndexOf('/');
      if (slash >= 0) n = n.substring(slash + 1);
      int dot = n.lastIndexOf('.');
      if (!f.isDirectory() && !n.startsWith(".") && dot > 0) a.add(n.substring(0, dot));
      f.close();
    }
  }
  String out;
  serializeJson(d, out);
  return out;
}

// Keys, secrets and tokens never leave the clock: /config sends SAVED_MARK in their place (anyone on the WiFi
// can open the page), and /save puts the stored value back wherever the mark comes back unchanged.
static const char *SAVED_MARK = "(saved on the clock)";
static const char *const SECRET_PATHS[][2] = {
    {"yahoo", "client_secret"}, {"yahoo", "refresh_token"},   {"spotify", "client_secret"},
    {"spotify", "refresh_token"}, {"drive_time", "tomtom_key"}, {nullptr, "update_password"}};

static JsonVariant secretAt(JsonDocument &d, const char *obj, const char *key) {
  if (!obj) return d[key].as<JsonVariant>();  // a missing key gives a null variant (left alone by the callers)
  JsonObject o = d[obj].as<JsonObject>();
  return o.isNull() ? JsonVariant() : o[key].as<JsonVariant>();
}

// why the clock last started: a crash, the watchdog or a power dip tells a different story from a normal restart
static const char *bootReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_SW: return "restarted by the clock";
    case ESP_RST_PANIC: return "crash";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "froze (watchdog)";
    case ESP_RST_BROWNOUT: return "power dipped (brownout)";
    case ESP_RST_USB: return "USB reset";
    case ESP_RST_EXT: return "reset button";
    default: return "other";
  }
}

static String maskedConfig() {
  String text = readConfigText();
  JsonDocument d;
  if (deserializeJson(d, text) || !d.is<JsonObject>()) return text;  // broken file: the page needs it as-is to fix it
  for (auto &p : SECRET_PATHS) {
    JsonVariant v = secretAt(d, p[0], p[1]);
    if (!v.isNull() && v.is<const char *>() && strlen(v.as<const char *>())) v.set(SAVED_MARK);
  }
  String out;
  serializeJsonPretty(d, out);
  return out;
}

static void handleSave() {
  if (!server.hasArg("cfg")) return server.send(400, "text/plain", "missing cfg");
  String text = server.arg("cfg");
  JsonDocument in;
  if (deserializeJson(in, text) || !in.is<JsonObject>()) return server.send(400, "text/plain", "Not saved: that isn't valid JSON.");
  JsonDocument old;
  bool oldOk = !deserializeJson(old, readConfigText()) && old.is<JsonObject>();
  bool restored = false;
  for (auto &p : SECRET_PATHS) {
    JsonVariant v = secretAt(in, p[0], p[1]);
    if (v.isNull() || !v.is<const char *>() || strcmp(v.as<const char *>(), SAVED_MARK)) continue;
    JsonVariant o = oldOk ? secretAt(old, p[0], p[1]) : JsonVariant();
    if (!o.isNull() && o.is<const char *>()) v.set(o.as<const char *>());
    else v.set("");  // nothing stored to put back
    restored = true;
  }
  if (restored) {
    text = "";
    serializeJsonPretty(in, text);
  }
  if (!writeConfigText(text)) return server.send(400, "text/plain", "Not saved: the card couldn't be written.");
  // only screens, brightness, night, clock or volume changed: take them over now (this runs on the display task,
  // which holds the data lock); anything else restarts the clock as before
  if (oldOk && settingsLiveOnly(old, in)) {
    applySettingsLive(in);
    webSettingsApplied = true;
    return server.send(200, "text/plain", "applied");
  }
  server.send(200, "text/plain", "restart");
  webWantsRestart = true;
}

static HTTPUpdateServer updater;

void webBegin() {
  MDNS.begin("pixelpressbox");
  // Firmware updates over WiFi: http://pixelpressbox.local/update (user "admin", password from config).
  // The new image goes into the spare app slot, is checked, then the board restarts into it.
  updater.setup(&server, "/update", "admin", CFG.updatePassword);
  Update.onProgress([](size_t done, size_t) {
    otaBytes = done;
    if (!otaOnMainTask()) return;  // automatic update: the display loop draws the progress
    static size_t last = 0;
    if (done - last < 64 * 1024 && done > last) return;  // phone-page upload: redraw every 64 KB
    last = done;
    drawMessage("UPDATING", String((unsigned)(done / 1024)) + " KB", 0x40A0FF);
  });
  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/config", HTTP_GET, [] { server.send(200, "application/json", maskedConfig()); });
  server.on("/sounds", HTTP_GET, [] { server.send(200, "application/json", soundsJson()); });
  // remembered WiFi networks (names only; passwords never leave the clock)
  // motion sensor: live readings for the phone page, and the two-step mounting calibration
  server.on("/motion", HTTP_GET, [] {
    const Motion &m = motion();
    JsonDocument d;
    d["present"] = m.present;
    d["cal"] = m.calibrated;
    d["mount"] = CFG.accelMount;
    d["orient"] = m.orient;
    d["flat"] = m.flat;
    float r[3];
    motionRaw(r);
    JsonArray raw = d["raw"].to<JsonArray>(), g = d["g"].to<JsonArray>();
    for (float v : r) raw.add(roundf(v * 100) / 100);
    for (float v : {m.gx, m.gy, m.gz}) g.add(roundf(v * 100) / 100);
    String out;
    serializeJson(d, out);
    server.send(200, "application/json", out);
  });
  server.on("/motion/cal", HTTP_GET, [] {
    server.send(200, "text/plain", motionCalibrate(constrain(server.arg("s").toInt(), 0, 2)));
    webDeskChanged = true;  // redraw with the new orientation
  });
  server.on("/wifi", HTTP_GET, [] { server.send(200, "application/json", wifiListJson()); });
  server.on("/wifi/add", HTTP_POST, [] {
    bool ok = wifiRemember(server.arg("s"), server.arg("p"));
    server.send(ok ? 200 : 400, "text/plain", ok ? "ok" : "bad network name or password");
  });
  server.on("/wifi/del", HTTP_GET, [] {
    wifiForget(server.arg("s"));
    server.send(200, "text/plain", "ok");
  });
  server.on("/test", HTTP_GET, [] {
    webTestSound = server.arg("s");
    server.send(200, "text/plain", "ok");
  });
  server.on("/next", HTTP_GET, [] {
    webNext = true;
    server.send(200, "text/plain", "ok");
  });
  server.on("/favs", HTTP_GET, [] {
    webToggleFav = true;
    server.send(200, "text/plain", "ok");
  });
  server.on("/game", HTTP_GET, [] {
    int g = server.arg("g").toInt();
    webGameCmd = (g == 99 || (g >= -1 && g < G_COUNT)) ? g : -2;
    server.send(200, "text/plain", "ok");
  });
  server.on("/sand", HTTP_GET, [] {  // /sand?s=90 start a 90-second sand timer, /sand?s=0 stop it
    webSandCmd = constrain(server.arg("s").toInt(), 0, 99 * 60);
    server.send(200, "text/plain", "ok");
  });
  server.on("/pickem/games", HTTP_GET, [] { server.send(200, "application/json", webPickemJson); });
  server.on("/stocks/list", HTTP_GET, [] {  // Robinhood's stock-token list (the browser can't fetch it itself)
    std::vector<std::pair<String, String>> l;
    if (!fetchStockList(l)) {
      server.send(502, "application/json", "[]");
      return;
    }
    JsonDocument d;
    JsonArray a = d.to<JsonArray>();
    for (auto &x : l) {
      JsonArray r = a.add<JsonArray>();
      r.add(x.first);
      r.add(x.second);
    }
    String out;
    serializeJson(d, out);
    server.send(200, "application/json", out);
  });
  server.on("/focus", HTTP_GET, [] {
    webFocusCmd = constrain(server.arg("m").toInt(), 0, 180);
    server.send(200, "text/plain", "ok");
  });
  server.on("/busy", HTTP_GET, [] {
    webBusyMode = constrain(server.arg("m").toInt(), 0, 2);
    server.send(200, "text/plain", "ok");
  });
  server.on("/ms/login", HTTP_GET, [] {
    webMsLogin = true;
    server.send(200, "text/plain", "ok");
  });
  server.on("/ms/logout", HTTP_GET, [] {
    msSignOut();
    todoSetMicrosoft({});
    server.send(200, "text/plain", "ok");
  });
  server.on("/status", HTTP_GET, [] {
    JsonDocument d;
    d["line"] = webStatusLine;
    d["ms"] = msStatus();
    d["fw"] = String(FW_VERSION) + " | " + lastUpdateStatus();
    if (otaBusy) d["ota"] = (uint32_t)otaBytes;
    d["up_min"] = (uint32_t)(millis() / 60000);
    d["boot"] = bootReason();
    String out;
    serializeJson(d, out);
    server.send(200, "application/json", out);
  });
  server.on("/checkupdate", HTTP_GET, [] {
    updateCheckQueued();
    webCheckUpdate = true;  // picked up by the network task within a second (it may restart the board)
    server.send(200, "text/plain", "checking");
  });
  server.on("/cards", HTTP_GET, [] { server.send(200, "application/json", webCardsJson); });
  // the panel's last frame for the phone page's live mirror: w*h RGB565 pixels, little-endian, rows top first
  server.on("/frame", HTTP_GET, [] {
    static uint16_t buf[64 * 32];
    int w, h;
    uint32_t no;
    if (!displayFrame(buf, w, h, no)) return server.send(503, "text/plain", "no display");
    server.sendHeader("X-Size", String(w) + "x" + String(h));
    server.sendHeader("X-Frame", String(no));
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "application/octet-stream", (const char *)buf, w * h * 2);
  });
  server.on("/pin", HTTP_GET, [] {  // /pin?k=clock   /pin?k=   (empty = rotate)   /pin?k=__current__
    webPinRequest = server.arg("k");
    webPinChanged = true;
    server.send(200, "text/plain", "ok");
  });
  server.on("/jump", HTTP_GET, [] {  // /jump?k=drive  show that card now; the rotation carries on after it
    webJumpRequest = server.arg("k");
    webJumpChanged = webJumpRequest.length() > 0;
    server.send(200, "text/plain", "ok");
  });
  server.on("/drive", HTTP_GET, [] {  // drive time as JSON for the phone page; ?refresh=1 asks TomTom again now
    if (server.arg("refresh") == "1") webDriveRefresh = true;
    server.send(200, "application/json", webDriveJson);
  });
  server.on("/todo", HTTP_GET, [] { server.send(200, "application/json", todoJson()); });
  server.on("/todo/add", HTTP_GET, [] {
    webDeskChanged = todoAdd(server.arg("t"));
    server.send(200, "text/plain", "ok");
  });
  server.on("/todo/done", HTTP_GET, [] {
    webDeskChanged = todoToggle(server.arg("i").toInt());
    server.send(200, "text/plain", "ok");
  });
  server.on("/todo/del", HTTP_GET, [] {
    webDeskChanged = todoRemove(server.arg("i").toInt());
    server.send(200, "text/plain", "ok");
  });
  server.on("/todo/clear", HTTP_GET, [] {
    webDeskChanged = todoClearDone();
    server.send(200, "text/plain", "ok");
  });
  server.on("/restart", HTTP_GET, [] {
    server.send(200, "text/plain", "restarting");
    webWantsRestart = true;
  });
  server.begin();
  MDNS.addService("http", "tcp", 80);
}

void webLoop() { server.handleClient(); }
