// ============================================================
// main.ino — Servo Animation Presence System
// Arduino Nano ESP32 (NORA-W106 / ESP32-S3)
// ============================================================
// mmWave sensor on Serial1 — RX=D2, TX=D3 on the Nano header.
// Serial (USB CDC) is used only during setup()
// to print the WiFi IP address. All runtime logging goes to
// the WebSocket console (webserver.h).

#include "mmwave.h"
#include "animations.h"
#include "servo_control.h"
#include "webserver.h"

// mmWave sensor on hardware UART — RX=D0, TX=D1 (Nano header pins)
MmWave mmwave(Serial1);

// ============================================================
// TUNING — adjust these for each space
// ============================================================

// Zone boundaries in cm
int ZONE_CLOSE_MAX = 80;    // 0  – 80cm  = close
int ZONE_NEAR_MAX  = 125;   // 80 – 125cm = near
int ZONE_FAR_MAX   = 180;   // 125 – 200cm = far
                             // beyond FAR_MAX = out of range, no trigger

// Cooldown after animation completes (ms)
int COOLDOWN_CLOSE_MS  = 3000;
int COOLDOWN_NEAR_MS   = 4000;
int COOLDOWN_FAR_MS    = 5000;

// How long to wait before re-triggering if person is still present (ms)
int RETRIGGER_DELAY_MS = 3000;

// How long to wait for a valid distance reading before playing the home animation (ms)
int ZONE_CHECK_TIMEOUT_MS = 4000;

// mmWave sensor gate parameters
int SEN_MIN_GATE  = 0;   // gates to ignore close range (blind spot)
int SEN_MAX_GATE  = 8;   // maximum detection range in gates (~0.2m each)
int SEN_ABS_DELAY = 3;   // seconds before presence flips to OFF

// Servo angle clamp
int SERVO_MIN_ANGLE = 40;   // minimum allowed servo position (degrees)
int SERVO_MAX_ANGLE = 180;  // maximum allowed servo position (degrees)

// Cooldown variance — percentage applied symmetrically (e.g. 20 = ±20%)
int COOLDOWN_VARIANCE = 0;

// ============================================================
// DEBUG
// Set to false to silence all [STATE] and [ANIMATION] messages
// ============================================================
const bool DEBUG = true;

// ============================================================
// STATE MACHINE
// ============================================================

enum SystemState {
  STATE_IDLE,        // scanning for presence
  STATE_ZONE_CHECK,  // presence confirmed, determine zone
  STATE_ANIMATING,   // animation running, sensor ignored
  STATE_COOLDOWN,    // animation done, waiting before next scan
  STATE_RETRIGGER    // person still present, waiting before next animation
};

SystemState currentState = STATE_IDLE;

// Tracks which zone triggered the current animation (for cooldown duration)
int activeZone = -1;

// Timers
unsigned long cooldownStart    = 0;
unsigned long retriggerStart   = 0;
unsigned long zoneCheckStart   = 0;

// Actual durations with variance applied (set when each timer starts)
int activeCooldownMs  = 0;
int activeRetriggerMs = 0;

// Countdown printing — tracks last printed second to avoid reprinting
int lastPrintedSecond = -1;

// One-shot flag for the "waiting for valid distance" message
bool waitingMessagePrinted = false;

// Set when the home animation plays — causes cooldown to go straight to idle
// regardless of presence, preventing the retrigger loop
bool ranHomeAnimation = false;

// ============================================================
// HELPERS
// ============================================================

void debugPrint(const char* msg) {
  if (DEBUG) wsBroadcast(msg);
}

void debugPrint(const char* msg, const char* value) {
  if (DEBUG) {
    String s = String(msg) + String(value);
    wsBroadcast(s);
  }
}

// Broadcasts a countdown tick once per second.
// label      = prefix e.g. "[COOLDOWN]"
// startMs    = when the timer started (millis())
// durationMs = total duration of the timer
void printCountdown(const char* label, unsigned long startMs, int durationMs) {
  if (!DEBUG) return;
  int elapsed   = (int)(millis() - startMs);
  int remaining = (durationMs - elapsed) / 1000;
  if (remaining < 0) remaining = 0;
  if (remaining != lastPrintedSecond) {
    lastPrintedSecond = remaining;
    String s = String(label) + " " + String(remaining) + "s";
    wsBroadcast(s);
  }
}

