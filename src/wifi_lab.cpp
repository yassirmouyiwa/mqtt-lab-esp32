#include <WiFi.h>
#include <Arduino.h>
#include "secrets.h"
#include "wifi_lab.h"

const unsigned long WIFI_TIMEOUT_MS = 15000;

bool connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.print("Connexion");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_TIMEOUT_MS) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Connected successfully, IP : ");
    Serial.println(WiFi.localIP());
    return true;
  }

  Serial.print("Echec apres ");
  Serial.print(WIFI_TIMEOUT_MS / 1000);
  Serial.println(" s");
  return false;
}