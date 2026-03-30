#ifndef HAT_WEBSERVER_H
#define HAT_WEBSERVER_H

#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <ESPmDNS.h>
#include <EEPROM.h>
#include <LittleFS.h>
#include "mmwave.h"
#include "servo_control.h"
#include "animations.h"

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
<a href="/test"       style="display:inline-block;margin-top:12px;margin-right:16px;color:#333;font-size:11px;text-decoration:none;font-family:monospace">→ Animation Test Tool</a>
<a href="/animations" style="display:inline-block;margin-top:12px;color:#333;font-size:11px;text-decoration:none;font-family:monospace">→ Animations</a>

<script>
var ws, muted = false;
var STATE_COL = {IDLE:'#444','ZONE CHECK':'#aa0',ANIMATING:'#0f0',COOLDOWN:'#08f',RETRIGGER:'#f80','TEST MODE':'#a0f'};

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
// TEST PAGE (stored in flash)
// ============================================================

static const char PAGE_TEST[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>HAT — Animation Test</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{background:#111;color:#ccc;font-family:monospace;font-size:13px;padding:16px;max-width:580px}
h2{color:#fff;margin-bottom:10px;font-size:11px;letter-spacing:2px;text-transform:uppercase;opacity:.5}
.card{background:#1a1a1a;border:1px solid #2a2a2a;padding:14px;margin-bottom:12px;border-radius:2px}
textarea{width:100%;background:#000;border:1px solid #444;color:#eee;padding:8px;font-family:monospace;font-size:12px;resize:vertical;border-radius:2px}
#kfInput{height:130px}
#codeOut{height:110px;color:#0f0;margin-top:8px}
.hint{color:#333;font-size:11px;margin-top:6px}
button{background:#222;border:1px solid #444;color:#ddd;padding:6px 12px;cursor:pointer;font-family:monospace;font-size:12px;border-radius:2px}
button:hover{background:#2a2a2a;border-color:#666}
button:disabled{opacity:.25;cursor:default;pointer-events:none}
button.on{border-color:#0f0;color:#0f0}
.btns{margin-top:8px;display:flex;flex-wrap:wrap;gap:6px}
.frame{padding:5px 8px;margin-bottom:3px;border-radius:2px;border:1px solid #1a1a1a;color:#444;font-size:12px;display:flex;gap:10px}
.frame.active{background:#0a2a0a;border-color:#0f0;color:#eee}
.frame.done{color:#222}
.fn{width:24px;flex-shrink:0}
.frame.active .fn{color:#0f0}
#status{color:#555;font-size:11px;margin-top:8px}
#wsStatus{color:#555;font-size:11px;margin-bottom:10px}
input[type=text]{background:#000;border:1px solid #444;color:#eee;padding:4px 6px;font-family:monospace;font-size:12px;border-radius:2px;width:180px}
.topbar{display:flex;justify-content:space-between;align-items:center;margin-bottom:12px}
a{color:#333;font-size:11px;text-decoration:none;font-family:monospace}
a:hover{color:#888}
</style>
</head>
<body>

<div class="topbar">
  <span style="color:#fff;font-size:12px;letter-spacing:1px">ANIMATION TEST</span>
  <a href="/">← settings</a>
</div>
<div id="wsStatus">connecting...</div>

<div class="card">
<h2>Test Mode</h2>
<button id="testModeBtn" onclick="toggleTestMode()">Enter Test Mode</button>
<p class="hint" style="margin-top:8px">Pauses the state machine. Servo responds only to this tool.</p>
</div>

<div class="card">
<h2>Keyframes</h2>
<textarea id="kfInput" placeholder="90, 0, 200&#10;60, 150, 300&#10;90, 150, 400"></textarea>
<p class="hint">One per line &nbsp;—&nbsp; <span style="color:#555">position°,  travel_ms,  hold_ms</span> &nbsp;·&nbsp; travel=0 snaps instantly</p>
<div class="btns"><button onclick="parseAndShow()">Parse</button></div>
</div>

<div class="card">
<h2>Playback</h2>
<div id="frameList"><p class="hint">Parse keyframes above to see them here.</p></div>
<div class="btns">
  <button onclick="play()">▶ Play</button>
  <button onclick="pause()">⏸ Pause</button>
  <button onclick="stop()">■ Stop</button>
  <button id="loopBtn" onclick="toggleLoop()">⟳ Loop: Off</button>
</div>
<div class="btns">
  <button id="bkBtn" onclick="step(-1)" disabled>◀ Step Back</button>
  <button id="fwdBtn" onclick="step(1)"  disabled>Step Fwd ▶</button>
  <span style="color:#333;font-size:11px;padding-top:8px">enable by pausing first</span>
</div>
<div id="status">—</div>
</div>

<div class="card">
<h2>Export</h2>
<div style="display:flex;align-items:center;gap:8px;margin-bottom:6px">
  <span style="color:#555;font-size:11px">Name:</span>
  <input type="text" id="animName" placeholder="kf_my_animation" oninput="updateCode()">
  <button onclick="copyCode()">Copy</button>
</div>
<textarea id="codeOut" readonly></textarea>
</div>

<script>
var ws, testMode=false, looping=false, paused=false;
var parsedFrames=[], currentFrame=-1;

function connect(){
  ws=new WebSocket('ws://'+location.hostname+':81/');
  ws.onopen=function(){setWs('connected','#0f0');};
  ws.onclose=function(){setWs('disconnected','#f66');setTimeout(connect,2000);};
  ws.onmessage=function(e){
    try{var d=JSON.parse(e.data);if(d.t==='tf'){onFrameUpdate(d.f);return;}}catch(ex){}
  };
}
function setWs(m,c){var el=document.getElementById('wsStatus');el.textContent=m;el.style.color=c;}
connect();

function toggleTestMode(){
  testMode=!testMode;
  fetch('/testmode?v='+(testMode?'1':'0'));
  var b=document.getElementById('testModeBtn');
  b.textContent=testMode?'Exit Test Mode':'Enter Test Mode';
  b.className=testMode?'on':'';
}

function parseAndShow(){
  parsedFrames=[];
  document.getElementById('kfInput').value.split('\n').forEach(function(line){
    line=line.trim();
    if(!line||line.startsWith('//'))return;
    var p=line.split(',');
    if(p.length>=3)parsedFrames.push({pos:parseInt(p[0]),travel:parseInt(p[1]),hold:parseInt(p[2])});
  });
  renderFrameList(-1);
  updateCode();
}

function renderFrameList(activeIdx){
  var el=document.getElementById('frameList');
  if(!parsedFrames.length){el.innerHTML='<p class="hint">No valid keyframes.</p>';return;}
  var h='';
  for(var i=0;i<parsedFrames.length;i++){
    var f=parsedFrames[i],cls=i===activeIdx?'active':(activeIdx>=0&&i<activeIdx?'done':'');
    h+='<div class="frame '+cls+'" id="fr'+i+'">';
    h+='<span class="fn">#'+(i+1)+'</span>';
    h+='<span>'+f.pos+'°</span>';
    h+='<span>travel '+f.travel+'ms</span>';
    h+='<span>hold '+f.hold+'ms</span>';
    h+='</div>';
  }
  el.innerHTML=h;
  if(activeIdx>=0){var r=document.getElementById('fr'+activeIdx);if(r)r.scrollIntoView({block:'nearest'});}
}

function onFrameUpdate(f){
  currentFrame=f;
  // Step buttons only usable when paused AND animation is mid-sequence
  setStepping(paused && f!==-1);
  if(f===-1){
    document.getElementById('status').textContent=looping?'Looping...':'Complete';
    if(!looping)renderFrameList(-1);
  } else {
    renderFrameList(f);
    document.getElementById('status').textContent='Frame '+(f+1)+' / '+parsedFrames.length;
  }
}

function setStepping(enabled){
  document.getElementById('bkBtn').disabled=!enabled;
  document.getElementById('fwdBtn').disabled=!enabled;
}

function play(){
  if(!parsedFrames.length)parseAndShow();
  if(!parsedFrames.length)return;
  paused=false;
  setStepping(false);
  fetch('/testplay',{method:'POST',body:document.getElementById('kfInput').value});
  document.getElementById('status').textContent='Playing...';
}

function pause(){
  paused=!paused;
  fetch('/testpause');
  setStepping(paused);
  document.getElementById('status').textContent=paused?'Paused':'Resuming...';
}

function stop(){
  paused=false;
  looping=false;
  var b=document.getElementById('loopBtn');
  b.textContent='⟳ Loop: Off';b.className='';
  setStepping(false);
  fetch('/teststop');
  renderFrameList(-1);
  document.getElementById('status').textContent='Stopped';
}

function toggleLoop(){
  looping=!looping;
  fetch('/testloop?v='+(looping?'1':'0'));
  var b=document.getElementById('loopBtn');
  b.textContent='⟳ Loop: '+(looping?'On':'Off');
  b.className=looping?'on':'';
}

function step(d){fetch('/teststep?d='+d);}

function padL(n,w){var s=String(n);while(s.length<w)s=' '+s;return s;}

function updateCode(){
  var name=document.getElementById('animName').value||'NAME_HERE';
  if(!parsedFrames.length){document.getElementById('codeOut').value='';return;}
  var c='static Keyframe '+name+'[] = {\n//  pos  travel  hold\n';
  parsedFrames.forEach(function(f){
    c+='  { '+padL(f.pos,3)+', '+padL(f.travel,4)+', '+padL(f.hold,5)+' },\n';
  });
  c+='};';
  document.getElementById('codeOut').value=c;
}

function copyCode(){
  if(!parsedFrames.length)return;
  var name=document.getElementById('animName').value.trim()||'NAME_HERE';
  var c='static Keyframe '+name+'[] = {\n//  pos  travel  hold\n';
  parsedFrames.forEach(function(f){
    c+='  { '+padL(f.pos,3)+', '+padL(f.travel,4)+', '+padL(f.hold,5)+' },\n';
  });
  c+='};';
  document.getElementById('codeOut').value=c;
  navigator.clipboard.writeText(c).catch(function(){
    var ta=document.getElementById('codeOut');ta.select();document.execCommand('copy');
  });
}
</script>
</body>
</html>
)rawhtml";


// ============================================================
// ANIMATIONS PAGE (stored in flash)
// ============================================================

static const char PAGE_ANIMATIONS[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>HAT — Animations</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{background:#111;color:#ccc;font-family:monospace;font-size:13px;padding:16px;max-width:680px}
h2{color:#fff;margin-bottom:10px;font-size:11px;letter-spacing:2px;text-transform:uppercase;opacity:.5}
.card{background:#1a1a1a;border:1px solid #2a2a2a;padding:14px;margin-bottom:12px;border-radius:2px}
textarea{width:100%;background:#000;border:1px solid #444;color:#0f0;padding:8px;font-family:monospace;font-size:12px;resize:vertical;border-radius:2px;height:420px}
button{background:#222;border:1px solid #444;color:#ddd;padding:6px 14px;cursor:pointer;font-family:monospace;font-size:12px;border-radius:2px}
button:hover{background:#2a2a2a;border-color:#666}
button.danger{border-color:#633;color:#f66}
button.danger:hover{background:#2a0000}
.btns{display:flex;gap:8px;margin-top:8px;flex-wrap:wrap;align-items:center}
#msg{font-size:11px;margin-top:8px;color:#555}
#msg.ok{color:#0f0}
#msg.err{color:#f66}
.hint{color:#333;font-size:11px;margin-top:6px}
.topbar{display:flex;justify-content:space-between;align-items:center;margin-bottom:12px}
a{color:#333;font-size:11px;text-decoration:none;font-family:monospace}
a:hover{color:#888}
</style>
</head>
<body>

<div class="topbar">
  <span style="color:#fff;font-size:12px;letter-spacing:1px">ANIMATIONS</span>
  <a href="/">← settings</a>
</div>

<div class="card">
<h2>animations.json</h2>
<textarea id="editor" spellcheck="false"></textarea>
<p class="hint">Edit JSON directly. Each animation needs a name, zones array (close/near/far/all), and keyframes as [position, travel_ms, hold_ms] rows.</p>
<div class="btns">
  <button onclick="saveAnimations()">Save &amp; Reload</button>
  <button onclick="loadFromDevice()">Revert</button>
  <span id="msg"></span>
</div>
</div>

<div class="card">
<h2>Zone reference</h2>
<p class="hint" style="color:#555;line-height:1.8">
  <b style="color:#777">close</b> — 0 to CLOSE_MAX cm<br>
  <b style="color:#777">near</b> &nbsp;— CLOSE_MAX to NEAR_MAX cm<br>
  <b style="color:#777">far</b> &nbsp;&nbsp;— NEAR_MAX to FAR_MAX cm<br>
  <b style="color:#777">all</b> &nbsp;&nbsp;— shorthand for all three zones
</p>
</div>

<script>
function setMsg(txt, type) {
  var el = document.getElementById('msg');
  el.textContent = txt;
  el.className = type || '';
}

function loadFromDevice() {
  setMsg('Loading...', '');
  fetch('/animations.json')
    .then(function(r) {
      if (!r.ok) throw new Error('HTTP ' + r.status);
      return r.text();
    })
    .then(function(txt) {
      // Pretty-print if valid JSON
      try { txt = JSON.stringify(JSON.parse(txt), null, 2); } catch(e) {}
      document.getElementById('editor').value = txt;
      setMsg('Loaded from device', 'ok');
    })
    .catch(function(e) { setMsg('Load failed: ' + e.message, 'err'); });
}

function saveAnimations() {
  var txt = document.getElementById('editor').value;
  // Validate JSON before sending
  try { JSON.parse(txt); } catch(e) {
    setMsg('Invalid JSON: ' + e.message, 'err');
    return;
  }
  setMsg('Saving...', '');
  fetch('/animations/save', {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: txt
  })
  .then(function(r) {
    if (!r.ok) return r.text().then(function(t) { throw new Error(t); });
    return r.text();
  })
  .then(function(msg) { setMsg(msg, 'ok'); })
  .catch(function(e)  { setMsg('Save failed: ' + e.message, 'err'); });
}

// Load current JSON on page open
loadFromDevice();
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

static WebServer         _httpServer(80);
static WebSocketsServer  _wsServer(81);

// Test mode
#define TEST_MAX_KEYFRAMES 32
static Keyframe  _testKeyframes[TEST_MAX_KEYFRAMES];
static Animation _testAnimation;
static bool      _testModeActive     = false;
static bool      _testPaused         = false;
static bool      _testLooping        = false;
static bool      _testRunning        = false;  // true only while play is active
static int       _lastBroadcastFrame = -2;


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


// Returns true when the test tool has claimed the servo.
// Call in main.ino loop() to skip the state machine while testing.
bool isTestModeActive() { return _testModeActive; }

// Broadcast a keyframe index to the test page's frame list.
// frame = -1 signals playback complete / stopped.
static void _wsTestFrameUpdate(int frame) {
  String j = "{\"t\":\"tf\",\"f\":";
  j += frame;
  j += "}";
  _wsServer.broadcastTXT(j);
}

// Advance test animation one tick; handle loop / completion signals.
// Call from main.ino loop() when isTestModeActive().
void tickTestMode() {
  if (!_testModeActive || _testPaused) return;

  tickAnimation();

  int f = isAnimationComplete() ? -1 : getActiveKeyframe();
  if (f != _lastBroadcastFrame) {
    _lastBroadcastFrame = f;
    _wsTestFrameUpdate(f);
  }

  if (isAnimationComplete()) {
    if (_testLooping && _testRunning) {
      startAnimation(&_testAnimation);
      _lastBroadcastFrame = -2;
    } else {
      _testRunning = false;
    }
  }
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

static void _handleAnimationsPage() {
  _httpServer.send(200, "text/html", FPSTR(PAGE_ANIMATIONS));
}

// Serve the raw JSON file directly so the editor can fetch it.
static void _handleAnimationsJson() {
  if (!LittleFS.exists(ANIMATIONS_FILE)) {
    _httpServer.send(404, "text/plain", "animations.json not found");
    return;
  }
  File f = LittleFS.open(ANIMATIONS_FILE, "r");
  if (!f) {
    _httpServer.send(500, "text/plain", "Failed to open file");
    return;
  }
  _httpServer.streamFile(f, "application/json");
  f.close();
}

// Receive a new JSON body, write it to LittleFS, then reload animations.
static void _handleAnimationsSave() {
  String body = _httpServer.arg("plain");
  if (body.length() == 0) {
    _httpServer.send(400, "text/plain", "Empty body");
    return;
  }

  // Quick JSON sanity check
  JsonDocument probe;
  if (deserializeJson(probe, body) != DeserializationError::Ok) {
    _httpServer.send(400, "text/plain", "Invalid JSON");
    return;
  }

  File f = LittleFS.open(ANIMATIONS_FILE, "w");
  if (!f) {
    _httpServer.send(500, "text/plain", "Failed to write file");
    return;
  }
  f.print(body);
  f.close();

  // Reload animations and rebuild decks immediately
  loadAnimations();
  buildDecks();

  String resp = "Saved — " + String(animationCount) + " animations loaded";
  wsBroadcast("[ANIM] " + resp);
  _httpServer.send(200, "text/plain", resp);
}

static void _handleTestPage() {
  _httpServer.send(200, "text/html", FPSTR(PAGE_TEST));
}

static int _parseTestKeyframes(const String& body) {
  int count = 0;
  int start = 0;
  while (start < (int)body.length() && count < TEST_MAX_KEYFRAMES) {
    int nl = body.indexOf('\n', start);
    String line = (nl == -1) ? body.substring(start) : body.substring(start, nl);
    line.trim();
    start = (nl == -1) ? (int)body.length() : nl + 1;
    if (!line.length() || line.startsWith("//")) continue;
    int c1 = line.indexOf(',');
    if (c1 == -1) continue;
    int c2 = line.indexOf(',', c1 + 1);
    if (c2 == -1) continue;
    _testKeyframes[count].position = line.substring(0, c1).toInt();
    _testKeyframes[count].travel   = line.substring(c1 + 1, c2).toInt();
    _testKeyframes[count].duration = line.substring(c2 + 1).toInt();
    count++;
  }
  return count;
}

static void _handleTestMode() {
  if (_httpServer.hasArg("v")) {
    _testModeActive = _httpServer.arg("v") == "1";
    if (!_testModeActive) {
      _testPaused = false;
      stopAnimation();
    }
    wsBroadcast(_testModeActive ? "[TEST] Test mode ON" : "[TEST] Test mode OFF");
  }
  _httpServer.send(200, "text/plain", "OK");
}

static void _handleTestPlay() {
  String body = _httpServer.arg("plain");
  int count = _parseTestKeyframes(body);
  if (count == 0) {
    _httpServer.send(400, "text/plain", "No valid keyframes");
    return;
  }
  _testAnimation.keyframes     = _testKeyframes;
  _testAnimation.keyframeCount = count;
  _testAnimation.name          = "test";
  _testAnimation.zones         = 0;
  _testPaused              = false;
  _testRunning             = true;
  _lastBroadcastFrame      = -2;
  startAnimation(&_testAnimation);
  _httpServer.send(200, "text/plain", "OK");
  wsBroadcast("[TEST] Playing " + String(count) + " keyframe(s)");
}

static void _handleTestPause() {
  _testPaused = !_testPaused;
  wsBroadcast(_testPaused ? "[TEST] Paused" : "[TEST] Resumed");
  _httpServer.send(200, "text/plain", "OK");
}

static void _handleTestStop() {
  _testPaused  = false;
  _testRunning = false;
  _lastBroadcastFrame = -2;
  stopAnimation();
  _wsTestFrameUpdate(-1);
  wsBroadcast("[TEST] Stopped");
  _httpServer.send(200, "text/plain", "OK");
}

static void _handleTestLoop() {
  if (_httpServer.hasArg("v")) _testLooping = _httpServer.arg("v") == "1";
  _httpServer.send(200, "text/plain", "OK");
}

static void _handleTestStep() {
  if (!_testPaused) { _httpServer.send(200, "text/plain", "OK"); return; }
  int d = 0;
  if (_httpServer.hasArg("d")) d = _httpServer.arg("d").toInt();
  int next = getActiveKeyframe() + d;
  stepToKeyframe(next);
  int f = getActiveKeyframe();
  _lastBroadcastFrame = f;
  _wsTestFrameUpdate(f);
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
  _httpServer.on("/",                _handleRoot);
  _httpServer.on("/settings",        _handleSettings);
  _httpServer.on("/mute",            _handleMute);
  _httpServer.on("/animations",      _handleAnimationsPage);
  _httpServer.on("/animations.json", _handleAnimationsJson);
  _httpServer.on("/animations/save", _handleAnimationsSave);
  _httpServer.on("/test",            _handleTestPage);
  _httpServer.on("/testmode",  _handleTestMode);
  _httpServer.on("/testplay",  _handleTestPlay);
  _httpServer.on("/testpause", _handleTestPause);
  _httpServer.on("/teststop",  _handleTestStop);
  _httpServer.on("/testloop",  _handleTestLoop);
  _httpServer.on("/teststep",  _handleTestStep);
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