bool isValidPresence() {
  return mmwave.presenceDetected && mmwave.detectedDistance > 0 && mmwave.detectedDistance <= ZONE_FAR_MAX;
}

int getZone(int distanceCm) {
  if (distanceCm <= 0)              return -1; // no reading
  if (distanceCm <= ZONE_CLOSE_MAX) return 0;  // close
  if (distanceCm <= ZONE_NEAR_MAX)  return 1;  // near
  if (distanceCm <= ZONE_FAR_MAX)   return 2;  // far
  return -1;                                   // out of range
}

int cooldownForZone(int zone) {
  switch (zone) {
    case 0:  return COOLDOWN_CLOSE_MS;
    case 1:  return COOLDOWN_NEAR_MS;
    case 2:  return COOLDOWN_FAR_MS;
    default: return COOLDOWN_NEAR_MS;
  }
}

int applyVariance(int base, int pct) {
  if (pct <= 0) return base;
  int range = base * pct / 100;
  return base + (int)random(-range, range + 1);
}

const char* zoneName(int zone) {
  switch (zone) {
    case 0:  return "CLOSE";
    case 1:  return "NEAR";
    case 2:  return "FAR";
    default: return "OUT OF RANGE";
  }
}

// ============================================================
// SETUP
// ============================================================

void setup() {
  Serial.begin(115200);        // used by initWebServer() to print IP, then goes quiet
  Serial1.begin(115200, SERIAL_8N1, D2, D3);  // mmWave sensor — RX=D2, TX=D3

  randomSeed(analogRead(A0));
  initServo();
  initFileSystem();
  loadAnimations();
  buildDecks();
  initWebServer();            // starts WiFi — prints IP to Serial Monitor once
  wsSetConnectCallback(broadcastCurrentState);

  mmwave.sendHexData("FDFCFBFA0800120000006400000004030201");
  mmwave.writeParam("min gate",      (uint32_t)SEN_MIN_GATE);
  mmwave.writeParam("max gate",      (uint32_t)SEN_MAX_GATE);
  mmwave.writeParam("absence delay", (uint32_t)SEN_ABS_DELAY);

  debugPrint("[SETUP] Home animation: ", animHome ? animHome->name : "NULL — not found!");
  debugPrint("--- Calibrating sensor, please wait ---");
  delay(3000);
  debugPrint("--- System Ready ---");
}

// ============================================================
// LOOP
// ============================================================

// Broadcast current state to all WS clients — called on state change and on new client connect
void broadcastCurrentState() {
  if (isTestModeActive()) {
    wsUpdateState("TEST MODE", "-", getActiveAnimationName(), false, 0, -1);
    return;
  }
  int cdTotal = -1;
  if (currentState == STATE_COOLDOWN)  cdTotal = max(0, activeCooldownMs  - (int)(millis() - cooldownStart));
  if (currentState == STATE_RETRIGGER) cdTotal = max(0, activeRetriggerMs - (int)(millis() - retriggerStart));
  const char* stStr;
  switch (currentState) {
    case STATE_IDLE:       stStr = "IDLE";       break;
    case STATE_ZONE_CHECK: stStr = "ZONE CHECK"; break;
    case STATE_ANIMATING:  stStr = "ANIMATING";  break;
    case STATE_COOLDOWN:   stStr = "COOLDOWN";   break;
    case STATE_RETRIGGER:  stStr = "RETRIGGER";  break;
    default:               stStr = "IDLE";
  }
  wsUpdateState(stStr, zoneName(activeZone), getActiveAnimationName(),
                mmwave.presenceDetected, mmwave.detectedDistance, cdTotal);
}

