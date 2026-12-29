// Bezkontaktní tester směru otáčení 3f motorů
// CYD ESP32-2432S028 + QMC5883P v horní hraně nad displejem.
//
// Ovládání (dotykem):
//   [Měřím z]   – VENTILÁTOR (zadní čelo, kryt ventilátoru) / HŘÍDEL (přední čelo u hřídele)
//   [DRŽET]     – zmrazí poslední platný výsledek
//   [Polarita]  – otočí vyhodnocení (jednorázová kalibrace na motoru se známým směrem)
// Výsledek se vždy udává při pohledu na konec hřídele (ČSN EN 60034-8).

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <Preferences.h>
#include "config.h"
#include "mag.h"
#include "touch.h"
#include "battery.h"
#include "ota.h"
#if __has_include("wifi_secrets.h")
#include "wifi_secrets.h"
#else
#include "wifi_secrets.example.h"   // vlastní wifi_secrets.h chybí → výchozí hodnoty
#endif

#define EMBED(n) extern const uint8_t _binary_data_##n##_start[];
EMBED(font_big_vlw) EMBED(font_med_vlw) EMBED(font_small_vlw) EMBED(font_tiny_vlw)
enum { F_BIG, F_MED, F_SMALL, F_TINY };
static const uint8_t *const FONTS[] = {_binary_data_font_big_vlw_start, _binary_data_font_med_vlw_start,
                                       _binary_data_font_small_vlw_start, _binary_data_font_tiny_vlw_start};

// barvy
#define C_BG 0x0841      // téměř černá
#define C_PANEL 0x18E3
#define C_TEXT TFT_WHITE
#define C_DIM 0x8410
#define C_CW 0x2FE6      // zelená
#define C_CCW 0xFD20     // oranžová
#define C_WARN 0xFBE0
#define C_ERR 0xF9E7
#define C_BTN 0x2945
#define C_BTN_ON 0x3B5F

static const int HDR_H = 40;   // dvouřádková hlavička
static const int MAIN_Y = HDR_H, MAIN_H = 152;
static const int BTN_Y = MAIN_Y + MAIN_H, BTN_H = SCREEN_H - BTN_Y;

TFT_eSPI tft;
static TFT_eSprite spr(&tft);   // hlavní plocha 320x164
static TFT_eSprite bar(&tft);   // hlavička / tlačítka 320x48

// nastavení
static bool sideShaft = false;  // false = měřím ze strany ventilátoru
static bool invert = false;
static bool hold = false;
static bool autoHeld = false;   // zobrazuje se poslední výsledek po oddálení od motoru
static uint32_t hintUntil = 0;
static float batV = 4.2f;        // napětí článku (aktualizuje se v loop)   // do kdy ukazovat nápovědu "podrž 1 s"
static Preferences prefs;

// ---------- práce s fonty v jednotlivých sprite ----------
static int sprFont = -1, barFont = -1;
static void useFont(TFT_eSprite &s, int &cur, int f) {
  if (cur == f) return;
  s.unloadFont();
  s.loadFont(FONTS[f]);
  cur = f;
}
static void text(TFT_eSprite &s, int &cur, const char *t, int x, int y, int f, uint16_t fg, uint16_t bg,
                 uint8_t datum = TL_DATUM) {
  useFont(s, cur, f);
  s.setTextDatum(datum);
  s.setTextColor(fg, bg);
  s.drawString(t, x, y);
}
#define STXT(...) text(spr, sprFont, __VA_ARGS__)
#define BTXT(...) text(bar, barFont, __VA_ARGS__)

// ---------- vyhodnocení ----------
struct View {
  int dir;          // +1 = DOPRAVA (CW), -1 = DOLEVA (CCW), 0 = nic
  int state;        // 0 OK, 1 slabý signál, 2 nejasné pole, 3 bez senzoru, 4 čekám, 5 pohyb
  MagResult m;
  bool far;         // pole slabší než AMP_NEAR_UT → výsledek jen orientační
};

