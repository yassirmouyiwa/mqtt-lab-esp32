#include <Arduino.h>
#include "wifi_lab.h"
#include "mqtt_lab.h"
#include "station.h"
#include "telemetry.h"

void setup() {
  Serial.begin(115200);
  Serial.println("Demarrage");
  stationInit();
  wifiInit();
  mqttInit();
}

void loop() {
  stationUpdate();   // toujours : l'alarme ne doit pas dependre du reseau
  if (wifiUpdate()) {
    mqttUpdate();
    telemetryUpdate();
  }
}
