#ifndef HAT_WEBSERVER_H
#define HAT_WEBSERVER_H

#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <ESPmDNS.h>
#include <EEPROM.h>
#include "mmwave.h"
#include "servo_control.h"

// ============================================================
// webserver.h — WiFi AP+STA, HTTP settings page, WebSocket console
// Arduino Nano ESP32 (NORA-W106 / ESP32-S3)
// ============================================================
//
// QUICK SETUP — call in setup() after initServo():
//
//   initWebServer();
//
// DRIVE THE SERVER — call every loop():
//
//   webServerTick();
//
// LOG TO CONSOLE — call from debugPrint() to mirror Serial to the web:
//
//   wsBroadcast(msg);
//
// WIFI BEHAVIOUR:
//   - Always starts an access point (AP_SSID below).
//   - Also tries to join your home WiFi as a station (WIFI_STA_SSID).
//   - If home WiFi fails, falls back to AP-only — everything still works.
//   - Connect to the AP or home WiFi then open:
//       http://192.168.4.1      (via AP)
//       http://<STA IP>         (via home WiFi — printed to Serial on connect)
// ============================================================


// ============================================================
// WIFI CREDENTIALS — edit these
// ============================================================

#define AP_SSID           "HistoryAppearsTwice"  // access point name (always on)
#define AP_PASSWORD       ""                      // "" = open AP, or set a password

#define WIFI_STA_SSID     "Thirdfloor"          // home network SSID
#define WIFI_STA_PASSWORD "$Tcjas631A"          // home network password


// ============================================================
// TUNING VARIABLES — defined in main .ino, mutated by settings form
// ============================================================

extern int ZONE_CLOSE_MAX;
extern int ZONE_NEAR_MAX;
extern int ZONE_FAR_MAX;
extern int COOLDOWN_CLOSE_MS;
extern int COOLDOWN_NEAR_MS;
extern int COOLDOWN_FAR_MS;
extern int RETRIGGER_DELAY_MS;
extern int ZONE_CHECK_TIMEOUT_MS;

extern MmWave mmwave;


// ============================================================
// HTML PAGE (stored in flash via PROGMEM)
// ============================================================
// Placeholders like %ZONE_CLOSE_MAX% are replaced at serve time
// with the current live values of the extern variables above.