void loop() {

  webServerTick();

  // Broadcast immediately on state change
  {
    static SystemState _lastWsState = (SystemState)255;
    static bool _lastWsTm = false;
    bool tm = isTestModeActive();
    if (tm != _lastWsTm || (!tm && currentState != _lastWsState)) {
      _lastWsTm    = tm;
      _lastWsState = currentState;
      broadcastCurrentState();
    }
  }

  // Presence/distance heartbeat — keeps WS dot alive and presence panel current
  {
    static unsigned long _lastHb = 0;
    if (millis() - _lastHb >= 500) {
      _lastHb = millis();
      wsHeartbeat(mmwave.presenceDetected, mmwave.detectedDistance);
    }
  }

  // Diagnostic broadcast — heap, RSSI, connected client count
  {
    static unsigned long _lastDiag = 0;
    if (millis() - _lastDiag >= 5000) {
      _lastDiag = millis();
      wsDiag();
    }
  }

  // Test mode — let the animation test tool drive the servo
  if (isTestModeActive()) {
    tickTestMode();
    return;
  }

  if (currentState != STATE_ANIMATING) {
    mmwave.readSerialData();
  }

  switch (currentState) {

    // ---------------------------------------------------------
    case STATE_IDLE:
      if (ranHomeAnimation ? isValidPresence() : mmwave.presenceDetected) {
        debugPrint("[STATE] Presence detected — moving to zone check");
        waitingMessagePrinted = false;
        zoneCheckStart = millis();
        currentState = STATE_ZONE_CHECK;
      }
      break;

    // ---------------------------------------------------------
    case STATE_ZONE_CHECK: {
      int zone = getZone(mmwave.detectedDistance);

      if (zone == -1) {
        if (!waitingMessagePrinted) {
          debugPrint("[STATE] Zone check — waiting for valid distance reading");
          waitingMessagePrinted = true;
        }
        if (millis() - zoneCheckStart >= (unsigned long)ZONE_CHECK_TIMEOUT_MS) {
          debugPrint("[ANIMATION] Zone check timed out — playing home animation");
          activeZone        = -1;
          ranHomeAnimation  = true;
          startAnimation(animHome);
          lastPrintedSecond = -1;
          currentState      = STATE_ANIMATING;
        }
        break;
      }

      debugPrint("[STATE] Zone identified: ", zoneName(zone));
      activeZone       = zone;
      ranHomeAnimation = false;

      Animation* anim = nextAnimationForZone(zone);
      startAnimation(anim);
      debugPrint("[ANIMATION] Playing: ", anim->name);

      lastPrintedSecond = -1; // reset countdown for upcoming cooldown
      currentState = STATE_ANIMATING;
      break;
    }

    // ---------------------------------------------------------
    case STATE_ANIMATING: {
      tickAnimation();

      if (isAnimationComplete()) {
        debugPrint("[STATE] Animation complete — entering cooldown for zone: ", zoneName(activeZone));
        cooldownStart     = millis();
        activeCooldownMs  = applyVariance(cooldownForZone(activeZone), COOLDOWN_VARIANCE);
        lastPrintedSecond = -1;
        currentState      = STATE_COOLDOWN;
      }
      break;
    }

    // ---------------------------------------------------------
    case STATE_COOLDOWN: {
      printCountdown("[COOLDOWN]", cooldownStart, activeCooldownMs);

      unsigned long elapsed = millis() - cooldownStart;
      if (elapsed >= (unsigned long)activeCooldownMs) {
        mmwave.readSerialData();

        if (isValidPresence() && !ranHomeAnimation) {
          debugPrint("[STATE] Cooldown complete — person still present, starting retrigger wait");
          retriggerStart    = millis();
          activeRetriggerMs = applyVariance(RETRIGGER_DELAY_MS, COOLDOWN_VARIANCE);
          lastPrintedSecond = -1;
          currentState      = STATE_RETRIGGER;
        } else {
          debugPrint("[STATE] Cooldown complete — returning to idle");
          currentState = STATE_IDLE;
        }
      }
      break;
    }

    // ---------------------------------------------------------
    case STATE_RETRIGGER: {
      printCountdown("[RETRIGGER]", retriggerStart, activeRetriggerMs);
      mmwave.readSerialData();

      if (!isValidPresence()) {
        debugPrint("[STATE] Person left during retrigger wait — returning to idle");
        currentState = STATE_IDLE;
        break;
      }

      unsigned long elapsed = millis() - retriggerStart;
      if (elapsed >= (unsigned long)activeRetriggerMs) {
        debugPrint("[STATE] Retrigger delay complete — checking zone again");
        waitingMessagePrinted = false;
        lastPrintedSecond     = -1;
        zoneCheckStart        = millis();
        currentState          = STATE_ZONE_CHECK;
      }
      break;
    }
  }
}