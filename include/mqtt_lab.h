#pragma once

void mqttInit();
void mqttUpdate();
bool mqttConnected();
unsigned long mqttSession();   // change a chaque (re)connexion au broker
bool mqttPublish(const char* topic, const char* payload, bool retained = false);
