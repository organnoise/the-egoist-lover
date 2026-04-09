#ifndef SERVO_CONTROL_H
#define SERVO_CONTROL_H

#include <Servo.h>
#include "animations.h"

// ============================================================
// servo_control.h — Non-blocking keyframe animation playback
// ============================================================
//
// QUICK SETUP — call in setup():
//
//   initServo();
//
// START AN ANIMATION — call in STATE_ZONE_CHECK:
//
//   startAnimation(anim);   // anim is an Animation* from nextAnimationForZone()
//
// DRIVE PLAYBACK — call every loop() during STATE_ANIMATING:
//
//   tickAnimation();
//
// CHECK FOR COMPLETION — in STATE_ANIMATING:
//
//   if (isAnimationComplete()) { ... }
//
// Each keyframe has a travel phase (servo moves smoothly to position)
// followed by a hold phase (servo stays at position). travel = 0 snaps
// instantly. The first keyframe of each animation travels from wherever
// the servo currently sits, so cross-animation transitions are seamless.
//
// ============================================================


// ============================================================
// CONFIGURATION
// ============================================================

const int SERVO_PIN    = 9;     // D9 on Arduino Nano ESP32
const int SERVO_MIN_US = 544;   // microseconds at 0 degrees — tune to your servo
const int SERVO_MAX_US = 2400;  // microseconds at 180 degrees — tune to your servo

extern int SERVO_MIN_ANGLE;  // settable via web UI — clamps all servo output
extern int SERVO_MAX_ANGLE;


// ============================================================
// INTERNAL STATE
// ============================================================

static Servo          servo;
static Animation*     activeAnimation   = nullptr;
static int            currentKeyframe   = 0;
static bool           animComplete      = true;

static bool           isTravelling      = false;
static int            travelStartPos    = HOME_POSITION;
static unsigned long  phaseStart        = 0;
static int            servoPos          = HOME_POSITION;  // tracks last written position
static bool           servoMuted        = false;

static int toMicros(int degrees) {
  return map(degrees, 0, 180, SERVO_MIN_US, SERVO_MAX_US);
}

static void writePos(int degrees) {
  degrees  = constrain(degrees, SERVO_MIN_ANGLE, SERVO_MAX_ANGLE);
  servoPos = degrees;
  if (!servoMuted) servo.writeMicroseconds(toMicros(degrees));
}

void setServoMuted(bool muted) {
  servoMuted = muted;
}


// ============================================================
// PUBLIC API
// ============================================================

// Attach the servo and snap to home position. Call once in setup().
void initServo() {
  servo.attach(SERVO_PIN);
  writePos(HOME_POSITION);
}

// Begin playing an animation. Travels from the servo's current position
// to the first keyframe, then plays through all remaining keyframes.
void startAnimation(Animation* anim) {
  if (anim == nullptr) return;

  activeAnimation = anim;
  currentKeyframe = 0;
  animComplete    = false;
  travelStartPos  = servoPos;
  phaseStart      = millis();

  Keyframe& first = anim->keyframes[0];
  if (first.travel > 0) {
    isTravelling = true;
  } else {
    writePos(first.position);
    isTravelling = false;
  }
}

// Advance playback one tick. Call every loop() while in STATE_ANIMATING.
void tickAnimation() {
  if (animComplete || activeAnimation == nullptr) return;

  Keyframe& kf      = activeAnimation->keyframes[currentKeyframe];
  unsigned long elapsed = millis() - phaseStart;

  if (isTravelling) {
    if (elapsed >= (unsigned long)kf.travel) {
      // Travel complete — lock to exact position and begin hold
      writePos(kf.position);
      isTravelling = false;
      phaseStart   = millis();
    } else {
      // Smoothstep ease in-out between travelStartPos and target
      float t = elapsed / (float)kf.travel;
      t = t * t * (3.0f - 2.0f * t);
      int pos = travelStartPos + (int)(t * (kf.position - travelStartPos));
      writePos(pos);
    }

  } else {
    // Holding
    if (elapsed >= (unsigned long)kf.duration) {
      travelStartPos = constrain(kf.position, SERVO_MIN_ANGLE, SERVO_MAX_ANGLE);
      currentKeyframe++;

      if (currentKeyframe >= activeAnimation->keyframeCount) {
        animComplete = true;
        return;
      }

      Keyframe& next = activeAnimation->keyframes[currentKeyframe];
      phaseStart     = millis();

      if (next.travel > 0) {
        isTravelling = true;
      } else {
        writePos(next.position);
        isTravelling = false;
      }
    }
  }
}

// Returns true once the last keyframe's hold duration has elapsed.
bool isAnimationComplete() {
  return animComplete;
}

// Returns the name of the currently playing animation, or "-" if none.
const char* getActiveAnimationName() {
  if (activeAnimation == nullptr || animComplete) return "-";
  return activeAnimation->name;
}

// Returns the index of the currently playing keyframe, or -1 if none.
int getActiveKeyframe() {
  if (activeAnimation == nullptr || animComplete) return -1;
  return currentKeyframe;
}

// Immediately stops any playing animation and clears the active animation.
void stopAnimation() {
  animComplete    = true;
  activeAnimation = nullptr;
}

// Snaps the servo instantly to the given keyframe's position.
// Used by the animation test tool step buttons while paused.
void stepToKeyframe(int idx) {
  if (activeAnimation == nullptr) return;
  if (idx < 0) idx = activeAnimation->keyframeCount - 1;
  if (idx >= activeAnimation->keyframeCount) idx = 0;
  currentKeyframe = idx;
  animComplete    = false;
  isTravelling    = false;
  travelStartPos  = servoPos;
  phaseStart      = millis();
  writePos(activeAnimation->keyframes[idx].position);
}


#endif
