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

const int SERVO_PIN     = 0;   // change to match your wiring
const int HOME_POSITION = 90;  // degrees — servo position on startup


// ============================================================
// INTERNAL STATE
// ============================================================

static Servo          servo;
static Animation*     activeAnimation   = nullptr;
static int            currentKeyframe   = 0;
static bool           animComplete      = true;

static bool           isTravelling      = false;
static int            travelStartPos    = 90;
static unsigned long  phaseStart        = 0;


// ============================================================
// PUBLIC API
// ============================================================

// Attach the servo and snap to home position. Call once in setup().
void initServo() {
  servo.attach(SERVO_PIN);
  servo.write(HOME_POSITION);
}

// Begin playing an animation. Travels from the servo's current position
// to the first keyframe, then plays through all remaining keyframes.
void startAnimation(Animation* anim) {
  if (anim == nullptr) return;

  activeAnimation = anim;
  currentKeyframe = 0;
  animComplete    = false;
  travelStartPos  = servo.read();
  phaseStart      = millis();

  Keyframe& first = anim->keyframes[0];
  if (first.travel > 0) {
    isTravelling = true;
  } else {
    servo.write(first.position);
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
      servo.write(kf.position);
      isTravelling = false;
      phaseStart   = millis();
    } else {
      // Interpolate linearly between travelStartPos and target
      float t   = elapsed / (float)kf.travel;
      int   pos = travelStartPos + (int)(t * (kf.position - travelStartPos));
      servo.write(pos);
    }

  } else {
    // Holding
    if (elapsed >= (unsigned long)kf.duration) {
      travelStartPos = kf.position;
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
        servo.write(next.position);
        isTravelling = false;
      }
    }
  }
}

// Returns true once the last keyframe's hold duration has elapsed.
bool isAnimationComplete() {
  return animComplete;
}


#endif
