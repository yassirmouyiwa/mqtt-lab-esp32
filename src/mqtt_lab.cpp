#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <stdarg.h>
#include "mqtt_lab.h"
#include "secrets.h"

// ---------- Journal (Serial) ----------
// 1 = erreurs | 2 = + evenements (connexion, commandes, LED) | 3 = + telemetrie
#define LOG_LEVEL 2

static void logLine(int level, const char* tag, const char* fmt, ...) {
  if (level > LOG_LEVEL) return;
  char msg[96];
  va_list args;
  va_start(args, fmt);
  vsnprintf(msg, sizeof(msg), fmt, args);   // tronque si trop long : pas de debordement
  va_end(args);
  Serial.printf("%8lu | %-4s | %s\n", millis(), tag, msg);
}

#define LOG_ERR(...)       logLine(1, "ERR", __VA_ARGS__)
#define LOG_INFO(tag, ...) logLine(2, tag, __VA_ARGS__)
#define LOG_DBG(tag, ...)  logLine(3, tag, __VA_ARGS__)

// ---------- Configuration ----------
const unsigned long MQTT_RETRY_INTERVAL_MS = 10000;
static unsigned long lastBrokerAttempt = 0;

const IPAddress BROKER_IP(BROKER_ADDR);   // defini dans secrets.h
const uint16_t  BROKER_PORT = 1883;

static const char*   TOPIC_CMD_LED   = "lab/esp32/cmd/led";
static const char*   TOPIC_STATE_LED = "lab/esp32/state/led";
static const size_t  CMD_MAX_LEN     = 16;   // '\0' inclus
static const uint8_t PIN_LED         = 4;

static bool ledOn = false;

static WiFiClient wiClient;
static PubSubClient client(wiClient);

// ---------- LED ----------
static void setLed(bool on) {
  ledOn = on;
  digitalWrite(PIN_LED, on ? HIGH : LOW);
}

// Publie l'etat reel de la LED, en retained
static void publishLedState() {
  const char* s = ledOn ? "on" : "off";
  if (client.publish(TOPIC_STATE_LED, s, true)) {
    LOG_INFO("TX", "%s = %s (retained)", TOPIC_STATE_LED, s);
  } else {
    LOG_ERR("publish echoue : %s", TOPIC_STATE_LED);
  }
}

// ---------- Reception ----------
static void onMessage(char* topic, byte* payload, unsigned int length) {
  if (length >= CMD_MAX_LEN) {
    LOG_ERR("RX %s : payload trop long (%u octets), ignore", topic, length);
    return;
  }

  char buf[CMD_MAX_LEN];
  memcpy(buf, payload, length);
  buf[length] = '\0';
  LOG_INFO("RX", "%s = \"%s\"", topic, buf);

  if (strcmp(buf, "on") == 0) {
    setLed(true);
  } else if (strcmp(buf, "off") == 0) {
    setLed(false);
  } else {
    LOG_ERR("commande LED inconnue : \"%s\"", buf);
    return;
  }

  LOG_INFO("LED", "%s", ledOn ? "ON" : "OFF");
  publishLedState();   // ATTENTION : apres cet appel, topic et payload ne sont plus fiables
}

// ---------- Connexion ----------
static bool connectBroker() {
  if (!client.connect("esp32-s3-01")) {
    LOG_ERR("connexion broker echouee, state = %d", client.state());
    return false;
  }
  LOG_INFO("MQTT", "connecte a %s:%u", BROKER_IP.toString().c_str(), BROKER_PORT);

  // Session propre : on se reabonne a chaque connexion
  if (!client.subscribe(TOPIC_CMD_LED)) {
    LOG_ERR("subscribe echoue : %s", TOPIC_CMD_LED);
    client.disconnect();
    return false;
  }
  LOG_INFO("MQTT", "abonne a %s", TOPIC_CMD_LED);

  publishLedState();   // l'etat reel apres chaque (re)connexion
  return true;
}

// ---------- API publique ----------
bool mqttPublish(const char* topic, const char* payload) {
  if (!client.connected()) {
    LOG_DBG("TX", "%s ignore : broker non connecte", topic);
    return false;
  }
  if (!client.publish(topic, payload)) {
    LOG_ERR("publish echoue : %s", topic);
    return false;
  }
  LOG_DBG("TX", "%s = %s", topic, payload);
  return true;
}

void mqttInit() {
  pinMode(PIN_LED, OUTPUT);
  setLed(false);                     // etat connu au demarrage
  client.setServer(BROKER_IP, BROKER_PORT);
  client.setCallback(onMessage);
  connectBroker();
}

void mqttUpdate() {
  if (!client.connected()) {
    if (millis() - lastBrokerAttempt >= MQTT_RETRY_INTERVAL_MS) {
      lastBrokerAttempt = millis();
      connectBroker();
    }
  } else {
    client.loop();
  }
}