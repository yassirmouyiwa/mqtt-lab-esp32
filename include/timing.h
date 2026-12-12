#pragma once
#include <Arduino.h>

// true une fois par intervalle, sans bloquer
inline bool due(unsigned long &last, unsigned long interval) {
  unsigned long now = millis();
  if (now - last >= interval) {
    last = now;
    return true;
  }
  return false;
}
