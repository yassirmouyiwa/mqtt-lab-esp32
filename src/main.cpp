#include <Arduino.h>
#include <WiFi.h>
#include "wifi_lab.h"
#include "mqtt_lab.h"
#include "telemetry.h"

const unsigned long WIFI_RETRY_INTERVAL_MS = 10000;

void setup() {
  Serial.begin(115200);
  Serial.println("Demarrage");
  connectWiFi();
  mqttInit();
}


void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    mqttUpdate();
    telemetryUpdate();
  } else {
    Serial.println("Non connecte, nouvelle tentative");
    if (!connectWiFi()) {
      delay(WIFI_RETRY_INTERVAL_MS);
    }
  }
}