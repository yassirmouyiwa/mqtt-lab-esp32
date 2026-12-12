#include <Arduino.h>
#include "config.h"
#include "joystick.h"
#include "timing.h"

#if HAS_JOYSTICK
// ADC 12 bits, repos vers 2048. Deux seuils (hysteresis) pour qu'un geste = un evenement.
static const int PUSH_DELTA    = 1200;
static const int RELEASE_DELTA = 500;
static const unsigned long DEBOUNCE_MS = 40;

static const unsigned long STUCK_LOG_MS = 3000;

static bool tilted = true;   // exige un passage au repos avant le premier geste
static unsigned long lastRest = 0;
static bool buttonDown = false;
static unsigned long buttonChangedAt = 0;

void joystickInit() {
  pinMode(PIN_JOY_SW, INPUT_PULLUP);
}

JoyEvent joystickPoll() {
  bool down = digitalRead(PIN_JOY_SW) == LOW;
  if (down != buttonDown && millis() - buttonChangedAt >= DEBOUNCE_MS) {
    buttonDown = down;
    buttonChangedAt = millis();
    if (down) return JoyEvent::Click;
  }

#if JOY_ONE_AXIS
  int dx = analogRead(PIN_JOY_Y) - 2048;
  int dy = 0;
#else
  int dx = analogRead(PIN_JOY_X) - 2048;
  int dy = analogRead(PIN_JOY_Y) - 2048;
#endif

  if (tilted) {
    if (abs(dx) < RELEASE_DELTA && abs(dy) < RELEASE_DELTA) {
      tilted = false;
      Serial.printf("JOY  : au repos (X=%d Y=%d)\n", dx + 2048, dy + 2048);
    } else if (due(lastRest, STUCK_LOG_MS)) {
      Serial.printf("JOY  : PAS AU REPOS | X=%d Y=%d (attendu : environ 2048)\n", dx + 2048, dy + 2048);
    }
    return JoyEvent::None;
  }
  if (abs(dx) < PUSH_DELTA && abs(dy) < PUSH_DELTA) return JoyEvent::None;

  tilted = true;
  lastRest = millis();
  if (abs(dx) > abs(dy)) return dx > 0 ? JoyEvent::Right : JoyEvent::Left;
  return dy > 0 ? JoyEvent::Down : JoyEvent::Up;
}
#else
void     joystickInit() {}
JoyEvent joystickPoll() { return JoyEvent::None; }
#endif
