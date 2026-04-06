#ifndef HAT_WEBSERVER_H
#define HAT_WEBSERVER_H

#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <EEPROM.h>
#include <Preferences.h>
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
// WIFI CREDENTIALS
// ============================================================

#define AP_SSID     "TheEgoistLover"        // access point name (always on)
#define AP_PASSWORD ""                     // "" = open AP

// Station networks are managed via the browser settings page
// and stored in NVS — no hardcoded credentials needed.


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
// DASHBOARD PAGE (stored in flash via PROGMEM)
// ============================================================
// Placeholders like %ZONE_CLOSE_MAX% are replaced at serve time
// with the current live values of the extern variables above.

static const char PAGE_HTML[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>The Egoist Lover</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{background:#111;color:#ccc;font-family:monospace;font-size:13px;max-width:580px;margin:0 auto}
nav{display:flex;align-items:center;gap:10px;padding:9px 16px;border-bottom:1px solid #222;position:sticky;top:0;background:#111;z-index:10}
.brand{color:#fff;font-size:12px;letter-spacing:2px;opacity:.7}
.nav-links{display:flex;gap:6px;flex:1}
.nav-links a{color:#444;font-size:11px;text-decoration:none;padding:3px 7px;border-radius:2px;border:1px solid transparent}
.nav-links a:hover{color:#888}
.nav-links a.active{color:#ccc;border-color:#333}
.nav-right{display:flex;align-items:center;gap:8px;margin-left:auto}
#navPauseBtn{padding:4px 10px;font-size:11px}
#wsDot{font-size:14px;color:#555}
button.on{border-color:#f80;color:#f80}
.main{padding:16px}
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
<nav>
  <span class="brand">TEL</span>
  <div class="nav-links">
    <a href="/" class="active">Dashboard</a>
    <a href="/animations">Animations</a>
  </div>
  <div class="nav-right">
    <button id="navPauseBtn" onclick="togglePause()">⏸ Pause</button>
    <span id="wsDot" title="WebSocket">●</span>
  </div>
</nav>
<div class="main">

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

<div class="card" style="margin-top:12px">
<h2>WiFi Networks</h2>
<div id="wifiList"><span style="color:#333;font-size:11px">loading...</span></div>
<div class="row" style="margin-top:10px">
  <input type="text"     id="wSSID" placeholder="Network name" style="flex:1">
  <input type="password" id="wPass" placeholder="Password (blank if open)" style="flex:1;margin-left:6px">
</div>
<div class="btns"><button onclick="addWifi()">+ Add Network</button></div>
<p class="hint" style="margin-top:8px">Arduino tries each network in order at boot. Takes effect on reboot.</p>
</div>

</div><!-- .main -->

<script>
var ws, muted=false, testMode=false;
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
  document.getElementById('wsDot').style.color = col;
}
function togglePause() {
  testMode = !testMode;
  fetch('/testmode?v=' + (testMode ? '1' : '0'));
  updatePauseBtn();
}
function updatePauseBtn() {
  var b = document.getElementById('navPauseBtn');
  b.textContent = testMode ? '▶ Resume' : '⏸ Pause';
  b.className = testMode ? 'on' : '';
}
connect();
loadWifiList();

function updateDashboard(d) {
  var tm = d.state === 'TEST MODE';
  if (tm !== testMode) { testMode = tm; updatePauseBtn(); }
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

function loadWifiList() {
  fetch('/wifi/list')
    .then(function(r) { return r.json(); })
    .then(function(list) {
      var el = document.getElementById('wifiList');
      if (!list.length) { el.innerHTML = '<span style="color:#333;font-size:11px">No networks saved — device will run AP only.</span>'; return; }
      el.innerHTML = list.map(function(s) {
        return '<div style="display:flex;justify-content:space-between;align-items:center;padding:5px 0;border-bottom:1px solid #222">' +
          '<span style="color:#eee">' + s + '</span>' +
          '<button onclick="deleteWifi(\'' + s.replace(/'/g,"\\'") + '\')" style="padding:2px 8px;font-size:11px;border-color:#633;color:#f66">remove</button>' +
          '</div>';
      }).join('');
    })
    .catch(function() { document.getElementById('wifiList').innerHTML = '<span style="color:#f66;font-size:11px">Load failed</span>'; });
}

function addWifi() {
  var ssid = document.getElementById('wSSID').value.trim();
  if (!ssid) return;
  var pass = document.getElementById('wPass').value;
  fetch('/wifi/add?ssid=' + encodeURIComponent(ssid) + '&pass=' + encodeURIComponent(pass))
    .then(function() {
      document.getElementById('wSSID').value = '';
      document.getElementById('wPass').value = '';
      loadWifiList();
    });
}

function deleteWifi(ssid) {
  fetch('/wifi/delete?ssid=' + encodeURIComponent(ssid)).then(loadWifiList);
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
// TEST PAGE — redirects to /animations
// ============================================================

static const char PAGE_TEST[] PROGMEM = "<meta http-equiv='refresh' content='0;url=/animations'>";


// ============================================================
// ANIMATIONS PAGE (stored in flash)
// ============================================================

static const char PAGE_ANIMATIONS[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>The Egoist Lover — Animations</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{background:#111;color:#ccc;font-family:monospace;font-size:13px;max-width:680px;margin:0 auto}
nav{display:flex;align-items:center;gap:10px;padding:9px 16px;border-bottom:1px solid #222;position:sticky;top:0;background:#111;z-index:10}
.brand{color:#fff;font-size:12px;letter-spacing:2px;opacity:.7}
.nav-links{display:flex;gap:6px;flex:1}
.nav-links a{color:#444;font-size:11px;text-decoration:none;padding:3px 7px;border-radius:2px;border:1px solid transparent}
.nav-links a:hover{color:#888}
.nav-links a.active{color:#ccc;border-color:#333}
.nav-right{display:flex;align-items:center;gap:8px;margin-left:auto}
#navPauseBtn{padding:4px 10px;font-size:11px}
#wsDot{font-size:14px;color:#555}
.main{padding:16px}
h2{color:#fff;margin-bottom:10px;font-size:11px;letter-spacing:2px;text-transform:uppercase;opacity:.5}
.card{background:#1a1a1a;border:1px solid #2a2a2a;padding:14px;margin-bottom:12px;border-radius:2px}
textarea{width:100%;background:#000;border:1px solid #444;color:#eee;padding:8px;font-family:monospace;font-size:12px;resize:vertical;border-radius:2px}
#kfInput{height:110px}
#jsonPreview{height:100px;color:#0a0}
#editor{height:260px;color:#0f0}
.hint{color:#333;font-size:11px;margin-top:6px}
button{background:#222;border:1px solid #444;color:#ddd;padding:6px 12px;cursor:pointer;font-family:monospace;font-size:12px;border-radius:2px}
button:hover{background:#2a2a2a;border-color:#666}
button:disabled{opacity:.25;cursor:default;pointer-events:none}
button.on{border-color:#f80;color:#f80}
button.on-green{border-color:#0f0;color:#0f0}
.btns{display:flex;gap:6px;margin-top:8px;flex-wrap:wrap;align-items:center}
.row{display:flex;align-items:center;gap:8px;margin-bottom:8px}
.lbl{width:55px;color:#555;font-size:11px;flex-shrink:0}
input[type=text]{background:#000;border:1px solid #444;color:#eee;padding:4px 6px;font-family:monospace;font-size:12px;border-radius:2px;flex:1;min-width:0}
.zcheck{display:flex;gap:14px;margin-bottom:8px}
.zcheck label{color:#666;font-size:12px;display:flex;align-items:center;gap:5px;cursor:pointer}
.acard{background:#111;border:1px solid #222;padding:9px 12px;margin-bottom:5px;border-radius:2px;display:flex;justify-content:space-between;align-items:center;gap:8px}
.acard:last-child{margin-bottom:0}
.aleft{flex:1;min-width:0}
.aname{color:#eee;font-size:13px;margin-bottom:4px}
.atags{display:flex;gap:4px;flex-wrap:wrap}
.tag{font-size:10px;padding:1px 6px;border-radius:10px;border:1px solid}
.tag.close{background:#2a1a1a;border-color:#4a2a2a;color:#a55}
.tag.near{background:#1a1a2a;border-color:#2a2a4a;color:#55a}
.tag.far{background:#1a2a1a;border-color:#2a3a2a;color:#5a8}
.frame{padding:5px 8px;margin-bottom:3px;border-radius:2px;border:1px solid #1a1a1a;color:#444;font-size:12px;display:flex;gap:10px}
.frame.active{background:#0a2a0a;border-color:#0f0;color:#eee}
.frame.done{color:#222}
.fn{width:24px;flex-shrink:0}
.frame.active .fn{color:#0f0}
#buildStatus{color:#555;font-size:11px;margin-top:8px}
#msg{font-size:11px;color:#555}
#msg.ok{color:#0f0}
#msg.err{color:#f66}
</style>
</head>
<body>
<nav>
  <span class="brand">TEL</span>
  <div class="nav-links">
    <a href="/">Dashboard</a>
    <a href="/animations" class="active">Animations</a>
  </div>
  <div class="nav-right">
    <button id="navPauseBtn" onclick="togglePause()">⏸ Pause</button>
    <span id="wsDot" title="WebSocket">●</span>
  </div>
</nav>
<div class="main">

<div class="card">
<h2>Animation Library</h2>
<div id="animCards"><p class="hint">Loading...</p></div>
</div>

<div class="card">
<h2>Build Animation</h2>
<div class="row"><span class="lbl">Name</span><input type="text" id="animName" placeholder="my_animation" oninput="onFormChange();updatePreview()"></div>
<div class="zcheck">
  <label><input type="checkbox" id="az_close" onchange="onFormChange();updatePreview()"> close</label>
  <label><input type="checkbox" id="az_near" checked onchange="onFormChange();updatePreview()"> near</label>
  <label><input type="checkbox" id="az_far" onchange="onFormChange();updatePreview()"> far</label>
</div>
<textarea id="kfInput" placeholder="90, 0, 200&#10;60, 150, 300&#10;90, 150, 400" oninput="onFormChange();updatePreview()" spellcheck="false"></textarea>
<p class="hint">One keyframe per line — position°, travel_ms, hold_ms &nbsp;·&nbsp; travel=0 snaps instantly</p>
<div class="btns">
  <button onclick="parseAndShow()">Parse</button>
  <button onclick="playBuild()">▶ Play</button>
  <button onclick="pauseBuild()">⏸ Pause</button>
  <button onclick="stopBuild()">■ Stop</button>
  <button id="loopBtn" onclick="toggleLoop()">⟳ Loop: Off</button>
</div>
<div class="btns">
  <button id="bkBtn" onclick="step(-1)" disabled>◀ Back</button>
  <button id="fwdBtn" onclick="step(1)" disabled>Fwd ▶</button>
  <span style="color:#333;font-size:11px;padding-top:6px">pause first to step</span>
</div>
<div id="frameList" style="margin-top:10px"><p class="hint">Parse to preview frames here.</p></div>
<div id="buildStatus">—</div>
<h2 style="margin-top:14px">JSON Preview</h2>
<textarea id="jsonPreview" readonly spellcheck="false"></textarea>
<div class="btns">
  <button onclick="addAnimation()">+ Add to Library</button>
</div>
</div>

<div class="card">
<h2>JSON Editor</h2>
<textarea id="editor" spellcheck="false"></textarea>
<p class="hint">Direct edit — or use Add to Library above and Save here.</p>
<div class="btns">
  <button onclick="saveAnimations()">Save &amp; Reload</button>
  <button onclick="loadFromDevice()">Revert</button>
  <span id="msg"></span>
</div>
</div>

</div><!-- .main -->
<script>
var ws, testMode=false, looping=false, buildPaused=false;
var parsedFrames=[], currentFrame=-1;
var currentAnims=[], currentHome='home';

// ── WebSocket ──────────────────────────────────────────────
function connect(){
  ws=new WebSocket('ws://'+location.hostname+':81/');
  ws.onopen=function(){setWsDot('#0f0');};
  ws.onclose=function(){setWsDot('#f66');setTimeout(connect,2000);};
  ws.onmessage=function(e){
    try{
      var d=JSON.parse(e.data);
      if(d.t==='tf'){onFrameUpdate(d.f);return;}
      if(d.t==='s'){var tm=d.state==='TEST MODE';if(tm!==testMode){testMode=tm;updatePauseBtn();}}
    }catch(ex){}
  };
}
function setWsDot(c){document.getElementById('wsDot').style.color=c;}
connect();

// ── Nav Pause button ───────────────────────────────────────
function togglePause(){
  testMode=!testMode;
  fetch('/testmode?v='+(testMode?'1':'0'));
  if(!testMode){fetch('/teststop');setBuildStatus('Stopped');}
  updatePauseBtn();
}
function updatePauseBtn(){
  var b=document.getElementById('navPauseBtn');
  b.textContent=testMode?'▶ Resume':'⏸ Pause';
  b.className=testMode?'on':'';
}

// ── Library ────────────────────────────────────────────────
function loadFromDevice(){
  setMsg('Loading...','');
  fetch('/animations/json')
    .then(function(r){if(!r.ok)throw new Error('HTTP '+r.status);return r.json();})
    .then(function(data){
      currentAnims=data.animations||[];
      currentHome=data.home||'home';
      document.getElementById('editor').value=formatAnimJson(data);
      renderCards();
      setMsg('Loaded — '+currentAnims.length+' animations','ok');
    })
    .catch(function(e){setMsg('Load failed: '+e.message,'err');});
}

function renderCards(){
  var el=document.getElementById('animCards');
  if(!currentAnims.length){el.innerHTML='<p class="hint">No animations loaded.</p>';return;}
  el.innerHTML=currentAnims.map(function(a,i){
    var tags=(a.zones||[]).map(function(z){return'<span class="tag '+z+'">'+z+'</span>';}).join('');
    return'<div class="acard">'+
      '<div class="aleft">'+
        '<div class="aname">'+a.name+(a.name===currentHome?' <span style="color:#555;font-size:10px">(home)</span>':'')+'</div>'+
        '<div class="atags">'+tags+'</div>'+
      '</div>'+
      '<button onclick="playLibraryAnim('+i+')" style="flex-shrink:0;border-color:#2a4a2a;color:#4a8">▶</button>'+
    '</div>';
  }).join('');
}

function playLibraryAnim(idx){
  var anim=currentAnims[idx];
  if(!anim)return;
  ensurePaused();
  var body=anim.keyframes.map(function(kf){return kf.join(', ');}).join('\n');
  fetch('/testplay',{method:'POST',body:body});
  setBuildStatus('Playing: '+anim.name);
}

// ── Builder form — localStorage persistence ────────────────
function onFormChange(){
  localStorage.setItem('tel_kfInput',document.getElementById('kfInput').value);
  localStorage.setItem('tel_animName',document.getElementById('animName').value);
  ['close','near','far'].forEach(function(z){
    localStorage.setItem('tel_az_'+z,document.getElementById('az_'+z).checked?'1':'0');
  });
}
function restoreFormState(){
  var kf=localStorage.getItem('tel_kfInput');
  if(kf!==null)document.getElementById('kfInput').value=kf;
  var nm=localStorage.getItem('tel_animName');
  if(nm!==null)document.getElementById('animName').value=nm;
  ['close','near','far'].forEach(function(z){
    var v=localStorage.getItem('tel_az_'+z);
    if(v!==null)document.getElementById('az_'+z).checked=v==='1';
  });
}

// ── Keyframe Parser ────────────────────────────────────────
function parseKfText(){
  var out=[];
  document.getElementById('kfInput').value.split('\n').forEach(function(line){
    line=line.trim();
    if(!line||line.startsWith('//'))return;
    var p=line.split(',');
    if(p.length>=3)out.push({pos:parseInt(p[0]),travel:parseInt(p[1]),hold:parseInt(p[2])});
  });
  return out;
}
function parseAndShow(){
  parsedFrames=parseKfText();
  renderFrameList(-1);
  updatePreview();
}
function renderFrameList(activeIdx){
  var el=document.getElementById('frameList');
  if(!parsedFrames.length){el.innerHTML='<p class="hint">No valid keyframes.</p>';return;}
  var h='';
  for(var i=0;i<parsedFrames.length;i++){
    var f=parsedFrames[i],cls=i===activeIdx?'active':(activeIdx>=0&&i<activeIdx?'done':'');
    h+='<div class="frame '+cls+'" id="fr'+i+'">'+
      '<span class="fn">#'+(i+1)+'</span>'+
      '<span>'+f.pos+'°</span>'+
      '<span>travel '+f.travel+'ms</span>'+
      '<span>hold '+f.hold+'ms</span>'+
    '</div>';
  }
  el.innerHTML=h;
  if(activeIdx>=0){var r=document.getElementById('fr'+activeIdx);if(r)r.scrollIntoView({block:'nearest'});}
}
function onFrameUpdate(f){
  currentFrame=f;
  setStepping(buildPaused&&f!==-1);
  if(f===-1){
    setBuildStatus(looping?'Looping...':'Complete');
    if(!looping)renderFrameList(-1);
  }else{
    if(parsedFrames.length)renderFrameList(f);
    setBuildStatus('Frame '+(f+1)+(parsedFrames.length?' / '+parsedFrames.length:''));
  }
}
function setStepping(on){
  document.getElementById('bkBtn').disabled=!on;
  document.getElementById('fwdBtn').disabled=!on;
}

// ── Playback ───────────────────────────────────────────────
function ensurePaused(){
  if(!testMode){testMode=true;fetch('/testmode?v=1');updatePauseBtn();}
}
function playBuild(){
  parsedFrames=parseKfText();
  if(!parsedFrames.length)return;
  ensurePaused();
  buildPaused=false;setStepping(false);
  fetch('/testplay',{method:'POST',body:parsedFrames.map(function(f){return f.pos+', '+f.travel+', '+f.hold;}).join('\n')});
  setBuildStatus('Playing...');
  renderFrameList(0);
}
function pauseBuild(){
  buildPaused=!buildPaused;
  fetch('/testpause');
  setStepping(buildPaused);
  setBuildStatus(buildPaused?'Paused':'Resuming...');
}
function stopBuild(){
  buildPaused=false;looping=false;
  document.getElementById('loopBtn').textContent='⟳ Loop: Off';
  document.getElementById('loopBtn').className='';
  setStepping(false);fetch('/teststop');
  renderFrameList(-1);setBuildStatus('Stopped');
}
function toggleLoop(){
  looping=!looping;
  fetch('/testloop?v='+(looping?'1':'0'));
  var b=document.getElementById('loopBtn');
  b.textContent='⟳ Loop: '+(looping?'On':'Off');
  b.className=looping?'on-green':'';
}
function step(d){fetch('/teststep?d='+d);}

// ── JSON Preview ───────────────────────────────────────────
function buildPreviewJson(){
  var frames=parsedFrames.length?parsedFrames:parseKfText();
  if(!frames.length)return'';
  var name=document.getElementById('animName').value.trim()||'my_animation';
  var zones=['close','near','far'].filter(function(z){return document.getElementById('az_'+z).checked;});
  var kfLines=frames.map(function(f){return'    ['+f.pos+', '+f.travel+', '+f.hold+']';}).join(',\n');
  return'{\n  "name": "'+name+'",\n  "zones": '+JSON.stringify(zones)+',\n  "keyframes": [\n'+kfLines+'\n  ]\n}';
}
function updatePreview(){
  document.getElementById('jsonPreview').value=buildPreviewJson();
}

// ── Add to Library ─────────────────────────────────────────
function addAnimation(){
  var name=document.getElementById('animName').value.trim();
  if(!name){setMsg('Name required','err');return;}
  var zones=['close','near','far'].filter(function(z){return document.getElementById('az_'+z).checked;});
  if(!zones.length){setMsg('Select at least one zone','err');return;}
  var keyframes=parseKfText().map(function(f){return[f.pos,f.travel,f.hold];});
  if(!keyframes.length){setMsg('No valid keyframes','err');return;}
  var txt=document.getElementById('editor').value;
  var data;
  try{data=JSON.parse(txt);}catch(e){setMsg('Fix JSON errors first','err');return;}
  data.animations.push({name:name,zones:zones,keyframes:keyframes});
  document.getElementById('editor').value=formatAnimJson(data);
  currentAnims=data.animations;
  renderCards();
  setMsg('"'+name+'" added — hit Save & Reload to persist','ok');
}

// ── JSON Editor ────────────────────────────────────────────
function formatAnimJson(data){
  var out='{\n  "home": '+JSON.stringify(data.home||'home')+',\n  "animations": [\n';
  var anims=data.animations||[];
  anims.forEach(function(a,i){
    out+='    {\n';
    out+='      "name": '+JSON.stringify(a.name)+',\n';
    out+='      "zones": '+JSON.stringify(a.zones)+',\n';
    out+='      "keyframes": [\n';
    a.keyframes.forEach(function(kf,ki){
      out+='        '+JSON.stringify(kf)+(ki<a.keyframes.length-1?',':'')+'\n';
    });
    out+='      ]\n    }'+(i<anims.length-1?',':'')+'\n';
  });
  return out+'  ]\n}';
}
function saveAnimations(){
  var txt=document.getElementById('editor').value;
  try{JSON.parse(txt);}catch(e){setMsg('Invalid JSON: '+e.message,'err');return;}
  setMsg('Saving...','');
  fetch('/animations/save',{method:'POST',headers:{'Content-Type':'application/json'},body:txt})
    .then(function(r){if(!r.ok)return r.text().then(function(t){throw new Error(t);});return r.text();})
    .then(function(m){setMsg(m,'ok');loadFromDevice();})
    .catch(function(e){setMsg('Save failed: '+e.message,'err');});
}

function setBuildStatus(t){document.getElementById('buildStatus').textContent=t;}
function setMsg(txt,type){var el=document.getElementById('msg');el.textContent=txt;el.className=type||'';}

// ── Init ───────────────────────────────────────────────────
restoreFormState();
updatePreview();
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

// ---- WiFi network list helpers ----

#define WIFI_NVS_KEY "wifi_nets"

static String _loadWifiJson() {
  Preferences p; p.begin("hat", true);
  String s = p.getString(WIFI_NVS_KEY, "[]"); p.end();
  return s;
}

static void _saveWifiJson(const String& json) {
  Preferences p; p.begin("hat", false);
  p.putString(WIFI_NVS_KEY, json); p.end();
}

static void _handleWifiList() {
  JsonDocument doc;
  deserializeJson(doc, _loadWifiJson());
  String resp = "[";
  bool first = true;
  for (JsonObject net : doc.as<JsonArray>()) {
    if (!first) resp += ",";
    resp += "\"" + String(net["s"].as<const char*>()) + "\"";
    first = false;
  }
  resp += "]";
  _httpServer.send(200, "application/json", resp);
}

static void _handleWifiAdd() {
  String ssid = _httpServer.arg("ssid");
  String pass = _httpServer.arg("pass");
  if (!ssid.length()) { _httpServer.send(400, "text/plain", "No SSID"); return; }

  JsonDocument doc;
  deserializeJson(doc, _loadWifiJson());
  JsonArray arr = doc.as<JsonArray>();

  // Update existing entry or append
  bool found = false;
  for (JsonObject net : arr) {
    if (String(net["s"].as<const char*>()) == ssid) {
      net["p"] = pass; found = true; break;
    }
  }
  if (!found) {
    JsonObject n = arr.add<JsonObject>();
    n["s"] = ssid; n["p"] = pass;
  }

  String out; serializeJson(doc, out);
  _saveWifiJson(out);
  wsBroadcast("[WIFI] Saved network: " + ssid);
  _httpServer.send(200, "text/plain", "OK");
}

static void _handleWifiDelete() {
  String ssid = _httpServer.arg("ssid");
  if (!ssid.length()) { _httpServer.send(400, "text/plain", "No SSID"); return; }

  JsonDocument src;
  deserializeJson(src, _loadWifiJson());
  JsonDocument dst;
  JsonArray newArr = dst.to<JsonArray>();
  for (JsonObject net : src.as<JsonArray>()) {
    if (String(net["s"].as<const char*>()) != ssid) {
      JsonObject c = newArr.add<JsonObject>();
      c["s"] = net["s"]; c["p"] = net["p"];
    }
  }
  String out; serializeJson(dst, out);
  _saveWifiJson(out);
  wsBroadcast("[WIFI] Removed network: " + ssid);
  _httpServer.send(200, "text/plain", "OK");
}

static void _handleAnimationsPage() {
  _httpServer.send(200, "text/html", FPSTR(PAGE_ANIMATIONS));
}

// Serve the stored JSON so the browser editor can fetch it.
static void _handleAnimationsJson() {
  Preferences prefs;
  prefs.begin(ANIM_NVS_NS, true);
  bool hasKey = prefs.isKey(ANIM_NVS_KEY);
  String json = hasKey ? prefs.getString(ANIM_NVS_KEY, "") : "";
  prefs.end();

  if (!hasKey || json.length() == 0) {
    _httpServer.send(404, "text/plain", "No animations saved yet");
    return;
  }
  _httpServer.send(200, "application/json", json);
}

// Receive a new JSON body, write it to NVS, then reload animations.
static void _handleAnimationsSave() {
  String body = _httpServer.arg("plain");
  if (body.length() == 0) {
    _httpServer.send(400, "text/plain", "Empty body");
    return;
  }

  JsonDocument probe;
  if (deserializeJson(probe, body) != DeserializationError::Ok) {
    _httpServer.send(400, "text/plain", "Invalid JSON");
    return;
  }

  Preferences prefs;
  prefs.begin(ANIM_NVS_NS, false);  // read-write
  prefs.putString(ANIM_NVS_KEY, body);
  prefs.end();

  loadAnimations();
  buildDecks();

  String resp = "Saved — " + String(animationCount) + " animations loaded";
  wsBroadcast("[ANIM] " + resp);
  _httpServer.send(200, "text/plain", resp);
}

static void _handleTestPage() {
  _httpServer.sendHeader("Location", "/animations", true);
  _httpServer.send(302, "text/plain", "");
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
  strncpy(_testAnimation.name, "test", sizeof(_testAnimation.name));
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

  // Seed default network on first boot if list is empty
  {
    Preferences _chk; _chk.begin("hat", true);
    bool hasNets = _chk.isKey(WIFI_NVS_KEY); _chk.end();
    if (!hasNets) {
      _saveWifiJson("[{\"s\":\"Thirdfloor\",\"p\":\"$Tcjas631A\"}]");
      Serial.println("[WIFI] Seeded default network");
    }
  }

  // Station — try each saved network in order, stop at first success
  {
    JsonDocument wdoc;
    deserializeJson(wdoc, _loadWifiJson());
    JsonArray nets = wdoc.as<JsonArray>();
    bool connected = false;

    for (JsonObject net : nets) {
      const char* ssid = net["s"] | "";
      const char* pass = net["p"] | "";
      if (!strlen(ssid)) continue;

      Serial.print("[WIFI] Trying: "); Serial.println(ssid);
      WiFi.begin(ssid, pass);
      int tries = 0;
      while (WiFi.status() != WL_CONNECTED && tries < 16) {
        delay(500); Serial.print("."); tries++;
      }
      Serial.println();

      if (WiFi.status() == WL_CONNECTED) {
        Serial.print("[WIFI] STA connected  —  http://");
        Serial.println(WiFi.localIP());
        if (MDNS.begin("the-egoist-lover")) {
          Serial.println("[WIFI] mDNS started  —  http://the-egoist-lover.local");
        }
        connected = true;
        break;
      }
      Serial.println("[WIFI] Not found, trying next...");
      WiFi.disconnect();
      delay(100);
    }

    if (!connected) Serial.println("[WIFI] No saved networks found — AP only");
  }

  // OTA updates — accessible from Arduino IDE "Port" menu over WiFi
  ArduinoOTA.setHostname("the-egoist-lover");
  ArduinoOTA.onStart([]() {
    String t = ArduinoOTA.getCommand() == U_FLASH ? "firmware" : "filesystem";
    wsBroadcast("[OTA] Starting update: " + t);
    Serial.println("[OTA] Start: " + t);
  });
  ArduinoOTA.onEnd([]() {
    wsBroadcast("[OTA] Update complete — rebooting");
    Serial.println("[OTA] Done");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    static int lastPct = -1;
    int pct = progress / (total / 100);
    if (pct != lastPct && pct % 10 == 0) {
      lastPct = pct;
      wsBroadcast("[OTA] " + String(pct) + "%");
      Serial.printf("[OTA] %u%%\r", pct);
    }
  });
  ArduinoOTA.onError([](ota_error_t error) {
    String msg = "[OTA] Error: ";
    if      (error == OTA_AUTH_ERROR)    msg += "auth failed";
    else if (error == OTA_BEGIN_ERROR)   msg += "begin failed";
    else if (error == OTA_CONNECT_ERROR) msg += "connect failed";
    else if (error == OTA_RECEIVE_ERROR) msg += "receive failed";
    else if (error == OTA_END_ERROR)     msg += "end failed";
    else                                 msg += String(error);
    wsBroadcast(msg);
    Serial.println(msg);
  });
  ArduinoOTA.begin();
  Serial.println("[OTA] Ready — visible in Arduino IDE > Port when on same network");

  // HTTP routes
  _httpServer.on("/",                _handleRoot);
  _httpServer.on("/settings",        _handleSettings);
  _httpServer.on("/mute",            _handleMute);
  _httpServer.on("/wifi/list",        _handleWifiList);
  _httpServer.on("/wifi/add",         _handleWifiAdd);
  _httpServer.on("/wifi/delete",      _handleWifiDelete);
  _httpServer.on("/animations",       _handleAnimationsPage);
  _httpServer.on("/animations/json", _handleAnimationsJson);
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
  ArduinoOTA.handle();
  _httpServer.handleClient();
  _wsServer.loop();
}


#endif // HAT_WEBSERVER_H
