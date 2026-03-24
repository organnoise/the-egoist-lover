// ============================================================
// main.ino — Servo Animation Presence System
// Teensy 4.0
// ============================================================

#include "mmwave.h"
#include "animations.h"
#include "servo_control.h"

// ============================================================
// TUNING — adjust these for each space
// ============================================================

// Zone boundaries in cm
const int ZONE_CLOSE_MAX = 80;    // 0  – 80cm  = close
const int ZONE_NEAR_MAX  = 125;   // 80 – 125cm = near
const int ZONE_FAR_MAX   = 200;   // 125 – 200cm = far
                                  // beyond FAR_MAX = out of range, no trigger

// Cooldown after animation completes (ms)
const int COOLDOWN_CLOSE_MS  = 3000;
const int COOLDOWN_NEAR_MS   = 4000;
const int COOLDOWN_FAR_MS    = 5000;

// How long to wait before re-triggering if person is still present (ms)
const int RETRIGGER_DELAY_MS = 3000;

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
unsigned long cooldownStart  = 0;
unsigned long retriggerStart = 0;

// Countdown printing — tracks last printed second to avoid reprinting
int lastPrintedSecond = -1;

// One-shot flag for the "waiting for valid distance" message
bool waitingMessagePrinted = false;

// ============================================================
// HELPERS
// ============================================================

void debugPrint(const char* msg) {
  if (DEBUG) Serial.println(msg);
}

void debugPrint(const char* msg, const char* value) {
  if (DEBUG) {
    Serial.print(msg);
    Serial.println(value);
  }
}

// Prints a countdown to Serial once per second.
// label     = what to show before the countdown e.g. "[COOLDOWN]"
// startMs   = when the timer started (millis())
// durationMs = total duration of the timer
void printCountdown(const char* label, unsigned long startMs, int durationMs) {
  if (!DEBUG) return;
  int elapsed      = (int)(millis() - startMs);
  int remaining    = (durationMs - elapsed) / 1000;  // seconds remaining
  if (remaining < 0) remaining = 0;
  if (remaining != lastPrintedSecond) {
    if (lastPrintedSecond == -1) {
      Serial.print(label);
      Serial.print(" ");
    }
    lastPrintedSecond = remaining;
    Serial.print(remaining);
    Serial.print("s");
    if (remaining == 0) Serial.println();
    else Serial.print(" ");
  }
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
  Serial.begin(115200);
  Serial2.begin(115200);
  while (!Serial) delay(100);

  sendHexData("FDFCFBFA0800120000006400000004030201");
  writeParam("min gate",      0);
  writeParam("max gate",      4);
  writeParam("absence delay", 3);

  randomSeed(analogRead(A0));
  initServo();
  buildDecks();

  debugPrint("--- Calibrating sensor, please wait ---");
  delay(3000);
  debugPrint("--- System Ready --- Scanning for presence ---");
}

// ============================================================
// LOOP
// ============================================================

void loop() {

  if (currentState != STATE_ANIMATING) {
    readSerialData();
  }

  switch (currentState) {

    // ---------------------------------------------------------
    case STATE_IDLE:
      if (presenceDetected) {
        debugPrint("[STATE] Presence detected — moving to zone check");
        waitingMessagePrinted = false;
        currentState = STATE_ZONE_CHECK;
      }
      break;

    // ---------------------------------------------------------
    case STATE_ZONE_CHECK: {
      int zone = getZone(detectedDistance);

      if (zone == -1) {
        if (!waitingMessagePrinted) {
          debugPrint("[STATE] Zone check — waiting for valid distance reading");
          waitingMessagePrinted = true;
        }
        break;
      }

      debugPrint("[STATE] Zone identified: ", zoneName(zone));
      activeZone = zone;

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
        lastPrintedSecond = -1;
        currentState      = STATE_COOLDOWN;
      }
      break;
    }

    // ---------------------------------------------------------
    case STATE_COOLDOWN: {
      printCountdown("[COOLDOWN]", cooldownStart, cooldownForZone(activeZone));

      unsigned long elapsed = millis() - cooldownStart;
      if (elapsed >= (unsigned long)cooldownForZone(activeZone)) {
        readSerialData();

        if (presenceDetected) {
          debugPrint("[STATE] Cooldown complete — person still present, starting retrigger wait");
          retriggerStart    = millis();
          lastPrintedSecond = -1;
          currentState      = STATE_RETRIGGER;
        } else {
          debugPrint("[STATE] Cooldown complete — no presence, returning to idle");
          currentState = STATE_IDLE;
        }
      }
      break;
    }

    // ---------------------------------------------------------
    case STATE_RETRIGGER: {
      printCountdown("[RETRIGGER]", retriggerStart, RETRIGGER_DELAY_MS);
      readSerialData();

      if (!presenceDetected) {
        debugPrint("[STATE] Person left during retrigger wait — returning to idle");
        currentState = STATE_IDLE;
        break;
      }

      unsigned long elapsed = millis() - retriggerStart;
      if (elapsed >= (unsigned long)RETRIGGER_DELAY_MS) {
        debugPrint("[STATE] Retrigger delay complete — checking zone again");
        waitingMessagePrinted = false;
        lastPrintedSecond     = -1;
        currentState          = STATE_ZONE_CHECK;
      }
      break;
    }
  }
}