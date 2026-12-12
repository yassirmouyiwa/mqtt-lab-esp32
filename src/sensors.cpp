#include <Arduino.h>
#include "config.h"
#include "sensors.h"

// 25 ms ~ 4 m, la portee max du HC-SR04. Borne aussi le blocage de la boucle.
static const unsigned long ECHO_TIMEOUT_US = 25000;

void sensorsInit() {
#if HAS_ULTRASON
  pinMode(PIN_TRIG, OUTPUT);
  digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_ECHO, INPUT);
#endif
#if HAS_IR
  pinMode(PIN_IR, INPUT_PULLUP);
#endif
}

int readDistanceCm() {
#if HAS_ULTRASON
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long us = pulseIn(PIN_ECHO, HIGH, ECHO_TIMEOUT_US);
  return us == 0 ? -1 : (int)(us / 58);   // 58 us par cm, aller-retour
#else
  return -1;
#endif
}

bool readIrDetected() {
#if HAS_IR
  return digitalRead(PIN_IR) == LOW;      // sortie a 0 quand il y a un obstacle
#else
  return false;
#endif
}
