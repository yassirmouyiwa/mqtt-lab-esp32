#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <stdarg.h>
#include "config.h"
#include "mqtt_lab.h"
#include "secrets.h"
#include "station.h"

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
// Assez pour un WiFi lent, sans figer longtemps l'alarme (attentes bloquantes)
const uint32_t TCP_TIMEOUT_S  = 2;
const uint32_t TLS_TIMEOUT_S  = 3;
const uint16_t MQTT_TIMEOUT_S = 2;
static unsigned long lastBrokerAttempt = 0;
static bool          firstAttempt = true;
static unsigned long session = 0;

#if !defined(MQTT_USER) || !defined(MQTT_CA_CERT)
#error "Identifiants ou certificat absents de secrets.h : lancer d'abord bash outils/activer-tls.sh"
#endif

const IPAddress BROKER_IP(BROKER_ADDR);   // defini dans secrets.h
const uint16_t  BROKER_PORT = 8883;       // MQTT dans TLS
// Nom attendu dans le certificat. Il n'est pas resolu : la connexion se fait par l'IP.
static const char* BROKER_NAME = "mqtt-lab";

static const char*   TOPIC_CMD_LED   = "lab/esp32/cmd/led";
static const char*   TOPIC_STATE_LED = "lab/esp32/state/led";
static const char*   TOPIC_CMD_ALL       = "lab/esp32/cmd/#";
static const char*   TOPIC_CMD_ALARM     = "lab/esp32/cmd/alarm";
static const char*   TOPIC_CMD_THRESHOLD = "lab/esp32/cmd/threshold";
static const char*   TOPIC_CMD_MESSAGE   = "lab/esp32/cmd/message";
static const char*   TOPIC_ONLINE        = "lab/esp32/state/online";
static const size_t  CMD_MAX_LEN     = 33;   // '\0' inclus : 2 lignes de LCD

static bool ledOn = false;

static WiFiClientSecure wiClient;
static PubSubClient client(wiClient);

// ---------- LED ----------
static void setLed(bool on) {
  ledOn = on;
  digitalWrite(PIN_LED_CMD, on ? HIGH : LOW);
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

  if (strcmp(topic, TOPIC_CMD_ALARM) == 0) {
    if (!stationCmdAlarm(buf)) LOG_ERR("commande alarme inconnue : \"%s\"", buf);
    return;
  }
  if (strcmp(topic, TOPIC_CMD_THRESHOLD) == 0) {
    if (!stationCmdThreshold(buf)) LOG_ERR("seuil invalide : \"%s\"", buf);
    return;
  }
  if (strcmp(topic, TOPIC_CMD_MESSAGE) == 0) {
    stationCmdMessage(buf);
    return;
  }
  if (strcmp(topic, TOPIC_CMD_LED) != 0) {
    LOG_ERR("topic inconnu : %s", topic);
    return;
  }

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
  // Ouvre la connexion TLS nous-memes ; PubSubClient la reutilise. Le certificat du broker est
  // verifie ici : en cas d'echec on s'arrete AVANT d'envoyer le mot de passe.
  unsigned long t0 = millis();
  if (!wiClient.connect(BROKER_IP, BROKER_PORT, BROKER_NAME, MQTT_CA_CERT, nullptr, nullptr)) {
    char err[64] = "";
    wiClient.lastError(err, sizeof(err));
    LOG_ERR("TLS vers %s:%u : %s", BROKER_IP.toString().c_str(), BROKER_PORT, err[0] ? err : "injoignable");
    wiClient.stop();
    return false;
  }
  LOG_INFO("TLS", "certificat du broker verifie (%lu ms)", millis() - t0);
  // Last Will : le broker publie "0" a notre place si la carte disparait
  if (!client.connect("esp32-s3-01", MQTT_USER, MQTT_PASS, TOPIC_ONLINE, 0, true, "0")) {
    LOG_ERR("connexion broker echouee, state = %d", client.state());
    return false;
  }
  LOG_INFO("MQTT", "connecte a %s:%u", BROKER_IP.toString().c_str(), BROKER_PORT);

  // Session propre : on se reabonne a chaque connexion
  if (!client.subscribe(TOPIC_CMD_ALL)) {
    LOG_ERR("subscribe echoue : %s", TOPIC_CMD_ALL);
    client.disconnect();
    return false;
  }
  LOG_INFO("MQTT", "abonne a %s", TOPIC_CMD_ALL);

  session++;
  client.publish(TOPIC_ONLINE, "1", true);
  publishLedState();   // l'etat reel apres chaque (re)connexion
  return true;
}

// ---------- API publique ----------
bool mqttConnected() { return client.connected(); }

unsigned long mqttSession() { return session; }

bool mqttPublish(const char* topic, const char* payload, bool retained) {
  if (!client.connected()) {
    LOG_DBG("TX", "%s ignore : broker non connecte", topic);
    return false;
  }
  if (!client.publish(topic, payload, retained)) {
    LOG_ERR("publish echoue : %s", topic);
    return false;
  }
  LOG_DBG("TX", "%s = %s", topic, payload);
  return true;
}

void mqttInit() {
  pinMode(PIN_LED_CMD, OUTPUT);
  setLed(false);                     // etat connu au demarrage
  wiClient.setTimeout(TCP_TIMEOUT_S);
  wiClient.setHandshakeTimeout(TLS_TIMEOUT_S);
  client.setServer(BROKER_IP, BROKER_PORT);
  client.setSocketTimeout(MQTT_TIMEOUT_S);
  client.setCallback(onMessage);
}

void mqttUpdate() {
  if (!client.connected()) {
    if (firstAttempt || millis() - lastBrokerAttempt >= MQTT_RETRY_INTERVAL_MS) {
      firstAttempt = false;
      connectBroker();
      lastBrokerAttempt = millis();
    }
  } else {
    client.loop();
  }
}