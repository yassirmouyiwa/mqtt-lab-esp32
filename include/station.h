#pragma once

void stationInit();
void stationUpdate();   // doit tourner meme sans WiFi ni broker

// Commandes recues par MQTT. false = commande invalide.
bool stationCmdAlarm(const char* arg);       // "arm" | "disarm"
bool stationCmdThreshold(const char* arg);   // en cm
void stationCmdMessage(const char* text);    // affiche sur le LCD