static View evaluate(const MagResult &m) {
  View v{0, 0, m, false};
  if (m.seq == 0) { v.state = 4; return v; }
  if (!m.sensorOk) { v.state = 3; return v; }
  if (m.moving) { v.state = 5; return v; }
  if (m.ampUT < AMP_MIN_UT) { v.state = 1; return v; }
  if (m.conf < CONF_MIN || (!m.lockin && (m.freq < FREQ_MIN || m.freq > FREQ_MAX))) { v.state = 2; return v; }
  // rot > 0: vektor se točí proti směru hodinových ručiček při pohledu na součástkovou
  // stranu čipu. Modul stojí zády k horní hraně, součástková strana míří k displeji/obsluze (od motoru), takže
  // je to směr, jak ho vidíš ty z místa, kde měříš (displej je k tobě).
  int seen = m.rot > 0 ? -1 : +1;           // -1 = CCW, +1 = CW z pohledu obsluhy
  int shaftView = sideShaft ? seen : -seen;  // z druhého konce motoru je směr opačný
  v.dir = invert ? -shaftView : shaftView;
  v.far = false;   // šedý "orientační" stav zrušen – slabé pole = Slabý signál
  return v;
}

// ---------- kreslení ----------
static void drawArrow(int cx, int cy, int r, int dir, float spin, uint16_t col) {
  const int th = 11;
  if (dir == 0) {
    spr.drawSmoothArc(cx, cy, r + th / 2, r - th / 2, 0, 360, C_PANEL, C_BG, false);
    STXT("?", cx, cy + 2, F_BIG, C_DIM, C_BG, MC_DATUM);
    return;
  }
  // úhly TFT_eSPI: 0° = dole, roste po směru hodinových ručiček
  int s = ((int)spin % 360 + 360) % 360;
  int e = (s + 280) % 360;
  spr.drawSmoothArc(cx, cy, r + th / 2, r - th / 2, s, e, col, C_BG, true);
  // hrot šipky
  float a = (dir > 0 ? e : s) * DEG_TO_RAD;
  float px = cx - r * sinf(a), py = cy + r * cosf(a);
  float tx = -cosf(a), ty = -sinf(a);      // tečna ve směru rostoucího úhlu (CW)
  if (dir < 0) { tx = -tx; ty = -ty; }
  float nx = -sinf(a), ny = cosf(a);       // radiála
  const float L = 20, W = 15;
  spr.fillTriangle(px + tx * L, py + ty * L, px + nx * W - tx * 4, py + ny * W - ty * 4,
                   px - nx * W - tx * 4, py - ny * W - ty * 4, col);
  spr.fillSmoothCircle(cx, cy, 6, col, C_BG);
}

