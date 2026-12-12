#pragma once

// Logique d'alarme pure : aucune dependance a Arduino, donc testable sur PC.

enum class AlarmState { Disarmed, Arming, Armed, Triggered };
enum class AlarmSource { None, Distance, Ir };

const char* alarmStateName(AlarmState s);
const char* alarmSourceName(AlarmSource s);

class Alarm {
 public:
  static const unsigned long ARMING_DELAY_MS = 5000;  // le temps de s'eloigner
  static const int CONFIRM_COUNT = 3;                 // mesures consecutives exigees
  static const int THRESHOLD_MIN = 5;
  static const int THRESHOLD_MAX = 200;

  void arm(unsigned long now);
  void disarm();

  // A appeler a chaque nouvelle mesure. distanceCm < 0 = pas d'echo.
  void update(unsigned long now, int distanceCm, bool irDetected);

  // Refuse (false) si hors limites
  bool setThreshold(int cm);

  AlarmState  state() const { return state_; }
  AlarmSource source() const { return source_; }
  int  threshold() const { return threshold_; }
  int  triggerDistance() const { return triggerDistance_; }
  int  armingSecondsLeft(unsigned long now) const;

 private:
  void trigger(AlarmSource source, int distanceCm);

  AlarmState    state_  = AlarmState::Disarmed;
  AlarmSource   source_ = AlarmSource::None;
  unsigned long armingSince_ = 0;
  int threshold_ = 50;
  int triggerDistance_ = -1;
  int distanceHits_ = 0;
  int irHits_ = 0;
};
