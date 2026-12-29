// Dotyk XPT2046 na CYD (vlastní SPI, čtení dotazováním – bez pinu IRQ, ten na některých deskách nefunguje).
// Pokud je v NVS uložená kalibrace z projektu cyd-flight-radar (jmenný prostor "touch",
// klíč "k"), použije se; jinak typické hodnoty. Tlačítka jsou velká, přesnost netřeba.
//
// Odrušení (napájení ze step-upu umí dotyk "rozhodit"):
//  - dotyk platí jen při dostatečném přítlaku ve 2 po sobě jdoucích čteních,
//  - prvních TOUCH_BOOT_MS po zapnutí se dotyky ignorují,
//  - stisk musí trvat aspoň TOUCH_MIN_MS, krátký stisk = TAP, dlouhý = LONG.

#include <SPI.h>
#include <XPT2046_Touchscreen.h>
#include <Preferences.h>
#include "config.h"
#include "touch.h"

#define XPT_MOSI 32
#define XPT_MISO 39
#define XPT_CLK 25
#define XPT_CS 33
#define Z_MIN 500         // minimální přítlak (šum z napájení dává nízké a skákající hodnoty)
#define XY_STABLE 250     // max. skok souřadnic mezi čteními (surové jednotky) – šum skáče, prst ne
#define TOUCH_DEBUG 1     // 1 = vypisovat surové hodnoty dotyku do sériové linky
#define TOUCH_BOOT_MS 1500
#define TOUCH_MIN_MS 40
#define TOUCH_LONG_MS 1000

static SPIClass tspi(VSPI);
static XPT2046_Touchscreen ts(XPT_CS);
static float K[6];

void touchBegin() {
  tspi.begin(XPT_CLK, XPT_MISO, XPT_MOSI, XPT_CS);
  ts.begin(tspi);
  ts.setRotation(1);
  Preferences prefs;
  prefs.begin("touch", true);
  bool ok = prefs.getBytesLength("k") == sizeof(K) && prefs.getBytes("k", K, sizeof(K)) == sizeof(K);
  prefs.end();
  if (!ok) {
    K[0] = 320.0f / 3500; K[1] = 0; K[2] = -200 * K[0];
    K[3] = 0; K[4] = 240.0f / 3560; K[5] = -240 * K[4];
  }
}

static void mapPoint(const TS_Point &p, int &x, int &y) {
  x = constrain(lroundf(K[0] * p.x + K[1] * p.y + K[2]), 0, SCREEN_W - 1);
  y = constrain(lroundf(K[3] * p.x + K[4] * p.y + K[5]), 0, SCREEN_H - 1);
  if (SCREEN_FLIP) { x = SCREEN_W - 1 - x; y = SCREEN_H - 1 - y; }
}

TouchEvent touchPoll(int &x, int &y) {
  static bool down = false, fired = false;
  static uint32_t tDown = 0;
  static int px = 0, py = 0;

  static uint8_t hits = 0;
  static uint32_t lastRaw = 0;
  static int16_t lx = -10000, ly = -10000;
  TS_Point p = ts.getPoint();
  // platné čtení = dost silný přítlak A poloha blízko předchozího čtení (šum má náhodné x/y)
  bool stable = abs(p.x - lx) < XY_STABLE && abs(p.y - ly) < XY_STABLE;
  bool raw = p.z >= Z_MIN && p.z < 4000 && stable;
  if (p.z >= Z_MIN) { lx = p.x; ly = p.y; } else { lx = ly = -10000; }
#if TOUCH_DEBUG
  static uint32_t lastDbg = 0;
  if (p.z > 100 && millis() - lastDbg > 200) {
    lastDbg = millis();
    Serial.printf("[touch] x=%d y=%d z=%d %s\n", p.x, p.y, p.z, raw ? "OK" : "-");
  }
#endif
  hits = raw ? (hits < 3 ? hits + 1 : 3) : 0;
  if (raw) lastRaw = millis();
  // stisk = 2 platná čtení po sobě; puštění až po 80 ms bez platného čtení (krátké výpadky nevadí)
  bool now = down ? (millis() - lastRaw < 80) : (hits >= 2);
  if (millis() < TOUCH_BOOT_MS) { down = now; fired = true; return TOUCH_NONE; }

  uint32_t t = millis();
  if (now && !down) {            // začátek stisku
    down = true; fired = false; tDown = t;
    mapPoint(p, px, py);
    return TOUCH_NONE;
  }
  if (now && down) {             // drží – souřadnice z ustáleného čtení
    if (raw) mapPoint(p, px, py);
    if (!fired && t - tDown >= TOUCH_LONG_MS) {
      fired = true;
      x = px; y = py;
      return TOUCH_LONG;
    }
    return TOUCH_NONE;
  }
  if (!now && down) {            // puštěno
    down = false;
    if (!fired && t - tDown >= TOUCH_MIN_MS) {
      fired = true;
      x = px; y = py;
      return TOUCH_TAP;
    }
  }
  return TOUCH_NONE;
}
