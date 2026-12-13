#include <Arduino.h>
#include "config.h"
#include "indicators.h"

// Buzzer pilote directement par le PWM materiel (LEDC) : tone() passe par une tache
// qui peut ecrire avant d'etre prete ("LEDC is not initialized").
const uint8_t BUZZER_CH = 0;

static void setTone(unsigned int hz) {
#if HAS_BUZZER
  static unsigned int current = 0;
  if (hz == current) return;   // ne reprogramme pas le PWM a chaque tour de boucle
  current = hz;
  if (hz == 0) ledcWrite(BUZZER_CH, 0);
  else         ledcWriteTone(BUZZER_CH, hz);   // rapport cyclique 50 %
#endif
}

void indicatorsInit() {
  pinMode(PIN_LED_VERTE, OUTPUT);
  pinMode(PIN_LED_JAUNE, OUTPUT);
  pinMode(PIN_LED_ROUGE, OUTPUT);
#if HAS_BUZZER
  ledcSetup(BUZZER_CH, 2000, 8);
  ledcAttachPin(PIN_BUZZER, BUZZER_CH);
  ledcWrite(BUZZER_CH, 0);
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