static void drawMain(const View &v, float spin) {
  spr.fillSprite(C_BG);
  const int cx = 82, cy = 74, r = 54;
  uint16_t col = v.far ? C_DIM : (v.dir > 0 ? C_CW : C_CCW);
  drawArrow(cx, cy, r, v.dir, v.dir ? spin : 0, col);

  const int tx = 156;
  char b[48];
  switch (v.state) {
    case 0:
      STXT(v.dir > 0 ? "DOPRAVA" : "DOLEVA", tx, 6, F_BIG, col, C_BG);
      STXT(v.dir > 0 ? "CW  ↻  po směru" : "CCW  ↺  proti směru", tx, 44, F_SMALL, C_TEXT, C_BG);
      if (v.far) STXT("slabé pole – orientačně", tx, 64, F_TINY, C_WARN, C_BG);
      else STXT("pohled na konec hřídele", tx, 64, F_TINY, C_DIM, C_BG);
      break;
    case 1:
      STXT("Slabý signál", tx, 8, F_MED, C_WARN, C_BG);
      STXT("Miř hranou ⊕ na čelo", tx, 36, F_TINY, C_TEXT, C_BG);
      STXT("motoru do osy hřídele,", tx, 51, F_TINY, C_TEXT, C_BG);
      STXT("motor musí běžet.", tx, 66, F_TINY, C_DIM, C_BG);
      break;
    case 2:
      STXT("Nejasné pole", tx, 8, F_MED, C_WARN, C_BG);
      STXT("Drž v ose hřídele,", tx, 36, F_TINY, C_TEXT, C_BG);
      STXT("zkus 5–20 cm od čela", tx, 51, F_TINY, C_TEXT, C_BG);
      STXT("(těsně u krytu hůř).", tx, 66, F_TINY, C_DIM, C_BG);
      break;
    case 3:
      STXT("Chybí senzor", tx, 8, F_MED, C_ERR, C_BG);
      STXT("Zkontroluj vodiče", tx, 36, F_TINY, C_TEXT, C_BG);
      STXT("ke konektoru CN1.", tx, 51, F_TINY, C_TEXT, C_BG);
      if (v.m.info && v.m.info[0]) STXT(v.m.info, tx, 70, F_TINY, C_DIM, C_BG);
      break;
    case 5:
      STXT("Drž v klidu", tx, 8, F_MED, C_WARN, C_BG);
      STXT("Měřák se hýbe.", tx, 36, F_TINY, C_TEXT, C_BG);
      STXT("Zastav ho v ose", tx, 51, F_TINY, C_TEXT, C_BG);
      STXT("a chvíli nehýbej.", tx, 66, F_TINY, C_TEXT, C_BG);
      break;
    default:
      STXT("Spouštím…", tx, 8, F_MED, C_TEXT, C_BG);
      break;
  }

  if (v.state <= 2) {
    const MagResult &m = v.m;
    int y = 84;
    STXT("Pole", tx, y, F_SMALL, C_DIM, C_BG);
    snprintf(b, sizeof b, "%.1f µT", m.ampUT);
    STXT(b, 312, y, F_SMALL, C_TEXT, C_BG, TR_DATUM);
    y += 19;
    if (m.lockin) {
      STXT("Frekvence", tx, y, F_SMALL, C_DIM, C_BG);
      if (v.state == 1) strcpy(b, "–");
      else snprintf(b, sizeof b, "%.1f Hz", m.freq);
    } else {
      STXT("Frekvence", tx, y, F_SMALL, C_DIM, C_BG);
      if (m.freq > 1) snprintf(b, sizeof b, "%.1f Hz", m.freq);
      else strcpy(b, "–");
    }
    STXT(b, 312, y, F_SMALL, C_TEXT, C_BG, TR_DATUM);
    y += 19;
    STXT("Jistota", tx, y, F_SMALL, C_DIM, C_BG);
    // při slabém signálu je "kruhovost" jen náhodný šum – nezobrazujeme ji
    bool weak = v.state == 1;
    int pc = lroundf(m.conf * 100);
    if (weak) strcpy(b, "–");
    else snprintf(b, sizeof b, "%d %%", pc);
    STXT(b, 312, y, F_SMALL, C_TEXT, C_BG, TR_DATUM);
    y += 21;
    spr.fillRoundRect(tx, y, 156, 8, 4, C_PANEL);
    if (weak) { spr.pushSprite(0, MAIN_Y); return; }
    uint16_t bc = m.conf >= 0.6f ? C_CW : (m.conf >= CONF_MIN ? C_WARN : C_ERR);
    int w = constrain(lroundf(m.conf * 156), 0, 156);
    if (w > 4) spr.fillRoundRect(tx, y, w, 8, 4, bc);
  }
  spr.pushSprite(0, MAIN_Y);
}

