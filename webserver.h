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

// ============================================================
// WIFI CREDENTIALS
// ============================================================

#define AP_SSID     "TheEgoistLover"
#define AP_PASSWORD ""

// ============================================================
// TUNING VARIABLES
// ============================================================

extern int ZONE_CLOSE_MAX;
extern int ZONE_NEAR_MAX;
extern int ZONE_FAR_MAX;
extern int COOLDOWN_CLOSE_MS;
extern int COOLDOWN_NEAR_MS;
extern int COOLDOWN_FAR_MS;
extern int RETRIGGER_DELAY_MS;
extern int ZONE_CHECK_TIMEOUT_MS;
extern int SEN_MIN_GATE;
extern int SEN_MAX_GATE;
extern int SEN_ABS_DELAY;
extern int SERVO_MIN_ANGLE;
extern int SERVO_MAX_ANGLE;
extern int COOLDOWN_VARIANCE;

extern MmWave mmwave;


// ============================================================
// SHARED SHELL — nav bar, log panel, page-swap engine
// ============================================================
// Both pages embed this verbatim.  Page-specific content goes
// inside <div id="main"> and is swapped by the router.
// ============================================================

// CSS shared across both pages
static const char CSS_SHARED[] PROGMEM = R"css(
*{box-sizing:border-box;margin:0;padding:0}
body{background:#111;color:#ccc;font-family:monospace;font-size:13px;margin:0 auto}
nav{display:flex;align-items:center;gap:10px;padding:9px 16px;border-bottom:1px solid #222;position:sticky;top:0;background:#111;z-index:200}
.brand{color:#fff;font-size:12px;letter-spacing:2px;opacity:.7}
.nav-links{display:flex;gap:6px;flex:1}
.nav-links a{color:#444;font-size:11px;text-decoration:none;padding:3px 7px;border-radius:2px;border:1px solid transparent;cursor:pointer}
.nav-links a:hover{color:#888}
.nav-links a.active{color:#ccc;border-color:#333}
.nav-right{display:flex;align-items:stretch;gap:6px;margin-left:auto}
.nav-right button{padding:4px 9px;font-size:11px}
#wsDot{font-size:14px;color:#555;margin-left:2px;align-self: center}
button{background:#222;border:1px solid #444;color:#ddd;padding:6px 12px;cursor:pointer;font-family:monospace;font-size:12px;border-radius:2px;display:flex;align-items:center}
button:hover{background:#2a2a2a;border-color:#666}
button:disabled{opacity:.25;cursor:default;pointer-events:none}
button.on{border-color:#f80;color:#f80}
button.muted{border-color:#633;color:#f66}
button.on-green{border-color:#0f0;color:#0f0}
h2{color:#fff;margin-bottom:10px;font-size:11px;letter-spacing:2px;text-transform:uppercase}
.card{background:#1a1a1a;border:1px solid #2a2a2a;padding:14px;margin-bottom:12px;border-radius:2px}
.hint{color:#333;font-size:11px;margin-top:6px}
.btns{display:flex;gap:6px;margin-top:8px;flex-wrap:wrap;align-items:center}
textarea{width:100%;background:#000;border:1px solid #444;color:#eee;padding:8px;font-family:monospace;font-size:12px;resize:vertical;border-radius:2px}
input[type=text],input[type=password]{background:#000;border:1px solid #444;color:#eee;padding:4px 6px;font-family:monospace;font-size:12px;border-radius:2px}
#main{padding:16px 16px 48px;max-width:680px;margin:0 auto;opacity:1;transition:opacity .25s ease,padding-bottom .3s ease}
#main.fading{opacity:0}
#logPanel{position:fixed;bottom:0;left:0;right:0;background:#0d0d0d;border-top:1px solid #1e1e1e;z-index:300;font-family:monospace;font-size:11px}
#logBar{display:flex;align-items:center;gap:8px;padding:5px 14px;cursor:pointer;color:#333;user-select:none;height:30px}
#logBar:hover{color:#555}
#logIcon{font-size:10px;width:10px}
#logLabel{font-size:10px;text-transform:uppercase;letter-spacing:1px}
#logCount{font-size:10px;color:#222;margin-left:4px}
#logScroll{margin-left:auto;padding:1px 8px;font-size:10px;cursor:pointer;border-color:#2a2a2a;color:#444}
#logScroll.active{border-color:#444;color:#666}
#logClear{padding:1px 8px;font-size:10px;cursor:pointer}
#logBody{max-height:0;overflow:hidden;padding:0 14px;color:#3a3a3a;white-space:pre-wrap;word-break:break-word;transition:max-height .3s ease,padding .3s ease}
#logBody.open{max-height:130px;overflow-y:auto;padding:6px 14px;border-top:1px solid #1a1a1a}
.msg{font-size:11px;color:#555}
.msg.ok{color:#0f0}
.msg.err{color:#f66}
.info-wrap{position:relative;display:inline-block;vertical-align:middle;margin-left:6px}
.info-btn{background:none;border:1px solid #2a2a2a;color:#333;font-size:10px;padding:0 4px;line-height:16px;cursor:pointer;border-radius:2px;font-family:monospace}
.info-btn:hover{color:#666;border-color:#444}
.info-tip{display:none;position:absolute;left:0;top:calc(100% + 4px);background:#161616;border:1px solid #333;color:#777;font-size:11px;line-height:1.6;padding:10px 12px;border-radius:2px;width:280px;z-index:100;white-space:normal;text-transform:none;letter-spacing:0}
.info-wrap:hover .info-tip,.info-tip.open{display:block}
)css";

// JS shared across both pages (nav, log, WS, router)
static const char JS_SHARED[] PROGMEM = R"js(
// ── Info tooltips ───────────────────────────────────────────
function tipToggle(btn){
  var tip=btn.nextElementSibling;
  var isOpen=tip.classList.contains('open');
  document.querySelectorAll('.info-tip.open').forEach(function(t){t.classList.remove('open');});
  if(!isOpen)tip.classList.add('open');
}
document.addEventListener('click',function(e){
  if(!e.target.closest('.info-wrap')){
    document.querySelectorAll('.info-tip.open').forEach(function(t){t.classList.remove('open');});
  }
});
// ── State ──────────────────────────────────────────────────
var ws, testMode=false, muted=false;
var _pauseClickTime=0;

// ── Log panel ──────────────────────────────────────────────
var _logOpen=false, _logLines=0, _logAutoScroll=true;
function toggleLog(){
  _logOpen=!_logOpen;
  var body=document.getElementById('logBody');
  body.className=_logOpen?'open':'';
  document.getElementById('logIcon').textContent=_logOpen?'▼':'▶';
  document.getElementById('main').style.paddingBottom=_logOpen?'172px':'48px';
  if(_logOpen&&_logAutoScroll)setTimeout(function(){body.scrollTop=body.scrollHeight;},320);
}
function toggleAutoScroll(e){
  if(e){e.preventDefault();e.stopPropagation();}
  _logAutoScroll=!_logAutoScroll;
  var b=document.getElementById('logScroll');
  b.className=_logAutoScroll?'active':'';
  b.title=_logAutoScroll?'Auto-scroll on — click to pause':'Auto-scroll paused — click to resume';
  if(_logAutoScroll){var el=document.getElementById('logBody');el.scrollTop=el.scrollHeight;}
}
function clearLog(e){
  if(e){e.preventDefault();e.stopPropagation();}
  document.getElementById('logBody').textContent='';
  _logLines=0;
  document.getElementById('logCount').textContent='';
}
function appendLog(msg){
  _logLines++;
  var el=document.getElementById('logBody');
  el.textContent+=msg+'\n';
  if(_logOpen&&_logAutoScroll)el.scrollTop=el.scrollHeight;
  document.getElementById('logCount').textContent='('+_logLines+')';
}

// ── WebSocket ──────────────────────────────────────────────
function wsConnect(){
  ws=new WebSocket('ws://'+location.hostname+':81/');
  ws.onopen=function(){document.getElementById('wsDot').style.color='#0f0';};
  ws.onclose=function(){document.getElementById('wsDot').style.color='#f66';setTimeout(wsConnect,2000);};
  ws.onmessage=function(e){
    try{
      var d=JSON.parse(e.data);
      if(d.t==='s'){onStateMsg(d);return;}
      if(d.t==='tf'){onFrameUpdate(d.f);return;}
      if(d.t==='h'){onHeartbeat(d);return;}
    }catch(ex){}
    appendLog(e.data);
  };
}

var _cdTimer=null,_cdEnd=0;
function _startCdTimer(ms){
  _cdEnd=Date.now()+ms;
  if(_cdTimer)clearInterval(_cdTimer);
  _cdTimer=setInterval(function(){
    var rem=Math.max(0,_cdEnd-Date.now());
    var el=document.getElementById('dCd');
    if(el)el.textContent=rem+' ms';
    if(rem===0){clearInterval(_cdTimer);_cdTimer=null;}
  },100);
}
function _stopCdTimer(){
  if(_cdTimer){clearInterval(_cdTimer);_cdTimer=null;}
  var el=document.getElementById('dCd');if(el)el.textContent='—';
}
function onStateMsg(d){
  var tm=d.state==='TEST MODE';
  if(Date.now()-_pauseClickTime>1500){
    if(tm!==testMode){testMode=tm;updatePauseBtn();}
  }
  if(typeof updateDashboard==='function')updateDashboard(d);
}
function onHeartbeat(d){
  var pr=document.getElementById('dPres');
  if(!pr)return;
  pr.textContent=d.pres?'YES  '+d.dist+' cm':'no';
  pr.style.color=d.pres?'#0f0':'#444';
}

// ── Nav controls ───────────────────────────────────────────
function togglePause(){
  testMode=!testMode;
  _pauseClickTime=Date.now();
  fetch('/testmode?v='+(testMode?'1':'0'));
  updatePauseBtn();
}
function updatePauseBtn(){
  var b=document.getElementById('navPauseBtn');
  var icoPlay='<svg xmlns="http://www.w3.org/2000/svg" width="11" height="11" fill="currentColor" viewBox="0 0 256 256" style="vertical-align:middle;margin-right:5px"><path d="M232.4,114.49,88.32,26.35a16,16,0,0,0-16.2-.3A15.86,15.86,0,0,0,64,39.87V216.13A15.94,15.94,0,0,0,80,232a16.07,16.07,0,0,0,8.36-2.35L232.4,141.51a15.81,15.81,0,0,0,0-27ZM80,215.94V40l143.83,88Z"></path></svg>';
  var icoPause='<svg xmlns="http://www.w3.org/2000/svg" width="11" height="11" fill="currentColor" viewBox="0 0 256 256" style="vertical-align:middle;margin-right:5px"><path d="M200,32H160a16,16,0,0,0-16,16V208a16,16,0,0,0,16,16h40a16,16,0,0,0,16-16V48A16,16,0,0,0,200,32Zm0,176H160V48h40ZM96,32H56A16,16,0,0,0,40,48V208a16,16,0,0,0,16,16H96a16,16,0,0,0,16-16V48A16,16,0,0,0,96,32Zm0,176H56V48H96Z"></path></svg>';
  b.innerHTML=testMode?icoPlay+'Resume Tracking System':icoPause+'Pause Tracking System';
  b.className=testMode?'on':'';
}
function toggleMute(){
  muted=!muted;
  fetch('/mute?v='+(muted?'1':'0'));
  var b=document.getElementById('navMuteBtn');
  b.textContent=muted?'Enable Servo':'Disable Servo';
  b.className=muted?'muted':'';
}

// ── Page router (swup-style, no full reload) ───────────────
var _routing=false, _scrollPos={};
function navigate(href){
  var destPath=new URL(href,location.href).pathname;
  if(_routing||location.pathname===destPath)return;
  _scrollPos[location.pathname]=window.scrollY;
  _routing=true;
  var main=document.getElementById('main');
  main.classList.add('fading');
  setTimeout(function(){
    fetch(href)
      .then(function(r){return r.text();})
      .then(function(html){
        var parser=new DOMParser();
        var doc=parser.parseFromString(html,'text/html');
        var newMain=doc.getElementById('main');
        if(newMain)main.innerHTML=newMain.innerHTML;
        document.querySelectorAll('.nav-links a').forEach(function(a){
          a.className=a.getAttribute('href')===destPath?'active':'';
        });
        document.title=doc.title;
        history.pushState({},'',href);
        var savedY=_scrollPos[destPath]||0;
        var reveal=function(){
          window.scrollTo(0,savedY);
          main.classList.remove('fading');
          _routing=false;
        };
        if(destPath==='/'||destPath==='/index.html')initDashboard(reveal);
        else if(destPath==='/animations')initAnimations(reveal);
        else reveal();
      })
      .catch(function(){window.location.href=href;_routing=false;});
  },250);
}

// Intercept nav link clicks and browser back/forward
document.querySelectorAll('.nav-links a').forEach(function(a){
  a.addEventListener('click',function(e){e.preventDefault();navigate(this.href);});
});
window.addEventListener('popstate',function(){navigate(location.href);});

// Highlight the active nav link on initial page load
(function(){
  var p=location.pathname;
  document.querySelectorAll('.nav-links a').forEach(function(a){
    a.className=a.getAttribute('href')===p?'active':'';
  });
})();

// ── Dashboard functions ─────────────────────────────────────
var STATE_COL={IDLE:'#444','ZONE CHECK':'#aa0',ANIMATING:'#0f0',COOLDOWN:'#08f',RETRIGGER:'#f80','TEST MODE':'#a0f'};

function updateDashboard(d){
  var st=document.getElementById('dState');
  if(!st)return;
  st.textContent=d.state;
  st.style.color=STATE_COL[d.state]||'#eee';
  var pr=document.getElementById('dPres');
  pr.textContent=d.pres?'YES  '+d.dist+' cm':'no';
  pr.style.color=d.pres?'#0f0':'#444';
  document.getElementById('dZone').textContent=(d.zone==='-'||d.zone==='OUT OF RANGE')?'—':d.zone;
  document.getElementById('dAnim').textContent=d.anim==='-'?'—':d.anim;
  if(d.cd_total>=0){_startCdTimer(d.cd_total);}else{_stopCdTimer();}
}
function loadWifiList(done){
  fetch('/wifi/list')
    .then(function(r){return r.json();})
    .then(function(list){
      var el=document.getElementById('wifiList');
      if(!el)return;
      if(!list.length){el.innerHTML='<span style="color:#333;font-size:11px">No networks saved.</span>';}
      else el.innerHTML=list.map(function(s){
        return '<div style="display:flex;justify-content:space-between;align-items:center;padding:5px 0;border-bottom:1px solid #222">'+
          '<span style="color:#eee">'+s+'</span>'+
          '<button onclick="deleteWifi(\''+s.replace(/'/g,"\\'")+'\')" style="padding:2px 8px;font-size:11px;border-color:#633;color:#f66">remove</button>'+
          '</div>';
      }).join('');
      if(done)done();
    })
    .catch(function(){
      var el=document.getElementById('wifiList');
      if(el)el.innerHTML='<span style="color:#f66;font-size:11px">Load failed</span>';
      if(done)done();
    });
}
function addWifi(){
  var ssid=document.getElementById('wSSID').value.trim();
  if(!ssid)return;
  var pass=document.getElementById('wPass').value;
  fetch('/wifi/add?ssid='+encodeURIComponent(ssid)+'&pass='+encodeURIComponent(pass))
    .then(function(){document.getElementById('wSSID').value='';document.getElementById('wPass').value='';loadWifiList();});
}
function deleteWifi(ssid){fetch('/wifi/delete?ssid='+encodeURIComponent(ssid)).then(loadWifiList);}
function applySettings(){
  var keys=['ZONE_CLOSE_MAX','ZONE_NEAR_MAX','ZONE_FAR_MAX','COOLDOWN_CLOSE_MS','COOLDOWN_NEAR_MS','COOLDOWN_FAR_MS','RETRIGGER_DELAY_MS','ZONE_CHECK_TIMEOUT_MS','COOLDOWN_VARIANCE'];
  var q=keys.map(function(k){return k+'='+document.getElementById(k).value;}).join('&');
  q+='&SEN_MIN='+document.getElementById('SEN_MIN').value;
  q+='&SEN_MAX='+document.getElementById('SEN_MAX').value;
  q+='&SEN_ABS='+document.getElementById('SEN_ABS').value;
  q+='&SERVO_MIN='+document.getElementById('SERVO_MIN').value;
  q+='&SERVO_MAX='+document.getElementById('SERVO_MAX').value;
  fetch('/settings?'+q).then(function(){
    var el=document.getElementById('applyMsg');
    if(!el)return;
    el.textContent='Settings applied';el.className='msg ok';
    setTimeout(function(){el.textContent='';el.className='msg';},3000);
  });
}
function updateCooldownRanges(){
  var pct=parseInt(document.getElementById('COOLDOWN_VARIANCE').value)||0;
  ['COOLDOWN_CLOSE_MS','COOLDOWN_NEAR_MS','COOLDOWN_FAR_MS','RETRIGGER_DELAY_MS'].forEach(function(id){
    var base=parseInt(document.getElementById(id).value)||0;
    var el=document.getElementById(id+'_range');
    if(!el)return;
    if(pct>0){var r=Math.round(base*pct/100);el.textContent=(base-r)+' – '+(base+r)+' ms';}
    else{el.textContent='';}
  });
}
function initDashboard(done){loadWifiList(function(){updateCooldownRanges();if(done)done();});}

// ── Animations page functions ───────────────────────────────
var looping=false, buildPaused=false, _buildPlaying=false;
var parsedFrames=[], currentFrame=-1;
var currentAnims=[], currentHome='home';

function onFrameUpdate(f){
  currentFrame=f;
  setStepping(buildPaused&&f!==-1);
  if(f===-1){
    setBuildStatus(looping?'Looping...':'Complete');
    if(!looping&&_buildPlaying)renderFrameList(-1);
  }else{
    if(parsedFrames.length&&_buildPlaying)renderFrameList(f);
    setBuildStatus('Frame '+(f+1)+(parsedFrames.length&&_buildPlaying?' / '+parsedFrames.length:''));
  }
}
function loadFromDevice(done){
  setMsg('Loading...','');
  fetch('/animations/json')
    .then(function(r){
      if(r.status===404){
        var empty={idle_animation:'home',animations:[]};
        currentAnims=[];currentHome='home';
        var ed=document.getElementById('editor');
        if(ed)ed.value=formatAnimJson(empty);
        renderCards();
        setMsg('No animations saved yet — add one to get started','');
        if(done)done();
        return null;
      }
      if(!r.ok)throw new Error('HTTP '+r.status);
      return r.json();
    })
    .then(function(data){
      if(!data)return;
      currentAnims=data.animations||[];
      currentHome=data.idle_animation||data.home||'home';
      var ed=document.getElementById('editor');
      if(ed)ed.value=formatAnimJson(data);
      renderCards();
      setMsg('Loaded — '+currentAnims.length+' animations','ok');
      if(done)done();
    })
    .catch(function(e){
      setMsg('Load failed: '+e.message,'err');
      if(done)done();
    });
}
function renderCards(){
  var el=document.getElementById('animCards');
  if(!el)return;
  if(!currentAnims.length){el.innerHTML='<p class="hint">No animations loaded.</p>';return;}
  el.innerHTML=currentAnims.map(function(a,i){
    var tags=(a.zones||[]).map(function(z){return'<span class="tag '+z+'">'+z+'</span>';}).join('');
    return'<div class="acard" id="acard_'+i+'">'+
      '<div class="aleft">'+
        '<div class="aname">'+a.name+(a.name===currentHome?' <span style="color:#555;font-size:10px">(home)</span>':'')+' </div>'+
        '<div class="atags">'+tags+'</div>'+
      '</div>'+
      '<div style="display:flex;gap:5px;flex-shrink:0">'+
        '<button id="playBtn_'+i+'" onclick="playLibraryAnim('+i+')" style="border-color:#2a4a2a;color:#4a8"><svg xmlns="http://www.w3.org/2000/svg" width="11" height="11" fill="currentColor" viewBox="0 0 256 256"><path d="M232.4,114.49,88.32,26.35a16,16,0,0,0-16.2-.3A15.86,15.86,0,0,0,64,39.87V216.13A15.94,15.94,0,0,0,80,232a16.07,16.07,0,0,0,8.36-2.35L232.4,141.51a15.81,15.81,0,0,0,0-27ZM80,215.94V40l143.83,88Z"></path></svg></button>'+
        '<button onclick="editAnimation('+i+')" style="border-color:#2a3a4a;color:#48a"><svg xmlns="http://www.w3.org/2000/svg" width="12" height="12" fill="currentColor" viewBox="0 0 256 256"><path d="M227.31,73.37,182.63,28.68a16,16,0,0,0-22.63,0L36.69,152A15.86,15.86,0,0,0,32,163.31V208a16,16,0,0,0,16,16H92.69A15.86,15.86,0,0,0,104,219.31L227.31,96a16,16,0,0,0,0-22.63ZM92.69,208H48V163.31l88-88L180.69,120ZM192,108.68,147.31,64l24-24L216,84.68Z"></path></svg></button>'+
        '<button onclick="deleteAnimation('+i+')" style="border-color:#4a2a2a;color:#a44"><svg xmlns="http://www.w3.org/2000/svg" width="11" height="11" fill="currentColor" viewBox="0 0 256 256"><path d="M216,48H176V40a24,24,0,0,0-24-24H104A24,24,0,0,0,80,40v8H40a8,8,0,0,0,0,16h8V208a16,16,0,0,0,16,16H192a16,16,0,0,0,16-16V64h8a8,8,0,0,0,0-16ZM96,40a8,8,0,0,1,8-8h48a8,8,0,0,1,8,8v8H96Zm96,168H64V64H192ZM112,104v64a8,8,0,0,1-16,0V104a8,8,0,0,1,16,0Zm48,0v64a8,8,0,0,1-16,0V104a8,8,0,0,1,16,0Z"></path></svg></button>'+
      '</div>'+
      '<div class="acard-bar" id="playBar_'+i+'"></div>'+
    '</div>';
  }).join('');
}
function editAnimation(idx){
  var anim=currentAnims[idx];
  if(!anim)return;
  document.getElementById('animName').value=anim.name;
  ['close','near','far'].forEach(function(z){
    document.getElementById('az_'+z).checked=(anim.zones||[]).indexOf(z)!==-1;
  });
  document.getElementById('kfInput').value=anim.keyframes.map(function(kf){return kf.join(', ');}).join('\n');
  onFormChange();updatePreview();liveParseKf();
  var el=document.getElementById('buildAnimationCard');
  var navH=document.querySelector('nav').offsetHeight;
  window.scrollTo({top:el.getBoundingClientRect().top+window.scrollY-navH,behavior:'smooth'});
}
function deleteAnimation(idx){
  var anim=currentAnims[idx];
  if(!anim)return;
  if(!confirm('Delete "'+anim.name+'"? This cannot be undone until you Save & Reload.'))return;
  var txt=document.getElementById('editor').value;
  var data;try{data=JSON.parse(txt);}catch(e){setMsg('Fix JSON errors first','err');return;}
  data.animations=data.animations.filter(function(a){return a.name!==anim.name;});
  document.getElementById('editor').value=formatAnimJson(data);
  currentAnims=data.animations;renderCards();
  setMsg('"'+anim.name+'" removed — hit Save & Reload to persist','ok');
}
var _playTimer=null;
function playLibraryAnim(idx){
  var anim=currentAnims[idx];
  if(!anim)return;
  ensurePaused();_buildPlaying=false;
  fetch('/testplay',{method:'POST',body:anim.keyframes.map(function(kf){return kf.join(', ');}).join('\n')});
  setBuildStatus('Playing: '+anim.name);
  // Clear any previous playback indicators
  if(_playTimer)clearTimeout(_playTimer);
  document.querySelectorAll('[id^="playBtn_"]').forEach(function(b){b.style.borderColor='';b.style.color='';});
  document.querySelectorAll('[id^="playBar_"]').forEach(function(b){b.style.transition='none';b.style.width='0%';});
  // Animate the bar and highlight the button
  var duration=anim.keyframes.reduce(function(s,kf){return s+kf[1]+kf[2];},0);
  var btn=document.getElementById('playBtn_'+idx);
  var bar=document.getElementById('playBar_'+idx);
  if(btn){btn.style.borderColor='#4a8';btn.style.color='#4a8';}
  if(bar){
    bar.offsetWidth; // force reflow so transition fires
    bar.style.transition='width '+duration+'ms linear';
    bar.style.width='100%';
  }
  _playTimer=setTimeout(function(){
    if(btn){btn.style.borderColor='';btn.style.color='';}
    if(bar){bar.style.transition='none';bar.style.width='0%';}
  },duration);
}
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
function parseKfLines(){
  var kfEl=document.getElementById('kfInput');
  if(!kfEl)return[];
  return kfEl.value.split('\n').map(function(line){
    var t=line.trim();
    if(!t||t.startsWith('//'))return null;
    var p=t.split(',');
    if(p.length<3)return{line:t,valid:false,error:'need 3 values'};
    var pos=parseInt(p[0]),travel=parseInt(p[1]),hold=parseInt(p[2]);
    if(isNaN(pos)||isNaN(travel)||isNaN(hold))return{line:t,valid:false,error:'non-numeric'};
    return{line:t,valid:true,pos:pos,travel:travel,hold:hold};
  }).filter(function(l){return l!==null;});
}
function parseKfText(){return parseKfLines().filter(function(l){return l.valid;});}
function liveParseKf(){
  var lines=parseKfLines();
  var allValid=lines.length>0&&lines.every(function(l){return l.valid;});
  parsedFrames=lines.filter(function(l){return l.valid;}).map(function(l){return{pos:l.pos,travel:l.travel,hold:l.hold};});
  var el=document.getElementById('frameList');
  if(el){
    if(!lines.length){el.innerHTML='<p class="hint">Type keyframes above to preview.</p>';}
    else{
      var h='',vi=0;
      lines.forEach(function(l){
        if(l.valid){h+='<div class="frame" id="fr'+vi+'"><span class="fn">#'+(vi+1)+'</span><span>'+l.pos+'°</span><span>travel '+l.travel+'ms</span><span>hold '+l.hold+'ms</span></div>';vi++;}
        else{h+='<div class="frame error"><span class="fn">!</span><span style="flex:1">'+l.line+'</span><span>'+l.error+'</span></div>';}
      });
      el.innerHTML=h;
    }
  }
  var pb=document.getElementById('playBuildBtn'),ab=document.getElementById('addAnimBtn');
  if(pb)pb.disabled=!allValid||!lines.length;
  if(ab)ab.disabled=!allValid||!lines.length;
  updatePreview();
}
function renderFrameList(activeIdx){
  var el=document.getElementById('frameList');
  if(!el)return;
  if(!parsedFrames.length){el.innerHTML='<p class="hint">No valid keyframes.</p>';return;}
  var h='';
  for(var i=0;i<parsedFrames.length;i++){
    var f=parsedFrames[i],cls=i===activeIdx?'active':(activeIdx>=0&&i<activeIdx?'done':'');
    h+='<div class="frame '+cls+'" id="fr'+i+'"><span class="fn">#'+(i+1)+'</span><span>'+f.pos+'°</span><span>travel '+f.travel+'ms</span><span>hold '+f.hold+'ms</span></div>';
  }
  el.innerHTML=h;
  if(activeIdx>=0){var r=document.getElementById('fr'+activeIdx);if(r)r.scrollIntoView({block:'nearest'});}
}
function setStepping(on){
  var bk=document.getElementById('bkBtn'),fw=document.getElementById('fwdBtn');
  if(bk)bk.disabled=!on;if(fw)fw.disabled=!on;
}
function ensurePaused(){if(!testMode){testMode=true;fetch('/testmode?v=1');updatePauseBtn();}}
function playBuild(){
  if(!parsedFrames.length)return;
  ensurePaused();buildPaused=false;setStepping(false);_buildPlaying=true;
  fetch('/testplay',{method:'POST',body:parsedFrames.map(function(f){return f.pos+', '+f.travel+', '+f.hold;}).join('\n')});
  setBuildStatus('Playing...');renderFrameList(0);
}
function pauseBuild(){
  buildPaused=!buildPaused;fetch('/testpause');
  setStepping(buildPaused);setBuildStatus(buildPaused?'Paused':'Resuming...');
}
function stopBuild(){
  buildPaused=false;looping=false;_buildPlaying=false;
  var loopIco='<svg xmlns="http://www.w3.org/2000/svg" width="11" height="11" fill="currentColor" viewBox="0 0 256 256" style="vertical-align:middle;margin-right:5px"><path d="M24,128A72.08,72.08,0,0,1,96,56H204.69L194.34,45.66a8,8,0,0,1,11.32-11.32l24,24a8,8,0,0,1,0,11.32l-24,24a8,8,0,0,1-11.32-11.32L204.69,72H96a56.06,56.06,0,0,0-56,56,8,8,0,0,1-16,0Zm200-8a8,8,0,0,0-8,8,56.06,56.06,0,0,1-56,56H51.31l10.35-10.34a8,8,0,0,0-11.32-11.32l-24,24a8,8,0,0,0,0,11.32l24,24a8,8,0,0,0,11.32-11.32L51.31,200H160a72.08,72.08,0,0,0,72-72A8,8,0,0,0,224,120Z"></path></svg>';
  var lb=document.getElementById('loopBtn');if(lb){lb.innerHTML=loopIco+'Loop: Off';lb.className='';}
  setStepping(false);fetch('/teststop');renderFrameList(-1);setBuildStatus('Stopped');
}
function toggleLoop(){
  looping=!looping;fetch('/testloop?v='+(looping?'1':'0'));
  var b=document.getElementById('loopBtn');
  var loopIco='<svg xmlns="http://www.w3.org/2000/svg" width="11" height="11" fill="currentColor" viewBox="0 0 256 256" style="vertical-align:middle;margin-right:5px"><path d="M24,128A72.08,72.08,0,0,1,96,56H204.69L194.34,45.66a8,8,0,0,1,11.32-11.32l24,24a8,8,0,0,1,0,11.32l-24,24a8,8,0,0,1-11.32-11.32L204.69,72H96a56.06,56.06,0,0,0-56,56,8,8,0,0,1-16,0Zm200-8a8,8,0,0,0-8,8,56.06,56.06,0,0,1-56,56H51.31l10.35-10.34a8,8,0,0,0-11.32-11.32l-24,24a8,8,0,0,0,0,11.32l24,24a8,8,0,0,0,11.32-11.32L51.31,200H160a72.08,72.08,0,0,0,72-72A8,8,0,0,0,224,120Z"></path></svg>';
  if(b){b.innerHTML=loopIco+'Loop: '+(looping?'On':'Off');b.className=looping?'on-green':'';}
}
function step(d){fetch('/teststep?d='+d);}
function buildPreviewJson(){
  var frames=parsedFrames.length?parsedFrames:parseKfText();if(!frames.length)return'';
  var nameEl=document.getElementById('animName');
  var name=nameEl?nameEl.value.trim()||'my_animation':'my_animation';
  var zones=['close','near','far'].filter(function(z){var el=document.getElementById('az_'+z);return el&&el.checked;});
  var kfLines=frames.map(function(f){return'    ['+f.pos+', '+f.travel+', '+f.hold+']';}).join(',\n');
  return'{\n  "name": "'+name+'",\n  "zones": '+JSON.stringify(zones)+',\n  "keyframes": [\n'+kfLines+'\n  ]\n}';
}
function updatePreview(){var el=document.getElementById('jsonPreview');if(el)el.value=buildPreviewJson();}
function addAnimation(){
  var name=document.getElementById('animName').value.trim();
  if(!name){setMsg('Name required','err');return;}
  var zones=['close','near','far'].filter(function(z){return document.getElementById('az_'+z).checked;});
  if(!zones.length){setMsg('Select at least one zone','err');return;}
  var keyframes=parsedFrames.map(function(f){return[f.pos,f.travel,f.hold];});
  if(!keyframes.length){setMsg('No valid keyframes','err');return;}
  var txt=document.getElementById('editor').value;
  var data;try{data=JSON.parse(txt);}catch(e){setMsg('Fix JSON errors first','err');return;}
  data.animations=data.animations.filter(function(a){return a.name!==name;});
  data.animations.push({name:name,zones:zones,keyframes:keyframes});
  document.getElementById('editor').value=formatAnimJson(data);
  currentAnims=data.animations;renderCards();
  setMsg('"'+name+'" added — hit Save & Reload to persist','ok');
  var am=document.getElementById('addMsg');
  if(am){
    am.textContent='"'+name+'" added';am.className='msg ok';
    setTimeout(function(){am.textContent='';am.className='msg';},3000);
  }
}
function formatAnimJson(data){
  var out='{\n  "idle_animation": '+JSON.stringify(data.idle_animation||data.home||'home')+',\n  "animations": [\n';
  (data.animations||[]).forEach(function(a,i){
    out+='    {\n      "name": '+JSON.stringify(a.name)+',\n      "zones": '+JSON.stringify(a.zones)+',\n      "keyframes": [\n';
    a.keyframes.forEach(function(kf,ki){out+='        '+JSON.stringify(kf)+(ki<a.keyframes.length-1?',':'')+'\n';});
    out+='      ]\n    }'+(i<(data.animations||[]).length-1?',':'')+'\n';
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
function setBuildStatus(t){var el=document.getElementById('buildStatus');if(el)el.textContent=t;}
function setMsg(txt,type){var el=document.getElementById('pageMsg');if(el){el.textContent=txt;el.className='msg '+(type||'');}}
function initAnimations(done){
  var sw=document.getElementById('servoWidget');
  if(sw){
    _servoMin=parseInt(sw.getAttribute('data-servo-min'))||0;
    var mx=parseInt(sw.getAttribute('data-servo-max'));
    _servoMax=isNaN(mx)?180:mx;
    servoWidgetUpdateLimits(_servoMin,_servoMax);
  }
  restoreFormState();liveParseKf();loadFromDevice(done);
}

// ── Servo drag widget ───────────────────────────────────────
var _servoMin=0,_servoMax=180;
function servoAngleInput(v){
  var deg=Math.max(_servoMin,Math.min(_servoMax,parseInt(v)||0));
  servoWidgetSetAngle(deg);
  ensurePaused();fetch('/testpos?v='+deg);
}
function servoWidgetUpdateLimits(minDeg,maxDeg){
  function arcPt(deg){var r=(180-deg)*Math.PI/180;return[(100+80*Math.cos(r)).toFixed(1),(100-80*Math.sin(r)).toFixed(1)];}
  var pm=document.getElementById('servoRestrictMin');
  var px=document.getElementById('servoRestrictMax');
  if(pm){
    if(minDeg>0&&minDeg<180){var pn=arcPt(minDeg);pm.setAttribute('d','M 100 100 L 20 100 A 80 80 0 0 1 '+pn[0]+' '+pn[1]+' Z');}
    else pm.setAttribute('d','');
  }
  if(px){
    if(maxDeg<180&&maxDeg>0){var pp=arcPt(maxDeg);px.setAttribute('d','M 100 100 L '+pp[0]+' '+pp[1]+' A 80 80 0 0 1 180 100 Z');}
    else px.setAttribute('d','');
  }
}
var _servoDrag=false,_servoSent=0;
function _svgDeg(clientX,clientY){
  var svg=document.getElementById('servoSvg');
  if(!svg)return(_servoMin+_servoMax)/2|0;
  var r=svg.getBoundingClientRect();
  var sx=(clientX-r.left)/r.width*200;
  var sy=(clientY-r.top)/r.height*115;
  var dx=sx-100,dy=100-sy;
  if(dy<=0)return dx<=0?_servoMin:_servoMax;
  var deg=Math.round(180-Math.atan2(dy,dx)*180/Math.PI);
  return Math.max(_servoMin,Math.min(_servoMax,deg));
}
function _servoArmXY(deg){
  var rad=(180-deg)*Math.PI/180;
  return{x:(100+75*Math.cos(rad)).toFixed(1),y:(100-75*Math.sin(rad)).toFixed(1)};
}
function servoWidgetSetAngle(deg){
  var p=_servoArmXY(deg);
  var arm=document.getElementById('servoArm');
  var hdl=document.getElementById('servoHandle');
  var lbl=document.getElementById('servoAngleLbl');
  if(arm){arm.setAttribute('x2',p.x);arm.setAttribute('y2',p.y);}
  if(hdl){hdl.setAttribute('cx',p.x);hdl.setAttribute('cy',p.y);}
  if(lbl)lbl.value=deg;
}
function servoWidgetDown(e){
  e.preventDefault();_servoDrag=true;
  var c=e.touches?e.touches[0]:e;
  var deg=_svgDeg(c.clientX,c.clientY);
  servoWidgetSetAngle(deg);
  ensurePaused();fetch('/testpos?v='+deg);_servoSent=Date.now();
}
document.addEventListener('mousemove',function(e){
  if(!_servoDrag)return;
  var deg=_svgDeg(e.clientX,e.clientY);
  servoWidgetSetAngle(deg);
  var now=Date.now();if(now-_servoSent<50)return;
  _servoSent=now;fetch('/testpos?v='+deg);
});
document.addEventListener('touchmove',function(e){
  if(!_servoDrag)return;
  e.preventDefault();
  var c=e.touches[0];
  var deg=_svgDeg(c.clientX,c.clientY);
  servoWidgetSetAngle(deg);
  var now=Date.now();if(now-_servoSent<50)return;
  _servoSent=now;fetch('/testpos?v='+deg);
},{passive:false});
document.addEventListener('mouseup',function(){_servoDrag=false;});
document.addEventListener('touchend',function(){_servoDrag=false;});
// Init shared systems
wsConnect();
)js";

// Nav bar HTML (shared, embedded in both pages)
static const char HTML_NAV[] PROGMEM = R"nav(
<nav>
  <span class="brand">TEL</span>
  <div class="nav-links">
    <a href="/">Dashboard</a>
    <a href="/animations">Animations</a>
  </div>
  <div class="nav-right">
    <button id="navPauseBtn" onclick="togglePause()" title="Pause or resume the presence detection state machine — servo finishes its current animation first"><svg xmlns="http://www.w3.org/2000/svg" width="11" height="11" fill="currentColor" viewBox="0 0 256 256" style="vertical-align:middle;margin-right:5px"><path d="M200,32H160a16,16,0,0,0-16,16V208a16,16,0,0,0,16,16h40a16,16,0,0,0,16-16V48A16,16,0,0,0,200,32Zm0,176H160V48h40ZM96,32H56A16,16,0,0,0,40,48V208a16,16,0,0,0,16,16H96a16,16,0,0,0,16-16V48A16,16,0,0,0,96,32Zm0,176H56V48H96Z"></path></svg>Pause Tracking System</button>
    <button id="navMuteBtn" onclick="toggleMute()" title="Stop the servo from physically moving — animations still run internally so state is preserved">Disable Servo</button>
    <span id="wsDot" title="WebSocket connection status">●</span>
  </div>
</nav>
)nav";

// Log panel HTML (shared)
static const char HTML_LOG[] PROGMEM = R"log(
<div id="logPanel">
  <div id="logBar" onclick="toggleLog()">
    <span id="logIcon">▶</span>
    <span id="logLabel">Log</span>
    <span id="logCount"></span>
    <button id="logScroll" onclick="toggleAutoScroll(event)" class="active" title="Auto-scroll on — click to pause">↓</button>
    <button id="logClear" onclick="clearLog(event)">Clear</button>
  </div>
  <div id="logBody"></div>
</div>
)log";


// ============================================================
// DASHBOARD PAGE
// ============================================================

static const char PAGE_HTML[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>The Egoist Lover</title>
<style>%CSS_SHARED%</style>
</head>
<body>
%HTML_NAV%
<div id="main" class="visible" style="max-width:580px">
<style>
.sr{display:flex;align-items:baseline; justify-content: space-between; margin-bottom:10px}
.sr:last-child{margin-bottom:0}
.sl{width:110px;font-size:10px;letter-spacing:1px;text-transform:uppercase;color:#444;flex-shrink:0}
.sv{font-size:18px;color:#eee}
.row{display:flex;align-items:center;margin-bottom:8px}
.row:last-child{margin-bottom:0}
label{width:190px;color:#777;flex-shrink:0}
input[type=number]{background:#000;border:1px solid #444;color:#eee;padding:4px 6px;width:80px;font-family:monospace;font-size:12px;border-radius:2px}
.hint-row{color:#444;font-size:11px;margin-left:8px}
#applyBtn{width:100%;padding:10px;margin-top:4px}
</style>
%DASHBOARD_CONTENT%
</div>
%HTML_LOG%
<script>%JS_SHARED%</script>
<script>initDashboard();</script>
</body>
</html>
)rawhtml";

// Dashboard page content (the #main innerHTML, also used when router swaps in this page)
static const char DASHBOARD_CONTENT[] PROGMEM = R"content(
<div class="card">
<h2>Status <span class="info-wrap"><button class="info-btn" onclick="tipToggle(this)">ⓘ</button><span class="info-tip">Live view of the system. State shows the current phase — Idle means waiting for someone, Zone Check is confirming their distance, Animating means a servo animation is playing, Cooldown is the pause afterwards. Presence and Zone show what the sensor currently sees. Countdown shows seconds remaining in cooldown or retrigger.</span></span></h2>
<div class="sr"><span class="sl">State</span>    <span class="sv" id="dState">—</span></div>
<div class="sr"><span class="sl">Presence</span> <span class="sv" id="dPres">—</span></div>
<div class="sr"><span class="sl">Zone</span>     <span class="sv" id="dZone">—</span></div>
<div class="sr"><span class="sl">Animation</span><span class="sv" id="dAnim">—</span></div>
<div class="sr"><span class="sl">Countdown</span><span class="sv" id="dCd">—</span></div>
</div>

<div class="card">
<h2>Zone Boundaries (cm) <span class="info-wrap"><button class="info-btn" onclick="tipToggle(this)">ⓘ</button><span class="info-tip">Divides the sensor's range into three zones based on distance. When someone is detected, the system plays a random animation assigned to that zone. Close is nearest, Far is furthest — anyone beyond Far max is ignored entirely. Values are in centimetres.</span></span></h2>
<div class="row"><label>Close max</label><input type="number" id="ZONE_CLOSE_MAX" value="%ZONE_CLOSE_MAX%"><span class="hint-row">0 – x cm</span></div>
<div class="row"><label>Near max</label> <input type="number" id="ZONE_NEAR_MAX"  value="%ZONE_NEAR_MAX%"> <span class="hint-row">x – y cm</span></div>
<div class="row"><label>Far max</label>  <input type="number" id="ZONE_FAR_MAX"   value="%ZONE_FAR_MAX%">  <span class="hint-row">y – z cm (beyond = no trigger)</span></div>
</div>

<div class="card">
<h2>Cooldowns (ms) <span class="info-wrap"><button class="info-btn" onclick="tipToggle(this)">ⓘ</button><span class="info-tip">Controls how long the system waits after an animation before it can trigger again. Each zone has its own cooldown. Retrigger delay is how long to wait before re-animating if the person is still present. Zone check timeout is how long to wait for a valid distance reading — if it times out, the home animation plays instead. Values are in milliseconds.</span></span></h2>
<div class="row"><label>Close cooldown</label>     <input type="number" id="COOLDOWN_CLOSE_MS"     value="%COOLDOWN_CLOSE_MS%"     oninput="updateCooldownRanges()"><span id="COOLDOWN_CLOSE_MS_range"     class="hint-row"></span></div>
<div class="row"><label>Near cooldown</label>      <input type="number" id="COOLDOWN_NEAR_MS"      value="%COOLDOWN_NEAR_MS%"      oninput="updateCooldownRanges()"><span id="COOLDOWN_NEAR_MS_range"      class="hint-row"></span></div>
<div class="row"><label>Far cooldown</label>       <input type="number" id="COOLDOWN_FAR_MS"       value="%COOLDOWN_FAR_MS%"       oninput="updateCooldownRanges()"><span id="COOLDOWN_FAR_MS_range"       class="hint-row"></span></div>
<div class="row"><label>Retrigger delay</label>    <input type="number" id="RETRIGGER_DELAY_MS"    value="%RETRIGGER_DELAY_MS%"    oninput="updateCooldownRanges()"><span id="RETRIGGER_DELAY_MS_range"    class="hint-row"></span></div>
<div class="row"><label>Zone check timeout</label> <input type="number" id="ZONE_CHECK_TIMEOUT_MS" value="%ZONE_CHECK_TIMEOUT_MS%"></div>
<div class="row"><label>Variance</label>           <input type="number" id="COOLDOWN_VARIANCE"     value="%COOLDOWN_VARIANCE%" min="0" max="50" oninput="updateCooldownRanges()"><span class="hint-row">% ±</span></div>
</div>

<div class="card">
<h2>Sensor Parameters <span class="info-wrap"><button class="info-btn" onclick="tipToggle(this)">ⓘ</button><span class="info-tip">Settings sent directly to the mmWave radar sensor. Min gate creates a blind spot close to the sensor — targets nearer than this are ignored. Max gate sets how far the sensor looks for presence (each gate is roughly 20 cm). Absence delay controls how quickly the sensor reports someone has left — higher values prevent false "gone" readings when someone briefly moves out of range.</span></span></h2>
<div class="row"><label>Min gate</label>          <input type="number" id="SEN_MIN" value="%SEN_MIN%"><span class="hint-row">blind spot (gates)</span></div>
<div class="row"><label>Max gate</label>          <input type="number" id="SEN_MAX" value="%SEN_MAX%"><span class="hint-row">max range (gates)</span></div>
<div class="row"><label>Absence delay (s)</label> <input type="number" id="SEN_ABS" value="%SEN_ABS%"><span class="hint-row">s before presence flips OFF</span></div>
</div>

<div class="card">
<h2>Servo Limits <span class="info-wrap"><button class="info-btn" onclick="tipToggle(this)">ⓘ</button><span class="info-tip">Hard clamp on all servo movement. Every keyframe position, manual drag, and home animation is clamped to this range — the servo will never move outside it. Useful when the sculpture's mechanics can't physically reach 0° or 180°.</span></span></h2>
<div class="row"><label>Min angle</label><input type="number" id="SERVO_MIN" value="%SERVO_MIN%"><span class="hint-row">° minimum position</span></div>
<div class="row"><label>Max angle</label><input type="number" id="SERVO_MAX" value="%SERVO_MAX%"><span class="hint-row">° maximum position</span></div>
</div>

<button id="applyBtn" onclick="applySettings()">Apply Settings</button><span id="applyMsg" class="msg" style="margin-left:10px"></span>

<div class="card" style="margin-top:12px">
<h2>WiFi Networks <span class="info-wrap"><button class="info-btn" onclick="tipToggle(this)">ⓘ</button><span class="info-tip">The networks the Arduino tries to connect to at startup. It works through the list in order until one succeeds. Add your network name and password here. Removing a network stops it being tried on the next reboot. Changes take effect after restarting the Arduino.</span></span></h2>
<div id="wifiList"><span style="color:#333;font-size:11px">loading...</span></div>
<div class="row" style="margin-top:10px">
  <input type="text"     id="wSSID" placeholder="Network name" style="flex:1">
  <input type="password" id="wPass" placeholder="Password (blank if open)" style="flex:1;margin-left:6px">
</div>
<div class="btns"><button onclick="addWifi()">+ Add Network</button></div>
<p class="hint" style="margin-top:8px">Arduino tries each network in order at boot. Takes effect on reboot.</p>
</div>
)content";


// ============================================================
// TEST PAGE — redirects to /animations
// ============================================================

static const char PAGE_TEST[] PROGMEM = "<meta http-equiv='refresh' content='0;url=/animations'>";


// ============================================================
// ANIMATIONS PAGE
// ============================================================

static const char PAGE_ANIMATIONS[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>The Egoist Lover — Animations</title>
<style>%CSS_SHARED%</style>
</head>
<body>
%HTML_NAV%
<div id="main" class="visible">
<style>
#kfInput{height:110px}
#jsonPreview{height:100px;color:#0a0}
#editor{height:260px;color:#0f0}
.row{display:flex;align-items:center;gap:8px;margin-bottom:8px}
.lbl{width:55px;color:#555;font-size:11px;flex-shrink:0}
input[type=text]{flex:1;min-width:0}
.zcheck{display:flex;gap:14px;margin-bottom:8px}
.zcheck label{color:#666;font-size:12px;display:flex;align-items:center;gap:5px;cursor:pointer}
.acard{background:#111;border:1px solid #222;padding:9px 12px;margin-bottom:5px;border-radius:2px;display:flex;justify-content:space-between;align-items:center;gap:8px;position:relative;overflow:hidden}
.acard:last-child{margin-bottom:0}
.acard-bar{position:absolute;bottom:0;left:0;height:2px;width:0%;background:#4a8;border-radius:0 0 2px 2px}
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
.frame.error{background:#1a0a0a;border-color:#4a2a2a;color:#a44}
.fn{width:24px;flex-shrink:0}
.frame.active .fn{color:#0f0}
#buildStatus{color:#555;font-size:11px;margin-top:8px}
#servoWidget{margin-bottom:12px;user-select:none}
#servoSvg{width:100%;max-width:280px;display:block;margin:0 auto;cursor:crosshair;touch-action:none}
#servoAngleLbl{display:block;width:60px;margin:4px auto 0;text-align:center;color:#4a8;font-size:12px;font-family:monospace;background:#000;border:1px solid #2a4a2a;border-radius:2px;padding:2px 4px}
</style>
%ANIMATIONS_CONTENT%
</div>
%HTML_LOG%
<script>%JS_SHARED%</script>
<script>initAnimations();</script>
</body>
</html>
)rawhtml";

// Animations page content (the #main innerHTML)
static const char ANIMATIONS_CONTENT[] PROGMEM = R"content(
<div class="card">
<h2>Animation Library <span class="info-wrap"><button class="info-btn" onclick="tipToggle(this)">ⓘ</button><span class="info-tip">All animations saved on the device. Each card shows the animation name and which zones it plays in — Close, Near, or Far. The play button previews the animation on the servo in real time (pauses presence detection first). Animations are picked randomly from the matching zone each time someone is detected.</span></span></h2>
<div id="animCards"><p class="hint">Loading...</p></div>
</div>

<div class="card" id="buildAnimationCard">
<h2>Build Animation <span class="info-wrap"><button class="info-btn" onclick="tipToggle(this)">ⓘ</button><span class="info-tip">Create a new animation. Give it a name, choose which zones it should play in, then write keyframes — one per line. Each keyframe has three numbers: servo position in degrees (0–180), time in milliseconds to move there, time in milliseconds to hold that position. Play sends it to the servo. Add to Library saves it. At least one zone must be selected — except for a home/idle animation, which should have no zones so it only plays on timeout and never competes with zone animations.</span></span></h2>
<div class="row"><span class="lbl">Name</span><input type="text" id="animName" placeholder="my_animation" oninput="onFormChange();updatePreview()"></div>
<div class="zcheck">
  <label><input type="checkbox" id="az_close" onchange="onFormChange();updatePreview()"> close</label>
  <label><input type="checkbox" id="az_near" checked onchange="onFormChange();updatePreview()"> near</label>
  <label><input type="checkbox" id="az_far" onchange="onFormChange();updatePreview()"> far</label>
</div>
<div id="servoWidget" data-servo-min="%SERVO_MIN%" data-servo-max="%SERVO_MAX%">
<svg id="servoSvg" viewBox="0 0 200 115" onmousedown="servoWidgetDown(event)" ontouchstart="servoWidgetDown(event)">
  <path d="M 20 100 A 80 80 0 0 1 180 100" stroke="#2a2a2a" stroke-width="1.5" fill="none"/>
  <path id="servoRestrictMin" fill="rgba(255,120,40,0.18)" stroke="rgba(255,120,40,0.4)" stroke-width="0.5"/>
  <path id="servoRestrictMax" fill="rgba(255,120,40,0.18)" stroke="rgba(255,120,40,0.4)" stroke-width="0.5"/>
  <line x1="20" y1="100" x2="12" y2="100" stroke="#2a2a2a" stroke-width="1"/>
  <line x1="43.4" y1="43.4" x2="38" y2="38" stroke="#2a2a2a" stroke-width="1"/>
  <line x1="100" y1="20" x2="100" y2="12" stroke="#2a2a2a" stroke-width="1"/>
  <line x1="156.6" y1="43.4" x2="162" y2="38" stroke="#2a2a2a" stroke-width="1"/>
  <line x1="180" y1="100" x2="188" y2="100" stroke="#2a2a2a" stroke-width="1"/>
  <text x="4" y="110" fill="#333" font-size="8" font-family="monospace">0°</text>
  <text x="86" y="9" fill="#333" font-size="8" font-family="monospace">90°</text>
  <text x="172" y="110" fill="#333" font-size="8" font-family="monospace">180°</text>
  <line id="servoArm" x1="100" y1="100" x2="100" y2="25" stroke="#4a8" stroke-width="2" stroke-linecap="round"/>
  <circle id="servoHandle" cx="100" cy="25" r="7" fill="#111" stroke="#4a8" stroke-width="1.5"/>
  <circle cx="100" cy="100" r="3" fill="#4a8"/>
</svg>
<input type="number" id="servoAngleLbl" value="90" min="0" max="180" onchange="servoAngleInput(this.value)">
</div>
<textarea id="kfInput" placeholder="90, 0, 200&#10;60, 150, 300&#10;90, 150, 400" oninput="onFormChange();liveParseKf()" spellcheck="false"></textarea>
<p class="hint">One keyframe per line — position°, travel_ms, hold_ms &nbsp;·&nbsp; travel=0 snaps instantly</p>
<div class="btns">
  <button id="playBuildBtn" onclick="playBuild()" disabled><svg xmlns="http://www.w3.org/2000/svg" width="11" height="11" fill="currentColor" viewBox="0 0 256 256" style="vertical-align:middle;margin-right:5px"><path d="M232.4,114.49,88.32,26.35a16,16,0,0,0-16.2-.3A15.86,15.86,0,0,0,64,39.87V216.13A15.94,15.94,0,0,0,80,232a16.07,16.07,0,0,0,8.36-2.35L232.4,141.51a15.81,15.81,0,0,0,0-27ZM80,215.94V40l143.83,88Z"></path></svg>Play</button>
  <button onclick="pauseBuild()"><svg xmlns="http://www.w3.org/2000/svg" width="11" height="11" fill="currentColor" viewBox="0 0 256 256" style="vertical-align:middle;margin-right:5px"><path d="M200,32H160a16,16,0,0,0-16,16V208a16,16,0,0,0,16,16h40a16,16,0,0,0,16-16V48A16,16,0,0,0,200,32Zm0,176H160V48h40ZM96,32H56A16,16,0,0,0,40,48V208a16,16,0,0,0,16,16H96a16,16,0,0,0,16-16V48A16,16,0,0,0,96,32Zm0,176H56V48H96Z"></path></svg>Pause</button>
  <button onclick="stopBuild()"><svg xmlns="http://www.w3.org/2000/svg" width="11" height="11" fill="currentColor" viewBox="0 0 256 256" style="vertical-align:middle;margin-right:5px"><path d="M200,40H56A16,16,0,0,0,40,56V200a16,16,0,0,0,16,16H200a16,16,0,0,0,16-16V56A16,16,0,0,0,200,40Zm0,160H56V56H200V200Z"></path></svg>Stop</button>
  <button id="loopBtn" onclick="toggleLoop()"><svg xmlns="http://www.w3.org/2000/svg" width="11" height="11" fill="currentColor" viewBox="0 0 256 256" style="vertical-align:middle;margin-right:5px"><path d="M24,128A72.08,72.08,0,0,1,96,56H204.69L194.34,45.66a8,8,0,0,1,11.32-11.32l24,24a8,8,0,0,1,0,11.32l-24,24a8,8,0,0,1-11.32-11.32L204.69,72H96a56.06,56.06,0,0,0-56,56,8,8,0,0,1-16,0Zm200-8a8,8,0,0,0-8,8,56.06,56.06,0,0,1-56,56H51.31l10.35-10.34a8,8,0,0,0-11.32-11.32l-24,24a8,8,0,0,0,0,11.32l24,24a8,8,0,0,0,11.32-11.32L51.31,200H160a72.08,72.08,0,0,0,72-72A8,8,0,0,0,224,120Z"></path></svg>Loop: Off</button>
</div>
<div class="btns">
  <button id="bkBtn" onclick="step(-1)" disabled><svg xmlns="http://www.w3.org/2000/svg" width="11" height="11" fill="currentColor" viewBox="0 0 256 256" style="vertical-align:middle;margin-right:5px"><path d="M199.81,34a16,16,0,0,0-16.24.43L64,109.23V40a8,8,0,0,0-16,0V216a8,8,0,0,0,16,0V146.77l119.57,74.78A15.95,15.95,0,0,0,208,208.12V47.88A15.86,15.86,0,0,0,199.81,34ZM192,208,64.16,128,192,48.07Z"></path></svg>Back</button>
  <button id="fwdBtn" onclick="step(1)" disabled><svg xmlns="http://www.w3.org/2000/svg" width="11" height="11" fill="currentColor" viewBox="0 0 256 256" style="vertical-align:middle;margin-right:5px"><path d="M200,32a8,8,0,0,0-8,8v69.23L72.43,34.45A15.95,15.95,0,0,0,48,47.88V208.12a16,16,0,0,0,24.43,13.43L192,146.77V216a8,8,0,0,0,16,0V40A8,8,0,0,0,200,32ZM64,207.93V48.05l127.84,80Z"></path></svg>Fwd</button>
  <span style="color:#333;font-size:11px;padding-top:6px">pause first to step</span>
</div>
<div id="frameList" style="margin-top:10px"><p class="hint">Parse to preview frames here.</p></div>
<div id="buildStatus">—</div>
<h2 style="margin-top:14px">JSON Preview</h2>
<textarea id="jsonPreview" readonly spellcheck="false"></textarea>
<div class="btns">
  <button id="addAnimBtn" onclick="addAnimation()" disabled>+ Add to Library</button>
  <span id="addMsg" class="msg"></span>
</div>
</div>

<div class="card">
<h2>JSON Editor <span class="info-wrap"><button class="info-btn" onclick="tipToggle(this)">ⓘ</button><span class="info-tip">The raw animation data stored on the device, in JSON format. You can edit it directly here for bulk changes — renaming animations, adjusting keyframes, or changing zone assignments. Save &amp; Reload writes your changes to the device and reloads all animations immediately. Revert discards changes and loads the last saved version.</span></span></h2>
<textarea id="editor" spellcheck="false"></textarea>
<p class="hint">Direct edit — or use Add to Library above and Save here.</p>
<div class="btns">
  <button onclick="saveAnimations()">Save &amp; Reload</button>
  <button onclick="loadFromDevice()">Revert</button>
  <span id="pageMsg" class="msg"></span>
</div>
</div>
)content";


// ============================================================
// STARTUP LOG
// ============================================================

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
  int32_t rMin = mmwave.readParamValue(MmWave::PARAM_MIN_GATE);
  int32_t rMax = mmwave.readParamValue(MmWave::PARAM_MAX_GATE);
  int32_t rAbs = mmwave.readParamValue(MmWave::PARAM_ABSENCE_DELAY);
  _logLine("Min gate:             " + String(SEN_MIN_GATE) + " (sensor: " + (rMin < 0 ? "?" : String(rMin)) + ")");
  _logLine("Max gate:             " + String(SEN_MAX_GATE) + " (sensor: " + (rMax < 0 ? "?" : String(rMax)) + ")");
  _logLine("Absence delay:        " + String(SEN_ABS_DELAY) + " s (sensor: " + (rAbs < 0 ? "?" : String(rAbs)) + " s)");
  _logLine("Servo min angle:      " + String(SERVO_MIN_ANGLE) + "°");
  _logLine("Servo max angle:      " + String(SERVO_MAX_ANGLE) + "°");
  _logLine("Cooldown variance:    " + String(COOLDOWN_VARIANCE) + "%");
  _logLine("------------------------");
}


// ============================================================
// EEPROM PERSISTENCE
// ============================================================

#define SETTINGS_MAGIC 0x48415435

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
  int senMinGate;
  int senMaxGate;
  int senAbsDelay;
  int servoMinAngle;
  int servoMaxAngle;
  int cooldownVariance;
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
  s.senMinGate         = SEN_MIN_GATE;
  s.senMaxGate         = SEN_MAX_GATE;
  s.senAbsDelay        = SEN_ABS_DELAY;
  s.servoMinAngle      = SERVO_MIN_ANGLE;
  s.servoMaxAngle      = SERVO_MAX_ANGLE;
  s.cooldownVariance   = COOLDOWN_VARIANCE;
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
  SEN_MIN_GATE          = s.senMinGate;
  SEN_MAX_GATE          = s.senMaxGate;
  SEN_ABS_DELAY         = s.senAbsDelay;
  SERVO_MIN_ANGLE       = s.servoMinAngle;
  SERVO_MAX_ANGLE       = s.servoMaxAngle;
  COOLDOWN_VARIANCE     = s.cooldownVariance;
  _logLine("[EEPROM] Settings restored from flash");
}


// ============================================================
// INTERNAL STATE
// ============================================================

static WebServer         _httpServer(80);
static WebSocketsServer  _wsServer(81);

#define TEST_MAX_KEYFRAMES 32
static Keyframe  _testKeyframes[TEST_MAX_KEYFRAMES];
static Animation _testAnimation;
static bool      _testModeActive     = false;
static bool      _testPaused         = false;
static bool      _testLooping        = false;
static bool      _testRunning        = false;
static int       _lastBroadcastFrame = -2;


// ============================================================
// PUBLIC API
// ============================================================

void wsBroadcast(const char* msg) {
  _wsServer.broadcastTXT(msg);
}

void wsBroadcast(String msg) {
  _wsServer.broadcastTXT(msg);
}

void wsUpdateState(const char* stateName, const char* zone, const char* anim,
                   bool presence, int distCm, int cdTotal) {
  String j = "{\"t\":\"s\",\"state\":\"";
  j += stateName; j += "\",\"zone\":\""; j += zone;
  j += "\",\"anim\":\""; j += anim;
  j += "\",\"pres\":"; j += presence ? "1" : "0";
  j += ",\"dist\":"; j += distCm;
  j += ",\"cd_total\":"; j += cdTotal; j += "}";
  _wsServer.broadcastTXT(j);
}

void wsHeartbeat(bool presence, int distCm) {
  String j = "{\"t\":\"h\",\"pres\":";
  j += presence ? "1" : "0";
  j += ",\"dist\":"; j += distCm; j += "}";
  _wsServer.broadcastTXT(j);
}

void wsDiag() {
  String msg = "[DIAG] heap: " + String(ESP.getFreeHeap()) + " free"
             + " | min: "     + String(ESP.getMinFreeHeap())
             + " | RSSI: "    + String(WiFi.RSSI())         + " dBm"
             + " | clients: " + String(_wsServer.connectedClients());
  wsBroadcast(msg);
}

bool isTestModeActive() { return _testModeActive; }

static void _wsTestFrameUpdate(int frame) {
  String j = "{\"t\":\"tf\",\"f\":"; j += frame; j += "}";
  _wsServer.broadcastTXT(j);
}

void tickTestMode() {
  if (!_testModeActive || _testPaused) return;
  tickAnimation();
  int f = isAnimationComplete() ? -1 : getActiveKeyframe();
  if (f != _lastBroadcastFrame) { _lastBroadcastFrame = f; _wsTestFrameUpdate(f); }
  if (isAnimationComplete()) {
    if (_testLooping && _testRunning) { startAnimation(&_testAnimation); _lastBroadcastFrame = -2; }
    else { _testRunning = false; }
  }
}


// ============================================================
// PAGE BUILDER
// ============================================================
// Assembles a full page from shared parts + page-specific content.
// Substitutes %CSS_SHARED%, %HTML_NAV%, %HTML_LOG%, %JS_SHARED%,
// and content placeholders, then injects live values.

static String _assemblePage(const char* pageTemplate, const char* contentTemplate) {
  String page = FPSTR(pageTemplate);

  // Inject shared fragments
  page.replace("%CSS_SHARED%",        FPSTR(CSS_SHARED));
  page.replace("%HTML_NAV%",          FPSTR(HTML_NAV));
  page.replace("%HTML_LOG%",          FPSTR(HTML_LOG));
  page.replace("%JS_SHARED%",         FPSTR(JS_SHARED));
  page.replace("%DASHBOARD_CONTENT%",  contentTemplate ? String(FPSTR(contentTemplate)) : String(""));
  page.replace("%ANIMATIONS_CONTENT%", contentTemplate ? String(FPSTR(contentTemplate)) : String(""));

  // Inject live settings values
  page.replace("%ZONE_CLOSE_MAX%",        String(ZONE_CLOSE_MAX));
  page.replace("%ZONE_NEAR_MAX%",         String(ZONE_NEAR_MAX));
  page.replace("%ZONE_FAR_MAX%",          String(ZONE_FAR_MAX));
  page.replace("%COOLDOWN_CLOSE_MS%",     String(COOLDOWN_CLOSE_MS));
  page.replace("%COOLDOWN_NEAR_MS%",      String(COOLDOWN_NEAR_MS));
  page.replace("%COOLDOWN_FAR_MS%",       String(COOLDOWN_FAR_MS));
  page.replace("%RETRIGGER_DELAY_MS%",    String(RETRIGGER_DELAY_MS));
  page.replace("%ZONE_CHECK_TIMEOUT_MS%", String(ZONE_CHECK_TIMEOUT_MS));
  page.replace("%SEN_MIN%",              String(SEN_MIN_GATE));
  page.replace("%SEN_MAX%",              String(SEN_MAX_GATE));
  page.replace("%SEN_ABS%",              String(SEN_ABS_DELAY));
  page.replace("%SERVO_MIN%",            String(SERVO_MIN_ANGLE));
  page.replace("%SERVO_MAX%",            String(SERVO_MAX_ANGLE));
  page.replace("%COOLDOWN_VARIANCE%",    String(COOLDOWN_VARIANCE));

  return page;
}


// ============================================================
// HTTP HANDLERS
// ============================================================

static void _handleRoot() {
  _httpServer.send(200, "text/html", _assemblePage(PAGE_HTML, DASHBOARD_CONTENT));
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
  if (_httpServer.hasArg("SEN_MIN")) { SEN_MIN_GATE  = _httpServer.arg("SEN_MIN").toInt(); mmwave.writeParam("min gate",      (uint32_t)SEN_MIN_GATE);  }
  if (_httpServer.hasArg("SEN_MAX")) { SEN_MAX_GATE  = _httpServer.arg("SEN_MAX").toInt(); mmwave.writeParam("max gate",      (uint32_t)SEN_MAX_GATE);  }
  if (_httpServer.hasArg("SEN_ABS")) { SEN_ABS_DELAY = _httpServer.arg("SEN_ABS").toInt(); mmwave.writeParam("absence delay", (uint32_t)SEN_ABS_DELAY); }
  if (_httpServer.hasArg("SERVO_MIN")) SERVO_MIN_ANGLE = constrain(_httpServer.arg("SERVO_MIN").toInt(), 0, 180);
  if (_httpServer.hasArg("SERVO_MAX")) SERVO_MAX_ANGLE = constrain(_httpServer.arg("SERVO_MAX").toInt(), 0, 180);
  if (_httpServer.hasArg("COOLDOWN_VARIANCE")) COOLDOWN_VARIANCE = constrain(_httpServer.arg("COOLDOWN_VARIANCE").toInt(), 0, 50);
  _saveSettings();
  _httpServer.send(200, "text/plain", "OK");
  wsBroadcast("[SETTINGS] Applied and saved to flash");
  wsBroadcast("[SETTINGS] Zones — close: " + String(ZONE_CLOSE_MAX) + " cm | near: " + String(ZONE_NEAR_MAX) + " cm | far: " + String(ZONE_FAR_MAX) + " cm");
  wsBroadcast("[SETTINGS] Cooldowns — close: " + String(COOLDOWN_CLOSE_MS) + " ms | near: " + String(COOLDOWN_NEAR_MS) + " ms | far: " + String(COOLDOWN_FAR_MS) + " ms | retrigger: " + String(RETRIGGER_DELAY_MS) + " ms | variance: " + String(COOLDOWN_VARIANCE) + "%");
  wsBroadcast("[SETTINGS] Servo — min: " + String(SERVO_MIN_ANGLE) + "° | max: " + String(SERVO_MAX_ANGLE) + "°");
  int32_t rMin = mmwave.readParamValue(MmWave::PARAM_MIN_GATE);
  int32_t rMax = mmwave.readParamValue(MmWave::PARAM_MAX_GATE);
  int32_t rAbs = mmwave.readParamValue(MmWave::PARAM_ABSENCE_DELAY);
  wsBroadcast("[SETTINGS] Sensor gates — min: " + String(SEN_MIN_GATE) + " (sensor: " + (rMin < 0 ? "?" : String(rMin)) + ")"
              + " | max: " + String(SEN_MAX_GATE) + " (sensor: " + (rMax < 0 ? "?" : String(rMax)) + ")"
              + " | absence: " + String(SEN_ABS_DELAY) + "s (sensor: " + (rAbs < 0 ? "?" : String(rAbs)) + "s)");
}

static void _handleMute() {
  if (_httpServer.hasArg("v")) {
    bool mute = _httpServer.arg("v") == "1";
    setServoMuted(mute);
    wsBroadcast(mute ? "[CMD] Servo muted" : "[CMD] Servo unmuted");
  }
  _httpServer.send(200, "text/plain", "OK");
}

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
  String resp = "["; bool first = true;
  for (JsonObject net : doc.as<JsonArray>()) {
    if (!first) resp += ",";
    resp += "\"" + String(net["s"].as<const char*>()) + "\"";
    first = false;
  }
  resp += "]";
  _httpServer.send(200, "application/json", resp);
}

static void _handleWifiAdd() {
  String ssid = _httpServer.arg("ssid"), pass = _httpServer.arg("pass");
  if (!ssid.length()) { _httpServer.send(400, "text/plain", "No SSID"); return; }
  JsonDocument doc; deserializeJson(doc, _loadWifiJson());
  JsonArray arr = doc.as<JsonArray>();
  bool found = false;
  for (JsonObject net : arr) {
    if (String(net["s"].as<const char*>()) == ssid) { net["p"] = pass; found = true; break; }
  }
  if (!found) { JsonObject n = arr.add<JsonObject>(); n["s"] = ssid; n["p"] = pass; }
  String out; serializeJson(doc, out);
  _saveWifiJson(out);
  wsBroadcast("[WIFI] Saved network: " + ssid);
  _httpServer.send(200, "text/plain", "OK");
}

static void _handleWifiDelete() {
  String ssid = _httpServer.arg("ssid");
  if (!ssid.length()) { _httpServer.send(400, "text/plain", "No SSID"); return; }
  JsonDocument src; deserializeJson(src, _loadWifiJson());
  JsonDocument dst; JsonArray newArr = dst.to<JsonArray>();
  for (JsonObject net : src.as<JsonArray>()) {
    if (String(net["s"].as<const char*>()) != ssid) {
      JsonObject c = newArr.add<JsonObject>(); c["s"] = net["s"]; c["p"] = net["p"];
    }
  }
  String out; serializeJson(dst, out);
  _saveWifiJson(out);
  wsBroadcast("[WIFI] Removed network: " + ssid);
  _httpServer.send(200, "text/plain", "OK");
}

static void _handleAnimationsPage() {
  _httpServer.send(200, "text/html", _assemblePage(PAGE_ANIMATIONS, ANIMATIONS_CONTENT));
}

static void _handleAnimationsJson() {
  Preferences prefs; prefs.begin(ANIM_NVS_NS, true);
  bool hasKey = prefs.isKey(ANIM_NVS_KEY);
  String json = hasKey ? prefs.getString(ANIM_NVS_KEY, "") : "";
  prefs.end();
  if (!hasKey || json.length() == 0) { _httpServer.send(404, "text/plain", "No animations saved yet"); return; }
  _httpServer.send(200, "application/json", json);
}

static void _handleAnimationsSave() {
  String body = _httpServer.arg("plain");
  if (!body.length()) { _httpServer.send(400, "text/plain", "Empty body"); return; }
  JsonDocument probe;
  if (deserializeJson(probe, body) != DeserializationError::Ok) { _httpServer.send(400, "text/plain", "Invalid JSON"); return; }
  Preferences prefs; prefs.begin(ANIM_NVS_NS, false);
  prefs.putString(ANIM_NVS_KEY, body); prefs.end();
  _httpServer.send(200, "text/plain", "OK");
  loadAnimations(); buildDecks();
  wsBroadcast("[ANIM] Saved — " + String(animationCount) + " animations loaded");
}

static void _handleTestPage() {
  _httpServer.sendHeader("Location", "/animations", true);
  _httpServer.send(302, "text/plain", "");
}

static int _parseTestKeyframes(const String& body) {
  int count = 0, start = 0;
  while (start < (int)body.length() && count < TEST_MAX_KEYFRAMES) {
    int nl = body.indexOf('\n', start);
    String line = (nl == -1) ? body.substring(start) : body.substring(start, nl);
    line.trim(); start = (nl == -1) ? (int)body.length() : nl + 1;
    if (!line.length() || line.startsWith("//")) continue;
    int c1 = line.indexOf(','); if (c1 == -1) continue;
    int c2 = line.indexOf(',', c1 + 1); if (c2 == -1) continue;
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
    if (!_testModeActive) { _testPaused = false; stopAnimation(); }
    wsBroadcast(_testModeActive ? "[TEST] Test mode ON" : "[TEST] Test mode OFF");
  }
  _httpServer.send(200, "text/plain", "OK");
}

static void _handleTestPlay() {
  String body = _httpServer.arg("plain");
  int count = _parseTestKeyframes(body);
  if (!count) { _httpServer.send(400, "text/plain", "No valid keyframes"); return; }
  _testAnimation.keyframes     = _testKeyframes;
  _testAnimation.keyframeCount = count;
  strncpy(_testAnimation.name, "test", sizeof(_testAnimation.name));
  _testAnimation.zones = 0;
  _testPaused = false; _testRunning = true; _lastBroadcastFrame = -2;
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
  _testPaused = false; _testRunning = false; _lastBroadcastFrame = -2;
  stopAnimation(); _wsTestFrameUpdate(-1);
  wsBroadcast("[TEST] Stopped");
  _httpServer.send(200, "text/plain", "OK");
}

static void _handleTestLoop() {
  if (_httpServer.hasArg("v")) _testLooping = _httpServer.arg("v") == "1";
  _httpServer.send(200, "text/plain", "OK");
}

static void _handleTestPos() {
  if (_httpServer.hasArg("v")) {
    int angle = constrain(_httpServer.arg("v").toInt(), 0, 180);
    writePos(angle);
  }
  _httpServer.send(200, "text/plain", "OK");
}

static void _handleTestStep() {
  if (!_testPaused) { _httpServer.send(200, "text/plain", "OK"); return; }
  int d = _httpServer.hasArg("d") ? _httpServer.arg("d").toInt() : 0;
  stepToKeyframe(getActiveKeyframe() + d);
  int f = getActiveKeyframe();
  _lastBroadcastFrame = f; _wsTestFrameUpdate(f);
  _httpServer.send(200, "text/plain", "OK");
}

static void (*_wsOnClientConnect)() = nullptr;
static bool _pendingStateSync = false;
void wsSetConnectCallback(void (*cb)()) { _wsOnClientConnect = cb; }

static void _wsEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  if (type == WStype_CONNECTED) {
    if (_startupLog.length() > 0) _wsServer.sendTXT(num, _startupLog);
    _pendingStateSync = true; // deferred — unsafe to broadcastTXT from inside wsServer.loop()
  }
}


// ============================================================
// SETUP / LOOP
// ============================================================

void initWebServer() {
  EEPROM.begin(sizeof(_Settings));
  _loadSettings();

  WiFi.mode(WIFI_AP_STA);
  if (strlen(AP_PASSWORD) > 0) WiFi.softAP(AP_SSID, AP_PASSWORD);
  else                         WiFi.softAP(AP_SSID);
  Serial.print("[WIFI] AP: "); Serial.print(AP_SSID);
  Serial.print("  http://"); Serial.println(WiFi.softAPIP());

  // Seed default network on first boot
  {
    Preferences _chk; _chk.begin("hat", true);
    bool hasNets = _chk.isKey(WIFI_NVS_KEY); _chk.end();
    if (!hasNets) {
      _saveWifiJson("[{\"s\":\"Thirdfloor\",\"p\":\"$Tcjas631A\"}]");
      Serial.println("[WIFI] Seeded default network");
    }
  }

  // Try saved networks in order
  {
    JsonDocument wdoc; deserializeJson(wdoc, _loadWifiJson());
    bool connected = false;
    for (JsonObject net : wdoc.as<JsonArray>()) {
      const char* ssid = net["s"] | ""; const char* pass = net["p"] | "";
      if (!strlen(ssid)) continue;
      Serial.print("[WIFI] Trying: "); Serial.println(ssid);
      WiFi.begin(ssid, pass);
      int tries = 0;
      while (WiFi.status() != WL_CONNECTED && tries < 16) { delay(500); Serial.print("."); tries++; }
      Serial.println();
      if (WiFi.status() == WL_CONNECTED) {
        Serial.print("[WIFI] STA: http://"); Serial.println(WiFi.localIP());
        if (MDNS.begin("the-egoist-lover"))
          Serial.println("[WIFI] mDNS: http://the-egoist-lover.local");
        connected = true; break;
      }
      WiFi.disconnect(); delay(100);
    }
    if (!connected) Serial.println("[WIFI] AP only");
  }

  // OTA
  ArduinoOTA.setHostname("the-egoist-lover");
  ArduinoOTA.onStart([]() {
    wsBroadcast("[OTA] Starting: " + String(ArduinoOTA.getCommand() == U_FLASH ? "firmware" : "filesystem"));
  });
  ArduinoOTA.onEnd([]()   { wsBroadcast("[OTA] Complete — rebooting"); });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    static int last=-1; int pct=progress/(total/100);
    if(pct!=last&&pct%10==0){last=pct;wsBroadcast("[OTA] "+String(pct)+"%");}
  });
  ArduinoOTA.onError([](ota_error_t e) {
    const char* msg = (e==OTA_AUTH_ERROR)?"auth":(e==OTA_BEGIN_ERROR)?"begin":(e==OTA_CONNECT_ERROR)?"connect":(e==OTA_RECEIVE_ERROR)?"receive":"end";
    wsBroadcast(String("[OTA] Error: ") + msg);
  });
  ArduinoOTA.begin();
  Serial.println("[OTA] Ready");

  // HTTP routes
  _httpServer.on("/",                 _handleRoot);
  _httpServer.on("/settings",         _handleSettings);
  _httpServer.on("/mute",             _handleMute);
  _httpServer.on("/wifi/list",         _handleWifiList);
  _httpServer.on("/wifi/add",          _handleWifiAdd);
  _httpServer.on("/wifi/delete",       _handleWifiDelete);
  _httpServer.on("/animations",        _handleAnimationsPage);
  _httpServer.on("/animations/json",  _handleAnimationsJson);
  _httpServer.on("/animations/save",  _handleAnimationsSave);
  _httpServer.on("/test",             _handleTestPage);
  _httpServer.on("/testmode",   _handleTestMode);
  _httpServer.on("/testplay",   _handleTestPlay);
  _httpServer.on("/testpause",  _handleTestPause);
  _httpServer.on("/teststop",   _handleTestStop);
  _httpServer.on("/testloop",   _handleTestLoop);
  _httpServer.on("/teststep",   _handleTestStep);
  _httpServer.on("/testpos",    _handleTestPos);
  _httpServer.begin();
  Serial.println("[HTTP] Port 80");

  _wsServer.begin();
  _wsServer.onEvent(_wsEvent);
  _wsServer.enableHeartbeat(15000, 3000, 2); // ping every 15s, 3s pong timeout, disconnect after 2 failures
  Serial.println("[WS] Port 81");

  _printCurrentSettings();
}

void webServerTick() {
  ArduinoOTA.handle();
  _httpServer.handleClient();
  _wsServer.loop();
  if (_pendingStateSync) {
    _pendingStateSync = false;
    if (_wsOnClientConnect) _wsOnClientConnect();
  }
}


#endif // HAT_WEBSERVER_H
