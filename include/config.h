#pragma once
#include <stdint.h>

// ---------- Materiel branche ----------
// Mettre 0 pour tout ce qui n'est pas encore cable : une entree en l'air donne
// des valeurs aleatoires (surtout le joystick).
#define HAS_ULTRASON  1
#define HAS_IR        1
#define HAS_JOYSTICK  0
// 1 = l'axe VRy du joystick est en panne : seul VRx (broche 4) est lu, il change de page
#define JOY_ONE_AXIS  1
#define HAS_BUZZER    1
#define HAS_LCD       1

// ---------- Broches (ESP32-S3) ----------
// Toutes du meme cote de la carte : l'autre cote est inaccessible sur la plaque.
// A eviter : 0/3/45/46 (demarrage), 19/20 (USB), 26-37 (flash/PSRAM), 43/44 (Serial)
const uint8_t PIN_LED_CMD    = 5;    // LED pilotee par MQTT
const uint8_t PIN_LED_VERTE  = 14;
const uint8_t PIN_LED_JAUNE  = 12;
const uint8_t PIN_LED_ROUGE  = 13;

const uint8_t PIN_JOY_X      = 7;    // ADC1 : l'ADC2 est inutilisable avec le WiFi
const uint8_t PIN_JOY_Y      = 4;    // X et Y croises : joystick tenu tourne d'un quart de tour
const uint8_t PIN_JOY_SW     = 6;

const uint8_t PIN_TRIG       = 15;
const uint8_t PIN_ECHO       = 16;   // direct car HC-SR04 alimente en 3V3 ; en 5 V : pont diviseur !
const uint8_t PIN_IR         = 17;
const uint8_t PIN_BUZZER     = 18;

// LCD, via le module I2C colle au dos : SDA et SCL sur n'importe quelles broches
// de cette liste, dans n'importe quel ordre. Elles sont detectees toutes seules.
const uint8_t LCD_PINS[]     = {10, 11, 9, 8};