static void drawHeader(const View &v) {
  bar.fillSprite(C_PANEL);
  char b[48];
  // 1. řádek: název + ikona baterie
  BTXT("Směr otáčení 1f a 3f motorů", 8, 5, F_SMALL, C_TEXT, C_PANEL);
  float bv = batV;
  bool usb = bv < 2.5f;
  if (!usb) {
    int pc = batteryPercent(bv);
    int x = 278, y = 5;
    uint16_t c = pc > 20 ? C_CW : C_ERR;
    bar.drawRoundRect(x, y, 30, 13, 2, C_TEXT);
    bar.fillRect(x + 30, y + 4, 3, 5, C_TEXT);
    bar.fillRect(x + 2, y + 2, constrain(pc * 26 / 100, 1, 26), 9, c);
  }
  // 2. řádek: senzor a vzorkování | stav držení | napětí baterie
  if (v.m.sensorOk) {
    char rg[8] = "";
    if (v.m.rangeG > 2) snprintf(rg, sizeof rg, " %dG", v.m.rangeG);
    snprintf(b, sizeof b, "%.0f vz/s%s  %s", v.m.fs, rg, v.m.chip ? v.m.chip : "");
    BTXT(b, 8, 24, F_TINY, C_DIM, C_PANEL);
  }
  bool lowBat = bv > 2.5f && bv < BAT_WARN_V;
  if (lowBat && (millis() / 1000) % 2) BTXT("NABÍJET!", 222, 24, F_TINY, C_ERR, C_PANEL, TC_DATUM);
  else if (hintUntil) BTXT("PODRŽ 1 s", 222, 24, F_TINY, C_WARN, C_PANEL, TC_DATUM);
  else if (hold) BTXT("DRŽENO", 222, 24, F_TINY, C_WARN, C_PANEL, TC_DATUM);
  else if (autoHeld) BTXT("POSLEDNÍ", 222, 24, F_TINY, C_WARN, C_PANEL, TC_DATUM);
  if (usb) strcpy(b, "USB");
  else snprintf(b, sizeof b, "%.2f V", bv);
  BTXT(b, 312, 24, F_TINY, C_DIM, C_PANEL, TR_DATUM);
  bar.pushSprite(0, 0, 0, 0, SCREEN_W, HDR_H);
}

static void button(int x, int w, const char *top, const char *lbl, bool on) {
  uint16_t bg = on ? C_BTN_ON : C_BTN;
  bar.fillRoundRect(x, 4, w, BTN_H - 8, 8, bg);
  if (top) {
    BTXT(top, x + w / 2, 8, F_TINY, C_DIM, bg, TC_DATUM);
    BTXT(lbl, x + w / 2, 23, F_SMALL, C_TEXT, bg, TC_DATUM);
  } else {
    BTXT(lbl, x + w / 2, (BTN_H) / 2, F_SMALL, C_TEXT, bg, MC_DATUM);
  }
}

static void drawButtons() {
  bar.fillSprite(C_BG);
  button(4, 116, "Měřím z", sideShaft ? "HŘÍDEL" : "VENTILÁTOR", false);
  button(124, 82, nullptr, hold ? "UVOLNIT" : "DRŽET", hold);
  button(210, 106, "Polarita (podrž)", invert ? "OBRÁCENĚ" : "NORMÁL", invert);
  bar.pushSprite(0, BTN_Y, 0, 0, SCREEN_W, BTN_H);
}

// ---------- režim aktualizace přes WiFi ----------
static bool otaMode = false;

static void drawOta();
static void drawOtaProgress(int pc) {
  if (pc == 0) drawOta();     // začátek nahrávání – překreslit text
  spr.fillRect(8, 90, 304, 50, C_BG);
  spr.fillRoundRect(8, 116, 304, 14, 7, C_PANEL);
  int w = constrain(pc * 304 / 100, 0, 304);
  if (w > 8) spr.fillRoundRect(8, 116, w, 14, 7, C_CW);
  char b[16];
  snprintf(b, sizeof b, "%d %%", pc);
  STXT(b, 160, 92, F_SMALL, C_TEXT, C_BG, TC_DATUM);
  spr.pushSprite(0, MAIN_Y);
}

