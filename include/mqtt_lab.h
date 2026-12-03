#pragma once

void mqttInit();
void mqttUpdate();
bool mqttPublish(const char* topic, const char* payload);
