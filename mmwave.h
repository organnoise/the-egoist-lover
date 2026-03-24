#ifndef MMWAVE_H
#define MMWAVE_H

// ============================================================
// mmwave.h — HMMD mmWave Sensor (S3KM1110 chip)
// Hardware: Serial2 on Teensy 4.0
// ============================================================
//
// QUICK SETUP — call these in setup() to configure the sensor:
//
//   writeParam("min gate",      2);   // blind spot: ignore closer than ~2 gates
//   writeParam("max gate",      15);  // max range: ignore beyond ~15 gates
//   writeParam("absence delay", 3);   // seconds before presence flips to OFF
//
// READ CURRENT VALUES — useful for debugging:
//
//   readParam("min gate");
//   readParam("max gate");
//   readParam("sensitivity");
//   readParam("trigger");
//   readParam("absence delay");
//
// MAIN LOOP — call every loop() to update presence and distance:
//
//   readSerialData();
//
// READABLE STATE — after readSerialData() these variables are current:
//
//   presenceDetected   bool   true = someone in range, false = empty
//   detectedDistance   int    distance in cm, 0 when no presence
//
// ============================================================


// --- Live sensor state ---
// Updated automatically by readSerialData() each loop.
// Use these variables in your main sketch.
String sensorLine      = "";
bool presenceDetected  = false;   // true = presence detected, false = absent
int  detectedDistance  = 0;       // distance in cm; 0 when presenceDetected is false
bool lastPresence      = false;   // used internally to suppress duplicate prints
int  lastDistance      = 0;       // used internally to suppress duplicate prints


// --- Parameter IDs ---
// Used internally by readParam() and writeParam().
// You can use these constants directly instead of the string names if preferred,
// e.g. writeParam(PARAM_MAX_GATE, 15) instead of writeParam("max gate", 15)
const uint16_t PARAM_MIN_GATE      = 0x0000;
const uint16_t PARAM_MAX_GATE      = 0x0001;
const uint16_t PARAM_SENSITIVITY   = 0x0002;
const uint16_t PARAM_TRIGGER       = 0x0003;
const uint16_t PARAM_ABSENCE_DELAY = 0x0004;


// --- Parameter reference ---
//
// "min gate" (PARAM_MIN_GATE)
//   Creates a blind spot directly in front of the sensor.
//   The sensor will not report distance for targets closer than this gate.
//   Note: presence detection (ON/OFF) is not fully suppressed inside the
//   blind spot — only distance reporting stops. Use software filtering
//   in parseLine() if you need presence suppressed at close range too.
//   Default: 0 (no blind spot)
//   Example: writeParam("min gate", 2);
//
// "max gate" (PARAM_MAX_GATE)
//   Sets the maximum range the sensor will look for presence.
//   Targets beyond this gate are ignored entirely.
//   Gate size is not confirmed for this firmware — empirically measure
//   by setting a low value and walking until detection drops out.
//   Default: 8
//   Example: writeParam("max gate", 15);
//
// "sensitivity" (PARAM_SENSITIVITY)
//   Controls which types of motion the sensor responds to.
//   0 = motion only (large movement)
//   1 = motion + micro-motion (catches stationary people breathing, shifting)
//   2 = motion + micro-motion + extended mode (unknown additional behaviour)
//   Default: 1
//   Example: writeParam("sensitivity", 1);
//
// "trigger" (PARAM_TRIGGER)
//   Signal energy threshold required to flip presence from OFF to ON.
//   Lower = triggers more easily at longer range or with weaker returns.
//   Higher = requires a stronger signal, reduces false positives.
//   Default: 10
//   Example: writeParam("trigger", 8);
//
// "absence delay" (PARAM_ABSENCE_DELAY)
//   How many seconds after presence is lost before the sensor outputs OFF.
//   Prevents flickering when someone briefly steps out of range.
//   Default: 10
//   Example: writeParam("absence delay", 3);


// ============================================================
// Internal functions — you don't need to call these directly
// ============================================================

// Converts a human-readable param name to its register ID.
// Called internally by the string overloads of readParam/writeParam.
uint16_t paramByName(const char* name) {
  if (strcasecmp(name, "min gate")      == 0) return PARAM_MIN_GATE;
  if (strcasecmp(name, "max gate")      == 0) return PARAM_MAX_GATE;
  if (strcasecmp(name, "sensitivity")   == 0) return PARAM_SENSITIVITY;
  if (strcasecmp(name, "trigger")       == 0) return PARAM_TRIGGER;
  if (strcasecmp(name, "absence delay") == 0) return PARAM_ABSENCE_DELAY;
  Serial.print("Unknown param name: ");
  Serial.println(name);
  return 0xFFFF;
}

// Sends a hex string as raw bytes over Serial2.
// Used to send the initial mode-set command in setup().
void sendHexData(String hexString) {
  int len = hexString.length();
  byte hexBytes[len / 2];
  for (int i = 0; i < len; i += 2) {
    hexBytes[i / 2] = strtoul(hexString.substring(i, i + 2).c_str(), NULL, 16);
  }
  Serial2.write(hexBytes, sizeof(hexBytes));
}

