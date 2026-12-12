#include <Arduino.h>
#include <WiFi.h>
#include "telemetry.h"
#include "mqtt_lab.h"
#include "timing.h"

static const char* TOPIC_UPTIME = "lab/esp32/uptime";
static const char* TOPIC_RSSI   = "lab/esp32/rssi";
static const char* TOPIC_HEAP   = "lab/esp32/heap";

static unsigned long lastUptime = 0;
static unsigned long lastRssi   = 0;
static unsigned long lastHeap   = 0;

void telemetryUpdate() {
  char buf[16];

  if (due(lastUptime, 1000)) {
    snprintf(buf, sizeof(buf), "%lu", millis() / 1000);
    mqttPublish(TOPIC_UPTIME, buf);
  }

  if (due(lastRssi, 5000)) {
    snprintf(buf, sizeof(buf), "%d", WiFi.RSSI());
    mqttPublish(TOPIC_RSSI, buf);
  }

  if (due(lastHeap, 10000)) {
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)ESP.getFreeHeap());
    mqttPublish(TOPIC_HEAP, buf);
  }
}