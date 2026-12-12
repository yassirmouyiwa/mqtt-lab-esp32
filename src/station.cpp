#include <Arduino.h>
#include <WiFi.h>
#include "alarm.h"
#include "config.h"
#include "display.h"
#include "indicators.h"
#include "joystick.h"
#include "mqtt_lab.h"
#include "sensors.h"
#include "station.h"
#include "timing.h"

static const unsigned long MEASURE_INTERVAL_MS = 100;   // > 60 ms : evite l'echo precedent
static const unsigned long DISPLAY_INTERVAL_MS = 200;
static const int THRESHOLD_STEP = 5;
static const unsigned long MESSAGE_DURATION_MS = 10000;

static const char* TOPIC_STATE_ALARM     = "lab/esp32/state/alarm";
static const char* TOPIC_STATE_THRESHOLD = "lab/esp32/state/threshold";
static const char* TOPIC_EVENT           = "lab/esp32/event";
static const char* TOPIC_DISTANCE        = "lab/esp32/distance";
static const char* TOPIC_IR              = "lab/esp32/ir";

enum Page { PAGE_ALARM, PAGE_NETWORK, PAGE_MESSAGE, PAGE_COUNT };

static Alarm alarmLogic;
static int   distanceCm = -1;
static bool  irDetected = false;
static int   page = PAGE_ALARM;
static char  message[33] = "(aucun message)";

static unsigned long messageSince = 0;
static unsigned long lastMeasure = 0;
static unsigned long lastDisplay = 0;
static unsigned long lastSensorTx = 0;

// ---------- Commandes ----------
bool stationCmdAlarm(const char* arg) {
  if (strcmp(arg, "arm") == 0)    { alarmLogic.arm(millis()); page = PAGE_ALARM; return true; }
  if (strcmp(arg, "disarm") == 0) { alarmLogic.disarm();      page = PAGE_ALARM; return true; }
  return false;
}

bool stationCmdThreshold(const char* arg) {
  char* end;
  long cm = strtol(arg, &end, 10);
  if (end == arg || *end != '\0') return false;
  return alarmLogic.setThreshold((int)cm);
}

void stationCmdMessage(const char* text) {
  size_t i = 0;
  for (; text[i] && i < sizeof(message) - 1; i++) {
    // Le LCD ne connait que l'ASCII (pas d'accents)
    message[i] = (text[i] >= 32 && text[i] < 127) ? text[i] : '?';
  }
  message[i] = '\0';
  page = PAGE_MESSAGE;
  messageSince = millis();
}

// ---------- Joystick ----------
static void handleJoystick() {
  switch (joystickPoll()) {
    case JoyEvent::Click:
      if (alarmLogic.state() == AlarmState::Disarmed) alarmLogic.arm(millis());
      else alarmLogic.disarm();
      page = PAGE_ALARM;
      break;
    case JoyEvent::Right: page = (page + 1) % PAGE_COUNT; break;
    case JoyEvent::Left:  page = (page + PAGE_COUNT - 1) % PAGE_COUNT; break;
    case JoyEvent::Up:    alarmLogic.setThreshold(alarmLogic.threshold() + THRESHOLD_STEP); break;
    case JoyEvent::Down:  alarmLogic.setThreshold(alarmLogic.threshold() - THRESHOLD_STEP); break;
    case JoyEvent::None:  break;
  }
}