// Reads a parameter from the sensor and prints its current value.
// Accepts either a uint16_t param ID or a string name (see reference above).
void readParam(uint16_t paramID) {
  while (Serial2.available() > 0) Serial2.read();  // flush stale data

  uint8_t cmd[] = {
    0xFD, 0xFC, 0xFB, 0xFA,
    0x04, 0x00, 0x08, 0x00,
    (uint8_t)(paramID & 0xFF),
    (uint8_t)(paramID >> 8),
    0x04, 0x03, 0x02, 0x01
  };
  Serial2.write(cmd, sizeof(cmd));
  delay(250);

  uint8_t response[32];
  int len = 0;
  while (Serial2.available() > 0 && len < 32) {
    response[len++] = Serial2.read();
  }

  // Scan response buffer for the param reply frame header
  for (int i = 0; i <= len - 16; i++) {
    if (response[i]   == 0xFD && response[i+1] == 0xFC &&
        response[i+2] == 0xFB && response[i+3] == 0xFA &&
        response[i+4] == 0x08 && response[i+5] == 0x00 &&
        response[i+6] == 0x08 && response[i+7] == 0x01) {

      // Value is a 4-byte little endian uint32 starting at byte i+10
      uint32_t value = (uint32_t)response[i+10]       |
                       (uint32_t)response[i+11] << 8  |
                       (uint32_t)response[i+12] << 16 |
                       (uint32_t)response[i+13] << 24;

      Serial.print("Param 0x");
      Serial.print(paramID, HEX);
      Serial.print(" | ");

      switch (paramID) {
        case PARAM_MIN_GATE:
          Serial.print("Min Gate       | ");
          Serial.print(value);
          Serial.print(" gates = ~");
          Serial.print(value * 0.2, 1);
          Serial.println("m blind spot");
          break;
        case PARAM_MAX_GATE:
          Serial.print("Max Gate       | ");
          Serial.print(value);
          Serial.print(" gates = ~");
          Serial.print(value * 0.2, 1);
          Serial.println("m max range");
          break;
        case PARAM_SENSITIVITY:
          Serial.print("Sensitivity    | ");
          Serial.print(value);
          Serial.println("  (0=motion only, 1=+stationary, 2=+extended)");
          break;
        case PARAM_TRIGGER:
          Serial.print("Trigger Thresh | ");
          Serial.print(value);
          Serial.println("  (energy level to flip absent->present)");
          break;
        case PARAM_ABSENCE_DELAY:
          Serial.print("Absence Delay  | ");
          Serial.print(value);
          Serial.println("s  (delay before presence flips to OFF)");
          break;
        default:
          Serial.print("Unknown        | ");
          Serial.println(value);
          break;
      }
      return;
    }
  }

  Serial.print("Param 0x");
  Serial.print(paramID, HEX);
  Serial.println(" | no valid response found");
}

void readParam(const char* name) {
  uint16_t id = paramByName(name);
  if (id != 0xFFFF) readParam(id);
}

// Writes a value to a sensor parameter.
// Accepts either a uint16_t param ID or a string name (see reference above).
// Settings persist until overwritten — they may or may not survive power cycle
// depending on firmware. Safe to call in setup() on every boot.
void writeParam(uint16_t paramID, uint32_t value) {
  while (Serial2.available() > 0) Serial2.read();  // flush stale data

  uint8_t cmd[] = {
    0xFD, 0xFC, 0xFB, 0xFA,
    0x08, 0x00, 0x07, 0x00,
    (uint8_t)(paramID & 0xFF),
    (uint8_t)(paramID >> 8),
    (uint8_t)(value & 0xFF),
    (uint8_t)((value >> 8)  & 0xFF),
    (uint8_t)((value >> 16) & 0xFF),
    (uint8_t)((value >> 24) & 0xFF),
    0x04, 0x03, 0x02, 0x01
  };
  Serial2.write(cmd, sizeof(cmd));

  delay(250);
  Serial.print("WriteParam 0x");
  Serial.print(paramID, HEX);
  Serial.print(" = ");
  Serial.println(value);
}

void writeParam(const char* name, uint32_t value) {
  uint16_t id = paramByName(name);
  if (id != 0xFFFF) writeParam(id, value);
}

// Prints current presence and distance if either has changed since last call.
// Called automatically by parseLine() — you don't need to call this directly.
void printVariables() {
  if (presenceDetected == lastPresence && detectedDistance == lastDistance) return;
  lastPresence = presenceDetected;
  lastDistance = detectedDistance;

  Serial.print("Presence:");
  Serial.print(presenceDetected);
  Serial.print(",");
  Serial.print("Detected_Distance:");
  Serial.println(detectedDistance);
}

// Parses a complete line from the sensor and updates presenceDetected
// and detectedDistance. Called automatically by readSerialData().
void parseLine(String line) {
  if (line == "ON") {
    presenceDetected = true;
  } else if (line == "OFF") {
    presenceDetected = false;
    detectedDistance = 0;
    // printVariables();
  } else if (line.startsWith("Range ")) {
    int parsed = line.substring(6).toInt();
    if (parsed > 10 && parsed < 600) {
      detectedDistance = parsed;
    }
    // printVariables();
  }
}

// Reads incoming bytes from Serial2 and assembles complete lines.
// Call this every loop() — it is non-blocking and returns immediately
// if no data is available.
void readSerialData() {
  while (Serial2.available() > 0) {
    char c = Serial2.read();
    if (c == '\n') {
      sensorLine.trim();
      parseLine(sensorLine);
      sensorLine = "";
    } else if (c != '\r') {
      sensorLine += c;
    }
  }
}

#endif