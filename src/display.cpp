#include <Arduino.h>
#include "config.h"
#include "display.h"
#include "timing.h"

#if HAS_LCD
#include <Wire.h>
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>

static const int COLS = 16;

static const unsigned long RETRY_INTERVAL_MS = 3000;

static hd44780_I2Cexp lcd;   // adresse et brochage du module detectes tout seuls
static bool lcdReady = false;
static uint8_t lcdAddr = 0;
static char shown[2][COLS + 1];

// Le module I2C tire SDA et SCL vers le haut, plus fort que notre pull-down interne :
// une broche lue a 1 est donc bien reliee a un fil du LCD.
static bool wirePresent(uint8_t pin) {
  pinMode(pin, INPUT_PULLDOWN);
  delayMicroseconds(50);
  bool high = digitalRead(pin) == HIGH;
  pinMode(pin, INPUT);
  return high;
}

// PCF8574 : 0x20-0x27, PCF8574A : 0x38-0x3F. Renvoie 0 si rien ne repond.
static uint8_t scanBus(uint8_t sda, uint8_t scl) {
  // Une ligne bloquee a 0 ferait attendre chaque essai : inutile de scanner
  pinMode(sda, INPUT_PULLUP);
  pinMode(scl, INPUT_PULLUP);
  delayMicroseconds(50);
  if (digitalRead(sda) == LOW || digitalRead(scl) == LOW) return 0;

  Wire.begin(sda, scl);
  for (int i = 0; i < 16; i++) {
    uint8_t addr = i < 8 ? 0x20 + i : 0x30 + i;
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) return addr;
  }
  Wire.end();
  return 0;
}

// N'affiche que les changements, pour ne pas noyer le moniteur serie
static void printWires(const uint8_t* wires, int count) {
  static char last[40] = "?";
  char now[40] = "";
  for (int i = 0; i < count; i++) {
    size_t len = strlen(now);
    snprintf(now + len, sizeof(now) - len, " %u", wires[i]);
  }
  if (strcmp(now, last) == 0) return;
  strcpy(last, now);
  Serial.printf("LCD  : INTROUVABLE | %d fil(s) sur 2, vu(s) sur :%s\n", count, count ? now : " aucune broche");
}

static void startLcd(uint8_t addr, uint8_t sda, uint8_t scl) {
  Serial.printf("LCD  : trouve a l'adresse 0x%02X (SDA=%u, SCL=%u)\n", addr, sda, scl);
  int status = lcd.begin(COLS, 2);
  if (status != 0) {
    Serial.printf("LCD  : echec d'initialisation (%d)\n", status);
    Wire.end();
    return;
  }
  lcd.backlight();
  memset(shown, 0, sizeof(shown));   // force la reecriture complete
  lcdAddr = addr;
  lcdReady = true;
}

static void detectLcd() {
  uint8_t wires[sizeof(LCD_PINS)];
  int count = 0;
  for (uint8_t pin : LCD_PINS) {
    if (wirePresent(pin)) wires[count++] = pin;
  }
  for (int a = 0; a < count; a++) {
    for (int b = 0; b < count; b++) {
      if (a == b) continue;
      uint8_t addr = scanBus(wires[a], wires[b]);
      if (addr) {
        startLcd(addr, wires[a], wires[b]);
        return;
      }
    }
  }
  printWires(wires, count);
}

// Un fil peut lacher en cours de route : sans ce controle, l'ecran resterait fige
static void checkLcd() {
  Wire.beginTransmission(lcdAddr);
  if (Wire.endTransmission() == 0) return;
  Serial.println("LCD  : CONTACT PERDU, nouvelle recherche");
  Wire.end();
  lcdReady = false;
}

void displayInit() { detectLcd(); }

static void showLine(int row, const char* text) {
  char padded[COLS + 1];
  snprintf(padded, sizeof(padded), "%-16.16s", text);
  if (strcmp(padded, shown[row]) == 0) return;
  strcpy(shown[row], padded);
  lcd.setCursor(0, row);
  lcd.print(padded);
}

void displayShow(const char* line1, const char* line2) {
  static unsigned long lastCheck = 0;
  if (due(lastCheck, RETRY_INTERVAL_MS)) {
    if (lcdReady) checkLcd();
    if (!lcdReady) detectLcd();
  }
  if (!lcdReady) return;
  showLine(0, line1);
  showLine(1, line2);
}
#else
void displayInit() {}
void displayShow(const char*, const char*) {}
#endif
