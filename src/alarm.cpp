#include "alarm.h"

const char* alarmStateName(AlarmState s) {
  switch (s) {
    case AlarmState::Disarmed:  return "disarmed";
    case AlarmState::Arming:    return "arming";
    case AlarmState::Armed:     return "armed";
    case AlarmState::Triggered: return "triggered";
  }
  return "?";
}

const char* alarmSourceName(AlarmSource s) {
  switch (s) {
    case AlarmSource::None:     return "none";
    case AlarmSource::Distance: return "distance";
    case AlarmSource::Ir:       return "ir";
  }
  return "?";
}

void Alarm::arm(unsigned long now) {
  if (state_ != AlarmState::Disarmed) return;   // ne doit jamais acquitter une alarme
  state_ = AlarmState::Arming;
  armingSince_ = now;
}

void Alarm::disarm() {
  state_ = AlarmState::Disarmed;
  source_ = AlarmSource::None;
  triggerDistance_ = -1;
}

bool Alarm::setThreshold(int cm) {
  if (cm < THRESHOLD_MIN || cm > THRESHOLD_MAX) return false;
  threshold_ = cm;
  return true;
}

int Alarm::armingSecondsLeft(unsigned long now) const {
  if (state_ != AlarmState::Arming) return 0;
  unsigned long elapsed = now - armingSince_;
  if (elapsed >= ARMING_DELAY_MS) return 0;
  return (int)((ARMING_DELAY_MS - elapsed + 999) / 1000);
}

void Alarm::trigger(AlarmSource source, int distanceCm) {
  state_ = AlarmState::Triggered;
  source_ = source;
  triggerDistance_ = distanceCm;
}

void Alarm::update(unsigned long now, int distanceCm, bool irDetected) {
  if (state_ == AlarmState::Arming && now - armingSince_ >= ARMING_DELAY_MS) {
    state_ = AlarmState::Armed;
    distanceHits_ = 0;
    irHits_ = 0;
  }
  if (state_ != AlarmState::Armed) return;

  // Plusieurs mesures d'affilee : un echo parasite isole ne declenche rien
  bool tooClose = distanceCm >= 0 && distanceCm < threshold_;
  distanceHits_ = tooClose ? distanceHits_ + 1 : 0;
  irHits_ = irDetected ? irHits_ + 1 : 0;

  if (distanceHits_ >= CONFIRM_COUNT) {
    trigger(AlarmSource::Distance, distanceCm);
  } else if (irHits_ >= CONFIRM_COUNT) {
    trigger(AlarmSource::Ir, distanceCm);
  }
}
