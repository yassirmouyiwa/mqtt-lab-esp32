#include <WiFi.h>
#include <Arduino.h>
#include "secrets.h"
#include "timing.h"
#include "wifi_lab.h"

const unsigned long WIFI_RETRY_INTERVAL_MS = 15000;

static unsigned long lastAttempt = 0;
static bool wasConnected = false;

void wifiInit() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);   // la veille WiFi ajoute des centaines de ms de latence
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  lastAttempt = millis();
  Serial.println("WiFi : connexion...");
}

bool wifiUpdate() {
  bool connected = WiFi.status() == WL_CONNECTED;

  if (connected != wasConnected) {
    wasConnected = connected;
    lastAttempt = millis();   // laisse d'abord sa chance a la reconnexion automatique
    if (connected) Serial.printf("WiFi : connecte, IP : %s\n", WiFi.localIP().toString().c_str());
    else           Serial.println("WiFi : connexion perdue");
  }

  if (!connected && due(lastAttempt, WIFI_RETRY_INTERVAL_MS)) {
    Serial.println("WiFi : nouvelle tentative");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASS);
  }
  return connected;
}