static const char PAGE_HTML[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>History Appears Twice</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{background:#111;color:#ccc;font-family:monospace;font-size:13px;padding:16px;max-width:580px}
h2{color:#fff;margin-bottom:10px;font-size:11px;letter-spacing:2px;text-transform:uppercase;opacity:.5}
.card{background:#1a1a1a;border:1px solid #2a2a2a;padding:14px;margin-bottom:12px;border-radius:2px}
.row{display:flex;align-items:center;margin-bottom:8px}
.row:last-child{margin-bottom:0}
label{width:190px;color:#777;flex-shrink:0}
input[type=number]{background:#000;border:1px solid #444;color:#eee;padding:4px 6px;width:80px;font-family:monospace;font-size:13px;border-radius:2px}
.hint{color:#444;font-size:11px;margin-left:8px}
.btns{display:flex;flex-wrap:wrap;gap:8px;margin-top:4px}
button{background:#222;border:1px solid #444;color:#ddd;padding:6px 14px;cursor:pointer;font-family:monospace;font-size:12px;border-radius:2px}
button:hover{background:#2a2a2a;border-color:#666}
#muteBtn.muted{color:#f66;border-color:#633}
#wsStatus{color:#555;font-size:11px;margin-top:6px}
#applyBtn{width:100%;padding:10px;margin-top:4px}
.sr{display:flex;align-items:baseline;margin-bottom:10px}
.sr:last-child{margin-bottom:0}
.sl{width:110px;font-size:10px;letter-spacing:1px;text-transform:uppercase;color:#444;flex-shrink:0}
.sv{font-size:18px;color:#eee}
.sv.small{font-size:13px}
#con{background:#000;border:1px solid #1a1a1a;padding:8px;height:130px;overflow-y:auto;white-space:pre-wrap;word-break:break-all;color:#444;font-size:11px;margin-bottom:10px}
</style>
</head>
<body>

<div class="card">
<h2>Status</h2>
<div class="sr"><span class="sl">State</span>    <span class="sv" id="dState">—</span></div>
<div class="sr"><span class="sl">Presence</span> <span class="sv" id="dPres">—</span></div>
<div class="sr"><span class="sl">Zone</span>     <span class="sv" id="dZone">—</span></div>
<div class="sr"><span class="sl">Animation</span><span class="sv" id="dAnim">—</span></div>
<div class="sr"><span class="sl">Countdown</span><span class="sv" id="dCd">—</span></div>
</div>

<div class="card">
<h2>Log</h2>
<div id="con"></div>
<div class="btns">
  <button onclick="document.getElementById('con').textContent=''">Clear</button>
  <button id="muteBtn" onclick="toggleMute()">Mute Servo</button>
</div>
<div id="wsStatus">connecting...</div>
</div>

<div class="card">
<h2>Zone Boundaries (cm)</h2>
<div class="row"><label>Close max</label><input type="number" id="ZONE_CLOSE_MAX" value="%ZONE_CLOSE_MAX%"><span class="hint">0 – x cm</span></div>
<div class="row"><label>Near max</label> <input type="number" id="ZONE_NEAR_MAX"  value="%ZONE_NEAR_MAX%"> <span class="hint">x – y cm</span></div>
<div class="row"><label>Far max</label>  <input type="number" id="ZONE_FAR_MAX"   value="%ZONE_FAR_MAX%">  <span class="hint">y – z cm (beyond = no trigger)</span></div>
</div>

<div class="card">
<h2>Cooldowns (ms)</h2>
<div class="row"><label>Close cooldown</label>     <input type="number" id="COOLDOWN_CLOSE_MS"     value="%COOLDOWN_CLOSE_MS%"></div>
<div class="row"><label>Near cooldown</label>      <input type="number" id="COOLDOWN_NEAR_MS"      value="%COOLDOWN_NEAR_MS%"></div>
<div class="row"><label>Far cooldown</label>       <input type="number" id="COOLDOWN_FAR_MS"       value="%COOLDOWN_FAR_MS%"></div>
<div class="row"><label>Retrigger delay</label>    <input type="number" id="RETRIGGER_DELAY_MS"    value="%RETRIGGER_DELAY_MS%"></div>
<div class="row"><label>Zone check timeout</label> <input type="number" id="ZONE_CHECK_TIMEOUT_MS" value="%ZONE_CHECK_TIMEOUT_MS%"></div>
</div>

<div class="card">
<h2>Sensor Parameters</h2>
<div class="row"><label>Min gate</label>          <input type="number" id="SEN_MIN" value="0"><span class="hint">blind spot (gates)</span></div>
<div class="row"><label>Max gate</label>          <input type="number" id="SEN_MAX" value="3"><span class="hint">max range (gates)</span></div>
<div class="row"><label>Absence delay (s)</label> <input type="number" id="SEN_ABS" value="3"><span class="hint">s before presence flips OFF</span></div>
</div>

<button id="applyBtn" onclick="applySettings()">Apply Settings</button>

<script>
var ws, muted = false;
var STATE_COL = {IDLE:'#444','ZONE CHECK':'#aa0',ANIMATING:'#0f0',COOLDOWN:'#08f',RETRIGGER:'#f80'};

function connect() {
  ws = new WebSocket('ws://' + location.hostname + ':81/');
  ws.onopen  = function() { setStatus('connected', '#0f0'); };
  ws.onclose = function() { setStatus('disconnected', '#f66'); setTimeout(connect, 2000); };
  ws.onmessage = function(e) {
    try {
      var d = JSON.parse(e.data);
      if (d.t === 's') { updateDashboard(d); return; }
    } catch(ex) {}
    var c = document.getElementById('con');
    c.textContent += e.data + '\n';
    c.scrollTop = c.scrollHeight;
  };
}
function setStatus(msg, col) {
  var el = document.getElementById('wsStatus');
  el.textContent = msg; el.style.color = col;
}
connect();

function updateDashboard(d) {
  var st = document.getElementById('dState');
  st.textContent = d.state;
  st.style.color = STATE_COL[d.state] || '#eee';

  var pr = document.getElementById('dPres');
  pr.textContent = d.pres ? 'YES  ' + d.dist + ' cm' : 'no';
  pr.style.color = d.pres ? '#0f0' : '#444';

  document.getElementById('dZone').textContent = (d.zone === '-' || d.zone === 'OUT OF RANGE') ? '—' : d.zone;
  document.getElementById('dAnim').textContent = d.anim === '-' ? '—' : d.anim;
  document.getElementById('dCd').textContent   = d.cd >= 0 ? d.cd + 's' : '—';
}

function toggleMute() {
  muted = !muted;
  var b = document.getElementById('muteBtn');
  b.textContent = muted ? 'Unmute Servo' : 'Mute Servo';
  b.className   = muted ? 'muted' : '';
  fetch('/mute?v=' + (muted ? '1' : '0'));
}

function applySettings() {
  var keys = ['ZONE_CLOSE_MAX','ZONE_NEAR_MAX','ZONE_FAR_MAX',
              'COOLDOWN_CLOSE_MS','COOLDOWN_NEAR_MS','COOLDOWN_FAR_MS',
              'RETRIGGER_DELAY_MS','ZONE_CHECK_TIMEOUT_MS'];
  var q = keys.map(function(k) { return k + '=' + document.getElementById(k).value; }).join('&');
  q += '&SEN_MIN=' + document.getElementById('SEN_MIN').value;
  q += '&SEN_MAX=' + document.getElementById('SEN_MAX').value;
  q += '&SEN_ABS=' + document.getElementById('SEN_ABS').value;
  fetch('/settings?' + q);
}
</script>
</body>
</html>
)rawhtml";


// ============================================================
// STARTUP LOG
// ============================================================
// Messages logged before any WebSocket client connects are buffered
// here and replayed to the first client that opens the console.

static String _startupLog = "";

static void _logLine(const char* msg) {
  Serial.println(msg);
  _startupLog += msg;
  _startupLog += "\n";
}

static void _logLine(const String& msg) {
  _logLine(msg.c_str());
}

static void _printCurrentSettings() {
  _logLine("--- Current Settings ---");
  _logLine("Zone close max:       " + String(ZONE_CLOSE_MAX)        + " cm");
  _logLine("Zone near max:        " + String(ZONE_NEAR_MAX)         + " cm");
  _logLine("Zone far max:         " + String(ZONE_FAR_MAX)          + " cm");
  _logLine("Cooldown close:       " + String(COOLDOWN_CLOSE_MS)     + " ms");
  _logLine("Cooldown near:        " + String(COOLDOWN_NEAR_MS)      + " ms");
  _logLine("Cooldown far:         " + String(COOLDOWN_FAR_MS)       + " ms");
  _logLine("Retrigger delay:      " + String(RETRIGGER_DELAY_MS)    + " ms");
  _logLine("Zone check timeout:   " + String(ZONE_CHECK_TIMEOUT_MS) + " ms");
  _logLine("------------------------");
}


// ============================================================
// EEPROM PERSISTENCE
// ============================================================
// Settings are saved to EEPROM whenever Apply Settings is pressed.
// On boot, saved values are restored automatically if the magic
// number matches — otherwise the hardcoded defaults in main.ino
// are used as-is.

#define SETTINGS_MAGIC 0x48415432  // "HAT2" — changes if struct layout ever changes

struct _Settings {
  uint32_t magic;
  int zoneCloseMax;
  int zoneNearMax;
  int zoneFarMax;
  int cooldownCloseMs;
  int cooldownNearMs;
  int cooldownFarMs;
  int retriggerDelayMs;
  int zoneCheckTimeoutMs;
};

static void _saveSettings() {
  _Settings s;
  s.magic              = SETTINGS_MAGIC;
  s.zoneCloseMax       = ZONE_CLOSE_MAX;
  s.zoneNearMax        = ZONE_NEAR_MAX;
  s.zoneFarMax         = ZONE_FAR_MAX;
  s.cooldownCloseMs    = COOLDOWN_CLOSE_MS;
  s.cooldownNearMs     = COOLDOWN_NEAR_MS;
  s.cooldownFarMs      = COOLDOWN_FAR_MS;
  s.retriggerDelayMs   = RETRIGGER_DELAY_MS;
  s.zoneCheckTimeoutMs = ZONE_CHECK_TIMEOUT_MS;
  EEPROM.put(0, s);
  EEPROM.commit();
}

static void _loadSettings() {
  _Settings s;
  EEPROM.get(0, s);
  if (s.magic != SETTINGS_MAGIC) {
    _logLine("[EEPROM] No saved settings — using defaults");
    return;
  }
  ZONE_CLOSE_MAX        = s.zoneCloseMax;
  ZONE_NEAR_MAX         = s.zoneNearMax;
  ZONE_FAR_MAX          = s.zoneFarMax;
  COOLDOWN_CLOSE_MS     = s.cooldownCloseMs;
  COOLDOWN_NEAR_MS      = s.cooldownNearMs;
  COOLDOWN_FAR_MS       = s.cooldownFarMs;
  RETRIGGER_DELAY_MS    = s.retriggerDelayMs;
  ZONE_CHECK_TIMEOUT_MS = s.zoneCheckTimeoutMs;
  _logLine("[EEPROM] Settings restored from flash");
}


// ============================================================
// INTERNAL STATE
// ============================================================

static WebServer _httpServer(80);
static WebSocketsServer _wsServer(81);


// ============================================================
// PUBLIC API
// ============================================================

// Broadcast a log line to all connected WebSocket clients.
// Call from debugPrint() in main .ino to mirror output to the web console.
void wsBroadcast(const char* msg) {
  _wsServer.broadcastTXT(msg);
}

void wsBroadcast(String msg) {
  _wsServer.broadcastTXT(msg);
}

// Send a structured state update to the dashboard panel.
// Call from loop() in main .ino every ~500ms with current system state.
//   stateName   — "IDLE" | "ZONE CHECK" | "ANIMATING" | "COOLDOWN" | "RETRIGGER"
//   zone        — "CLOSE" | "NEAR" | "FAR" | "OUT OF RANGE" | "-"
//   anim        — animation name, or "-" if none playing
//   presence    — mmwave.presenceDetected
//   distCm      — mmwave.detectedDistance
//   countdownSec — seconds remaining in cooldown/retrigger, or -1 if not applicable
void wsUpdateState(const char* stateName, const char* zone, const char* anim,
                   bool presence, int distCm, int countdownSec) {
  String j = "{\"t\":\"s\",\"state\":\"";
  j += stateName;
  j += "\",\"zone\":\"";
  j += zone;
  j += "\",\"anim\":\"";
  j += anim;
  j += "\",\"pres\":";
  j += presence ? "1" : "0";
  j += ",\"dist\":";
  j += distCm;
  j += ",\"cd\":";
  j += countdownSec;
  j += "}";
  _wsServer.broadcastTXT(j);
}


// ============================================================
// HTTP HANDLERS
// ============================================================

static String _buildPage() {
  String page = FPSTR(PAGE_HTML);
  page.replace("%ZONE_CLOSE_MAX%",        String(ZONE_CLOSE_MAX));
  page.replace("%ZONE_NEAR_MAX%",         String(ZONE_NEAR_MAX));
  page.replace("%ZONE_FAR_MAX%",          String(ZONE_FAR_MAX));
  page.replace("%COOLDOWN_CLOSE_MS%",     String(COOLDOWN_CLOSE_MS));
  page.replace("%COOLDOWN_NEAR_MS%",      String(COOLDOWN_NEAR_MS));
  page.replace("%COOLDOWN_FAR_MS%",       String(COOLDOWN_FAR_MS));
  page.replace("%RETRIGGER_DELAY_MS%",    String(RETRIGGER_DELAY_MS));
  page.replace("%ZONE_CHECK_TIMEOUT_MS%", String(ZONE_CHECK_TIMEOUT_MS));
  return page;
}

static void _handleRoot() {
  _httpServer.send(200, "text/html", _buildPage());
}

static void _handleSettings() {
  if (_httpServer.hasArg("ZONE_CLOSE_MAX"))        ZONE_CLOSE_MAX        = _httpServer.arg("ZONE_CLOSE_MAX").toInt();
  if (_httpServer.hasArg("ZONE_NEAR_MAX"))         ZONE_NEAR_MAX         = _httpServer.arg("ZONE_NEAR_MAX").toInt();
  if (_httpServer.hasArg("ZONE_FAR_MAX"))          ZONE_FAR_MAX          = _httpServer.arg("ZONE_FAR_MAX").toInt();
  if (_httpServer.hasArg("COOLDOWN_CLOSE_MS"))     COOLDOWN_CLOSE_MS     = _httpServer.arg("COOLDOWN_CLOSE_MS").toInt();
  if (_httpServer.hasArg("COOLDOWN_NEAR_MS"))      COOLDOWN_NEAR_MS      = _httpServer.arg("COOLDOWN_NEAR_MS").toInt();
  if (_httpServer.hasArg("COOLDOWN_FAR_MS"))       COOLDOWN_FAR_MS       = _httpServer.arg("COOLDOWN_FAR_MS").toInt();
  if (_httpServer.hasArg("RETRIGGER_DELAY_MS"))    RETRIGGER_DELAY_MS    = _httpServer.arg("RETRIGGER_DELAY_MS").toInt();
  if (_httpServer.hasArg("ZONE_CHECK_TIMEOUT_MS")) ZONE_CHECK_TIMEOUT_MS = _httpServer.arg("ZONE_CHECK_TIMEOUT_MS").toInt();

  if (_httpServer.hasArg("SEN_MIN")) mmwave.writeParam("min gate",      (uint32_t)_httpServer.arg("SEN_MIN").toInt());
  if (_httpServer.hasArg("SEN_MAX")) mmwave.writeParam("max gate",      (uint32_t)_httpServer.arg("SEN_MAX").toInt());
  if (_httpServer.hasArg("SEN_ABS")) mmwave.writeParam("absence delay", (uint32_t)_httpServer.arg("SEN_ABS").toInt());

  _saveSettings();
  _httpServer.send(200, "text/plain", "OK");
  wsBroadcast("[SETTINGS] Applied and saved to flash");
}

static void _handleMute() {
  if (_httpServer.hasArg("v")) {
    bool mute = _httpServer.arg("v") == "1";
    setServoMuted(mute);
    wsBroadcast(mute ? "[CMD] Servo muted" : "[CMD] Servo unmuted");
  }
  _httpServer.send(200, "text/plain", "OK");
}

static void _wsEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  if (type == WStype_CONNECTED && _startupLog.length() > 0) {
    _wsServer.sendTXT(num, _startupLog);
  }
}


// ============================================================
// SETUP / LOOP
// ============================================================

void initWebServer() {
  // Restore saved settings before anything else
  EEPROM.begin(sizeof(_Settings));
  _loadSettings();

  // Access Point — always on regardless of home WiFi status
  WiFi.mode(WIFI_AP_STA);
  if (strlen(AP_PASSWORD) > 0) {
    WiFi.softAP(AP_SSID, AP_PASSWORD);
  } else {
    WiFi.softAP(AP_SSID);
  }
  Serial.print("[WIFI] AP started: ");
  Serial.print(AP_SSID);
  Serial.print("  —  http://");
  Serial.println(WiFi.softAPIP());

  // Station — try to join home WiFi (skip if credentials are still placeholder)
  if (strlen(WIFI_STA_SSID) > 0 && strcmp(WIFI_STA_SSID, "YourHomeWiFi") != 0) {
    WiFi.begin(WIFI_STA_SSID, WIFI_STA_PASSWORD);
    Serial.print("[WIFI] Connecting to ");
    Serial.print(WIFI_STA_SSID);
    int tries = 0;
    while (WiFi.status() != WL_CONNECTED && tries < 20) {
      delay(500);
      Serial.print(".");
      tries++;
    }
    Serial.println();
    if (WiFi.status() == WL_CONNECTED) {
      Serial.print("[WIFI] STA connected  —  http://");
      Serial.println(WiFi.localIP());
      if (MDNS.begin("historyappearstwise")) {
        Serial.println("[WIFI] mDNS started  —  http://historyappearstwise.local");
      }
    } else {
      Serial.println("[WIFI] Home WiFi not reachable — AP only");
    }
  }

  // HTTP routes
  _httpServer.on("/",         _handleRoot);
  _httpServer.on("/settings", _handleSettings);
  _httpServer.on("/mute",     _handleMute);
  _httpServer.begin();
  Serial.println("[WIFI] HTTP server on port 80");

  // WebSocket
  _wsServer.begin();
  _wsServer.onEvent(_wsEvent);
  Serial.println("[WIFI] WebSocket on port 81");

  _printCurrentSettings();
}

void webServerTick() {
  _httpServer.handleClient();
  _wsServer.loop();
}


#endif // HAT_WEBSERVER_H