// ---------- LCD ----------
static void refreshDisplay() {
  char l1[40], l2[40];

  if (alarmLogic.state() == AlarmState::Triggered) {   // prioritaire sur toutes les pages
    if (alarmLogic.source() == AlarmSource::Distance)
      snprintf(l2, sizeof(l2), "Distance: %d cm", alarmLogic.triggerDistance());
    else
      snprintf(l2, sizeof(l2), "Capteur IR");
    displayShow("!! INTRUSION !!", l2);
    return;
  }

#if !HAS_JOYSTICK
  // Pas de joystick pour revenir en arriere : le message s'efface tout seul
  if (page == PAGE_MESSAGE && millis() - messageSince >= MESSAGE_DURATION_MS) page = PAGE_ALARM;
#endif

  switch (page) {
    case PAGE_NETWORK:
      if (WiFi.status() == WL_CONNECTED) {
        snprintf(l1, sizeof(l1), "%s", WiFi.localIP().toString().c_str());
        snprintf(l2, sizeof(l2), "MQTT:%s %ddBm", mqttConnected() ? "OK" : "--", (int)WiFi.RSSI());
      } else {
        snprintf(l1, sizeof(l1), "WiFi deconnecte");
        snprintf(l2, sizeof(l2), "MQTT:--");
      }
      break;

    case PAGE_MESSAGE:
      snprintf(l1, sizeof(l1), "%.16s", message);
      snprintf(l2, sizeof(l2), "%s", strlen(message) > 16 ? message + 16 : "");
      break;

    default:
      if (alarmLogic.state() == AlarmState::Arming)
        snprintf(l1, sizeof(l1), "Armement... %d", alarmLogic.armingSecondsLeft(millis()));
      else
        snprintf(l1, sizeof(l1), "%s", alarmLogic.state() == AlarmState::Armed ? "ARMEE" : "Desarmee");
      if (distanceCm >= 0)
        snprintf(l2, sizeof(l2), "D:%dcm S:%dcm", distanceCm, alarmLogic.threshold());
      else
        snprintf(l2, sizeof(l2), "D:--- S:%dcm", alarmLogic.threshold());
  }
  displayShow(l1, l2);
}

// ---------- MQTT ----------
// Chaque valeur est republiee quand elle change et a chaque nouvelle session.
// Elle n'est marquee envoyee que si la publication a reussi : rien ne se perd hors ligne.
static void publishChanges() {
  static AlarmState seenState = AlarmState::Disarmed;
  static bool eventPending = false;
  static char event[80];

  static unsigned long session = 0;
  static int sentState = -1;
  static int sentThreshold = -1;

  AlarmState state = alarmLogic.state();
  if (state != seenState) {
    Serial.printf("%8lu | ALRM | %s -> %s\n", millis(), alarmStateName(seenState), alarmStateName(state));
    if (state == AlarmState::Triggered) {
      snprintf(event, sizeof(event), "{\"type\":\"intrusion\",\"source\":\"%s\",\"distance_cm\":%d}",
               alarmSourceName(alarmLogic.source()), alarmLogic.triggerDistance());
      eventPending = true;
    }
    seenState = state;
  }

  if (!mqttConnected()) return;
  if (session != mqttSession()) {
    session = mqttSession();
    sentState = sentThreshold = -1;
  }

  if (sentState != (int)state && mqttPublish(TOPIC_STATE_ALARM, alarmStateName(state), true)) {
    sentState = (int)state;
  }
  if (sentThreshold != alarmLogic.threshold()) {
    char buf[8];
    snprintf(buf, sizeof(buf), "%d", alarmLogic.threshold());
    if (mqttPublish(TOPIC_STATE_THRESHOLD, buf, true)) sentThreshold = alarmLogic.threshold();
  }
  if (eventPending && mqttPublish(TOPIC_EVENT, event)) eventPending = false;

  if (due(lastSensorTx, 1000)) {
    char buf[8];
    snprintf(buf, sizeof(buf), "%d", distanceCm);
    mqttPublish(TOPIC_DISTANCE, buf);
    mqttPublish(TOPIC_IR, irDetected ? "1" : "0");
  }
}

// ---------- API publique ----------
void stationInit() {
  sensorsInit();
  joystickInit();
  indicatorsInit();
  displayInit();
  displayShow("Station MQTT", "Demarrage...");
}

void stationUpdate() {
  handleJoystick();

  if (due(lastMeasure, MEASURE_INTERVAL_MS)) {
    distanceCm = readDistanceCm();
    irDetected = readIrDetected();
    alarmLogic.update(millis(), distanceCm, irDetected);
  }

  indicatorsUpdate(alarmLogic.state());
  if (due(lastDisplay, DISPLAY_INTERVAL_MS)) refreshDisplay();
  publishChanges();
}