static void drawOta() {
  spr.fillSprite(C_BG);
  STXT("Aktualizace přes WiFi", 8, 4, F_MED, C_TEXT, C_BG);
  char b[64];
  switch (otaState()) {
    case OTA_CONNECTING:
      snprintf(b, sizeof b, "Připojuji k síti %s…", WIFI_SSID);
      STXT(b, 8, 36, F_SMALL, C_WARN, C_BG);
      STXT("(když se nepovede, vytvořím vlastní síť)", 8, 58, F_TINY, C_DIM, C_BG);
      break;
    case OTA_READY_STA:
      STXT("Připraveno, čekám na firmware", 8, 34, F_SMALL, C_CW, C_BG);
      snprintf(b, sizeof b, "IP: %s", otaAddress());
      STXT(b, 8, 56, F_SMALL, C_TEXT, C_BG);
      snprintf(b, sizeof b, "nebo %s.local", OTA_HOSTNAME);
      STXT(b, 8, 76, F_TINY, C_DIM, C_BG);
      STXT("V PC spusť:", 8, 96, F_TINY, C_DIM, C_BG);
      STXT("pio run -e cyd2usb_ota -t upload", 8, 112, F_TINY, C_TEXT, C_BG);
      break;
    case OTA_READY_AP:
      STXT("Připoj PC k WiFi síti testeru:", 8, 34, F_SMALL, C_WARN, C_BG);
      snprintf(b, sizeof b, "%s   heslo: %s", OTA_AP_SSID, OTA_AP_PASS);
      STXT(b, 8, 56, F_SMALL, C_TEXT, C_BG);
      snprintf(b, sizeof b, "upload_port = %s", otaAddress());
      STXT(b, 8, 82, F_TINY, C_DIM, C_BG);
      STXT("pio run -e cyd2usb_ota -t upload", 8, 102, F_TINY, C_TEXT, C_BG);
      break;
    case OTA_UPLOADING:
      STXT("Nahrávám firmware…", 8, 36, F_SMALL, C_CW, C_BG);
      STXT("Nevypínej tester!", 8, 58, F_SMALL, C_WARN, C_BG);
      break;
    case OTA_ERROR:
      STXT(otaMessage(), 8, 36, F_SMALL, C_ERR, C_BG);
      STXT("Zkus nahrát znovu, nebo restartuj.", 8, 58, F_TINY, C_DIM, C_BG);
      break;
    default:
      break;
  }
  spr.pushSprite(0, MAIN_Y);
}

static void enterOta() {
  otaMode = true;
  magPause(true);           // senzor stojí, WiFi by měření stejně rušila
  otaSetProgressHook(drawOtaProgress);
  otaStart();
  bar.fillSprite(C_BG);
  bar.fillRoundRect(4, 4, SCREEN_W - 8, BTN_H - 8, 8, C_BTN);
  BTXT("ZRUŠIT (restart)", SCREEN_W / 2, BTN_H / 2, F_SMALL, C_TEXT, C_BTN, MC_DATUM);
  bar.pushSprite(0, BTN_Y, 0, 0, SCREEN_W, BTN_H);
  drawOta();
}

static void loopOta() {
  static uint32_t lastDraw = 0;
  static OtaState lastState = OTA_OFF;
  otaLoop();
  int tx, ty;
  if (touchPoll(tx, ty) != TOUCH_NONE && ty >= BTN_Y - 6 && otaState() != OTA_UPLOADING) ESP.restart();
  if (otaState() != lastState || millis() - lastDraw > 2000) {
    lastState = otaState();
    lastDraw = millis();
    if (lastState != OTA_UPLOADING) drawOta();
  }
}

// ---------- vybitá baterie ----------
static bool battDead = false;

static void loopBattDead() {
  static bool drawn = false;
  static uint32_t tLight = 0;
  if (!drawn) {
    drawn = true;
    magPause(true);                       // měření stojí, ať se článek zbytečně nevybíjí
    tLight = millis();
    tft.fillScreen(C_BG);
    spr.fillSprite(C_BG);
    STXT("Baterie vybitá", 160, 30, F_BIG, C_ERR, C_BG, TC_DATUM);
    char b[32];
    snprintf(b, sizeof b, "%.2f V", batV);
    STXT(b, 160, 72, F_MED, C_TEXT, C_BG, TC_DATUM);
    STXT("Vypni vypínač a nabij přes USB-C.", 160, 104, F_SMALL, C_TEXT, C_BG, TC_DATUM);
    spr.pushSprite(0, MAIN_Y);
  }
  int tx, ty;
  if (touchPoll(tx, ty) != TOUCH_NONE) { digitalWrite(TFT_BL, HIGH); tLight = millis(); }
  if (millis() - tLight > 30000) digitalWrite(TFT_BL, LOW);   // po 30 s zhasnout podsvícení
  delay(50);
}

