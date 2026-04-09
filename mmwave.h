#ifndef MMWAVE_H
#define MMWAVE_H

#include <Arduino.h>

// ============================================================
// mmwave.h — HMMD mmWave Sensor (S3KM1110 chip)
// ============================================================
//
// Pass any Stream to the constructor — HardwareSerial or SoftwareSerial:
//
//   MmWave mmwave(Serial2);                    // hardware serial (Teensy, Nano ESP32)
//   MmWave mmwave(mySoftwareSerialInstance);   // software serial (ESP8266 NodeMCU)
//
// NOTE (ESP8266): SoftwareSerial at 115200 baud can be unreliable.
// If you see corrupted readings, try a lower baud rate if your sensor supports it,
// or switch to a platform with a second hardware UART (e.g. Arduino Nano ESP32).
//
// QUICK SETUP — call these in setup():
//
//   mmwave.sendHexData("FDFCFBFA0800120000006400000004030201");
//   mmwave.writeParam("min gate",      0);
//   mmwave.writeParam("max gate",      8);
//   mmwave.writeParam("absence delay", 3);
//
// READ CURRENT VALUES — useful for debugging:
//
//   mmwave.readParam("min gate");
//   mmwave.readParam("absence delay");
//
// MAIN LOOP — call every loop() to update presence and distance:
//
//   mmwave.readSerialData();
//
// READABLE STATE — after readSerialData() these are current:
//
//   mmwave.presenceDetected   bool   true = someone in range
//   mmwave.detectedDistance   int    distance in cm, 0 when no presence
//
// ============================================================

class MmWave {
public:

  // --- Live state — read these in your sketch ---
  bool presenceDetected = false;
  int  detectedDistance = 0;

  // --- Parameter IDs ---
  // Use these or the string names in readParam/writeParam, e.g.:
  //   writeParam(MmWave::PARAM_MAX_GATE, 15)  or  writeParam("max gate", 15)
  static const uint16_t PARAM_MIN_GATE      = 0x0000;
  static const uint16_t PARAM_MAX_GATE      = 0x0001;
  static const uint16_t PARAM_SENSITIVITY   = 0x0002;
  static const uint16_t PARAM_TRIGGER       = 0x0003;
  static const uint16_t PARAM_ABSENCE_DELAY = 0x0004;

  // --- Parameter reference ---
  //
  // "min gate" (PARAM_MIN_GATE)
  //   Creates a blind spot directly in front of the sensor.
  //   The sensor will not report distance for targets closer than this gate.
  //   Note: presence detection (ON/OFF) is not fully suppressed inside the
  //   blind spot — only distance reporting stops. Use software filtering
  //   if you need presence suppressed at close range too.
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

  // --- Constructor ---
  MmWave(Stream& serial) : _serial(serial) {}

  // ============================================================
  // PUBLIC API
  // ============================================================

  // Sends a hex string as raw bytes to the sensor.
  // Used to send the initial mode-set command in setup().
  void sendHexData(const char* hexString) {
    int len = strlen(hexString);
    for (int i = 0; i + 1 < len; i += 2) {
      char buf[3] = { hexString[i], hexString[i + 1], '\0' };
      _serial.write((uint8_t)strtoul(buf, nullptr, 16));
    }
  }

  // Writes a value to a sensor parameter.
  void writeParam(uint16_t paramID, uint32_t value) {
    while (_serial.available() > 0) _serial.read();  // flush stale data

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
    _serial.write(cmd, sizeof(cmd));
    delay(250);

    Serial.print("WriteParam 0x");
    Serial.print(paramID, HEX);
    Serial.print(" = ");
    Serial.println(value);
  }

  void writeParam(const char* name, uint32_t value) {
    uint16_t id = _paramByName(name);
    if (id != 0xFFFF) writeParam(id, value);
  }

  // Reads a parameter from the sensor and prints its current value to Serial.
  void readParam(uint16_t paramID) {
    int32_t value = readParamValue(paramID);

    Serial.print("Param 0x");
    Serial.print(paramID, HEX);
    Serial.print(" | ");

    if (value < 0) {
      Serial.println("no valid response found");
      return;
    }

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
  }

  void readParam(const char* name) {
    uint16_t id = _paramByName(name);
    if (id != 0xFFFF) readParam(id);
  }

  // Reads a parameter and returns its value. Returns -1 if no response.
  int32_t readParamValue(uint16_t paramID) {
    while (_serial.available() > 0) _serial.read();

    uint8_t cmd[] = {
      0xFD, 0xFC, 0xFB, 0xFA,
      0x04, 0x00, 0x08, 0x00,
      (uint8_t)(paramID & 0xFF),
      (uint8_t)(paramID >> 8),
      0x04, 0x03, 0x02, 0x01
    };
    _serial.write(cmd, sizeof(cmd));
    delay(250);

    uint8_t response[32];
    int len = 0;
    while (_serial.available() > 0 && len < 32) {
      response[len++] = _serial.read();
    }

    for (int i = 0; i <= len - 16; i++) {
      if (response[i]   == 0xFD && response[i+1] == 0xFC &&
          response[i+2] == 0xFB && response[i+3] == 0xFA &&
          response[i+4] == 0x08 && response[i+5] == 0x00 &&
          response[i+6] == 0x08 && response[i+7] == 0x01) {
        return (int32_t)((uint32_t)response[i+10]       |
                         (uint32_t)response[i+11] << 8  |
                         (uint32_t)response[i+12] << 16 |
                         (uint32_t)response[i+13] << 24);
      }
    }
    return -1;
  }

  int32_t readParamValue(const char* name) {
    uint16_t id = _paramByName(name);
    return (id != 0xFFFF) ? readParamValue(id) : -1;
  }

  // Reads incoming bytes and assembles complete lines.
  // Call every loop() — non-blocking, returns immediately if no data available.
  void readSerialData() {
    while (_serial.available() > 0) {
      char c = _serial.read();
      if (c == '\n') {
        _line.trim();
        _parseLine(_line);
        _line = "";
      } else if (c != '\r') {
        _line += c;
      }
    }
  }

private:

  Stream&  _serial;
  String   _line         = "";
  bool     _lastPresence = false;
  int      _lastDistance = 0;

  uint16_t _paramByName(const char* name) {
    if (strcasecmp(name, "min gate")      == 0) return PARAM_MIN_GATE;
    if (strcasecmp(name, "max gate")      == 0) return PARAM_MAX_GATE;
    if (strcasecmp(name, "sensitivity")   == 0) return PARAM_SENSITIVITY;
    if (strcasecmp(name, "trigger")       == 0) return PARAM_TRIGGER;
    if (strcasecmp(name, "absence delay") == 0) return PARAM_ABSENCE_DELAY;
    Serial.print("Unknown param name: ");
    Serial.println(name);
    return 0xFFFF;
  }

  void _parseLine(const String& line) {
    if (line == "ON") {
      presenceDetected = true;
    } else if (line == "OFF") {
      presenceDetected = false;
      detectedDistance = 0;
    } else if (line.startsWith("Range ")) {
      int parsed = line.substring(6).toInt();
      if (parsed > 10 && parsed < 600) {
        detectedDistance = parsed;
      }
    }
  }
};

#endif
