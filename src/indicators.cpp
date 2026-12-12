#include <Arduino.h>
#include "config.h"
#include "indicators.h"

static void setTone(unsigned int hz) {
#if HAS_BUZZER
  static unsigned int current = 0;
  if (hz == current) return;   // ne relance pas tone() a chaque tour de boucle
  current = hz;
  if (hz == 0) noTone(PIN_BUZZER);
  else         tone(PIN_BUZZER, hz);
#endif
}

void indicatorsInit() {
  pinMode(PIN_LED_VERTE, OUTPUT);
  pinMode(PIN_LED_JAUNE, OUTPUT);
  pinMode(PIN_LED_ROUGE, OUTPUT);
#if HAS_BUZZER
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
#endif
}

void indicatorsUpdate(AlarmState state) {
  unsigned long now = millis();
  bool blink = (now / 250) % 2 == 0;

  digitalWrite(PIN_LED_VERTE, state == AlarmState::Disarmed);
  digitalWrite(PIN_LED_JAUNE, state == AlarmState::Armed ||
                              (state == AlarmState::Arming && blink));
  digitalWrite(PIN_LED_ROUGE, state == AlarmState::Triggered && blink);

  switch (state) {
    case AlarmState::Arming:    setTone(now % 1000 < 60 ? 2000 : 0); break;
    case AlarmState::Triggered: setTone(blink ? 2700 : 2000);        break;
    default:                    setTone(0);
  }
}