// ---------- hlavní program ----------
void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED_R, OUTPUT); digitalWrite(PIN_LED_R, HIGH);
  pinMode(PIN_LED_G, OUTPUT); digitalWrite(PIN_LED_G, HIGH);
  pinMode(PIN_LED_B, OUTPUT); digitalWrite(PIN_LED_B, HIGH);
  analogSetPinAttenuation(PIN_BAT, ADC_11db);
  batV = batteryVolts();

  prefs.begin("smer", false);
  sideShaft = prefs.getBool("side", false);
  invert = prefs.getBool("inv", false);

  tft.init();
  tft.setRotation(SCREEN_FLIP ? 3 : 1);
  tft.fillScreen(C_BG);
  spr.setColorDepth(16);
  bar.setColorDepth(16);
  if (!spr.createSprite(SCREEN_W, MAIN_H) || !bar.createSprite(SCREEN_W, 48)) {
    tft.drawString("Malo pameti pro sprite", 10, 10);
    for (;;) delay(1000);
  }
  touchBegin();
  magBegin();
  drawButtons();
}

void loop() {
  if (otaMode) { loopOta(); return; }
  if (battDead) { loopBattDead(); return; }

  // hlídání baterie: pod BAT_CUT_V déle než 5 s → konec měření (krátké poklesy při zátěži nevadí)
  static uint32_t tBat = 0, lowSince = 0;
  if (millis() - tBat > 500) {
    tBat = millis();
    batV = batteryVolts();
    if (batV > 2.5f && batV < BAT_CUT_V) {
      if (!lowSince) lowSince = millis();
      else if (millis() - lowSince > 5000) { battDead = true; return; }
    } else {
      lowSince = 0;
    }
  }
  static View shown{0, 4, {}};
  static float spin = 0;
  static uint32_t lastHdr = 0, lastFrame = 0;

  static MagResult held{};
  static MagResult lastValid{};

  MagResult m = magGet();
  View live = evaluate(m);
  if (live.state == 0 && !live.far) lastValid = m;

  int tx, ty;
  TouchEvent ev = touchPoll(tx, ty);
  if (ev != TOUCH_NONE && ty >= BTN_Y - 6) {
    if (tx < 122) {
      if (ev == TOUCH_TAP) {
        sideShaft = !sideShaft;
        prefs.putBool("side", sideShaft);
      }
    } else if (tx < 208) {
      if (ev == TOUCH_TAP) {
        hold = !hold;
        // podrží poslední platný výsledek (pokud nějaký byl), jinak aktuální stav
        held = lastValid.seq ? lastValid : m;
      } else {
        enterOta();          // dlouhý stisk DRŽET = aktualizace přes WiFi
        return;
      }
    } else {
      // polarita je kalibrace – přepíná se jen dlouhým stiskem (1 s), krátký stisk ukáže nápovědu
      if (ev == TOUCH_LONG) {
        invert = !invert;
        prefs.putBool("inv", invert);
      } else {
        hintUntil = millis() + 2000;
      }
    }
    drawButtons();
    lastHdr = 0;
  }
  if (hintUntil && millis() > hintUntil) { hintUntil = 0; lastHdr = 0; }

  // při držení se zobrazuje uložené měření, strana/polarita se ale přepočítá.
  // Automatické podržení: po ztrátě signálu zůstane poslední platný výsledek AUTO_HOLD_MS na displeji
  // (výsledek tak zůstane vidět i po oddálení měřáku od motoru).
  static uint32_t lastValidMs = 0;
  if (live.state == 0 && !live.far) lastValidMs = millis();
  bool wasAuto = autoHeld;
  autoHeld = !hold && live.state != 0 && lastValid.seq && millis() - lastValidMs < AUTO_HOLD_MS;
  if (wasAuto != autoHeld) lastHdr = 0;
  shown = hold ? evaluate(held) : (autoHeld ? evaluate(lastValid) : live);

  uint32_t now = millis();
  if (now - lastFrame >= 50) {
    lastFrame = now;
    if (shown.dir != 0 && !hold && !autoHeld) spin += shown.dir * 9.0f;  // animace ve směru otáčení
    drawMain(shown, spin);
  }
  if (now - lastHdr >= 1000) {
    lastHdr = now;
    drawHeader(shown);
  }
}
