// Čtení magnetometru a vyhodnocení směru točivého pole.
//
// Princip: rozptylové pole statoru se v rovině senzoru otáčí frekvencí napájení (50 Hz, u měniče jinou).
// Vyhodnocení: banka synchronních detektorů 20–90 Hz, vybere se nejsilnější frekvence,
// směr se průměruje přes posledních AVG_WINS oken.
// Ze vzorků odstraníme stejnosměrnou složku (pole Země, zmagnetizovaná ocel),
// a sčítáme vektorový součin po sobě jdoucích vzorků  S = Σ (x[n-1]*y[n] - y[n-1]*x[n]).
// Znaménko S = směr otáčení vektoru (+ = proti směru hod. ručiček při pohledu na čip shora).
// Normováním na energii a očekávaný úhel mezi vzorky dostaneme "kruhovost" 0..1.
//
// Senzor běží v kontinuálním režimu (QMC5883P až ~1,5 kHz), čte se v samostatné
// úloze na jádře 0 dotazováním na bit DRDY. Podporován je i QMC5883L (max 200 Hz).

#include <Wire.h>
#include "config.h"
#include "mag.h"

// ---- QMC5883P ----
#define P_REG_ID 0x00
#define P_REG_DATA 0x01
#define P_REG_STATUS 0x09
#define P_REG_CTRL1 0x0A
#define P_REG_CTRL2 0x0B
#define P_CHIP_ID 0x80
// CTRL1: MODE[1:0] ODR[3:2] OSR1[5:4] DSR[7:6]
#define P_MODE_NORMAL 0x01
#define P_MODE_CONT 0x03
#define P_ODR_200 (0x03 << 2)
// CTRL2: SET/RESET[1:0] RNG[3:2] SELFTEST[6] SOFTRST[7]
#define P_RNG_2G (0x03 << 2)
#define P_RNG_8G (0x02 << 2)
#define P_RNG_30G (0x00 << 2)

// ---- QMC5883L ----
#define L_REG_DATA 0x00
#define L_REG_STATUS 0x06
#define L_REG_CTRL1 0x09
#define L_REG_CTRL2 0x0A
#define L_REG_SETRESET 0x0B
#define L_REG_ID 0x0D

enum Chip { CHIP_NONE, CHIP_P, CHIP_L };

static Chip chip = CHIP_NONE;
static uint8_t addr = 0;
static uint8_t regData, regStatus;
static float lsbPerUT = 150.0f;   // QMC5883P ±2 G: 15000 LSB/G = 150 LSB/µT
static uint8_t rangeLvl = 0;      // 0 = ±2 G, 1 = ±8 G, 2 = ±30 G (jen QMC5883P)
static uint8_t osrSel = 0;         // vybrané OSR1 u QMC5883P (bity 5:4)
static bool contMode = true;
static float fsNominal = 200.0f;

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool paused = false;
static MagResult shared = {};

// ---------- I2C pomocné ----------
static bool wr(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

static bool rd(uint8_t reg, uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(addr, n) != n) return false;
  for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

static bool probe(uint8_t a) {
  Wire.beginTransmission(a);
  return Wire.endTransmission() == 0;
}

// ---------- konfigurace ----------
static void applyRange() {
  if (chip == CHIP_P) {
    uint8_t c2 = rangeLvl == 0 ? P_RNG_2G : rangeLvl == 1 ? P_RNG_8G : P_RNG_30G;  // set/reset zapnuto (00)
    wr(P_REG_CTRL2, c2);
    lsbPerUT = rangeLvl == 0 ? 150.0f : rangeLvl == 1 ? 37.5f : 10.0f;
  } else if (chip == CHIP_L) {
    // CTRL1: MODE=01 (kontinuální) ODR=11 (200 Hz) RNG=00/01 OSR=11 (64)
    wr(L_REG_CTRL1, 0x01 | (0x03 << 2) | ((rangeLvl ? 1 : 0) << 4) | (0x03 << 6));
    lsbPerUT = rangeLvl ? 30.0f : 120.0f;
  }
}

static void configP(uint8_t osr, bool cont) {
  wr(P_REG_CTRL1, 0x00);  // suspend
  delay(2);
  applyRange();
  uint8_t c1 = (cont ? P_MODE_CONT : P_MODE_NORMAL) | P_ODR_200 | (osr << 4);  // DSR = 1
  wr(P_REG_CTRL1, c1);
  osrSel = osr;
  contMode = cont;
}

// Spočítá, kolik nových vzorků přijde za dobu ms (podle DRDY)
static float measureRate(uint32_t ms) {
  uint8_t st, buf[6];
  uint32_t n = 0, t0 = micros();
  while (micros() - t0 < ms * 1000UL) {
    if (!rd(regStatus, &st, 1)) return 0;
    if (st & 0x01) {
      rd(regData, buf, 6);
      n++;
    }
  }
  return n * 1000.0f / ms;
}

static char scanInfo[48] = "";
static const char *chipName = "";

// Projde sběrnici a do scanInfo zapíše nalezené adresy (zobrazí se na displeji při chybě)
static void scanBus() {
  int n = snprintf(scanInfo, sizeof scanInfo, "I2C:");
  bool any = false;
  for (uint8_t a = 0x08; a < 0x78; a++) {
    if (!probe(a)) continue;
    any = true;
    if (n < (int)sizeof scanInfo - 6) n += snprintf(scanInfo + n, sizeof scanInfo - n, " %02X", a);
    Serial.printf("[mag] I2C zarizeni na 0x%02X\n", a);
  }
  if (!any) snprintf(scanInfo, sizeof scanInfo, "I2C: nic nenalezeno");
}

static bool detect() {
  chip = CHIP_NONE;
  uint8_t id = 0;
  const uint8_t addrsP[] = {0x2C, 0x0C, 0x3C};
  for (uint8_t a : addrsP) {
    if (!probe(a)) continue;
    addr = a;
    if (rd(P_REG_ID, &id, 1)) {
      // QMC5883P má ID 0x80; klony (např. „HP5883“ na modulech HW-127/GY-271) mohou mít jiné ID,
      // ale na 0x2C se chovají stejně – přijmeme je a ověříme měřením rychlosti.
      chip = CHIP_P;
      chipName = id == P_CHIP_ID ? "QMC5883P" : "QMC5883P klon";
      Serial.printf("[mag] 0x%02X: ID registr = 0x%02X (%s)\n", a, id, chipName);
      regData = P_REG_DATA;
      regStatus = P_REG_STATUS;
      break;
    }
  }
  if (chip == CHIP_NONE) {
    const uint8_t addrsL[] = {0x0D, 0x1E};
    for (uint8_t a : addrsL) {
      if (!probe(a)) continue;
      addr = a;
      if (rd(L_REG_ID, &id, 1) && id == 0xFF) {
        chip = CHIP_L;
        chipName = "QMC5883L";
        regData = L_REG_DATA;
        regStatus = L_REG_STATUS;
        break;
      }
    }
  }
  if (chip == CHIP_NONE) {
    scanBus();
    // Pravý HMC5883L (ID "H43" na 0x1E) měří max. 75 Hz – na 50 Hz by ukazoval OPAČNÝ směr, proto ho odmítneme
    uint8_t h[3];
    addr = 0x1E;
    if (probe(0x1E) && rd(0x0A, h, 3) && h[0] == 'H' && h[1] == '4' && h[2] == '3')
      snprintf(scanInfo, sizeof scanInfo, "HMC5883L - nevhodny (pomaly)");
    return false;
  }

  rangeLvl = 0;
  if (chip == CHIP_P) {
    wr(P_REG_CTRL2, 0x80);  // soft reset
    delay(10);
    // Hledáme nejpomalejší (nejméně šumové) OSR, které ještě dá ≥ 500 vzorků/s
    float best = 0;
    uint8_t bestOsr = 0;
    for (uint8_t osr = 0; osr < 4; osr++) {  // 0 = OSR 8 ... 3 = OSR 1
      configP(osr, true);
      delay(5);
      float fs = measureRate(200);
      Serial.printf("[mag] QMC5883P kontinualni, OSR1 sel=%u -> %.0f vz/s\n", osr, fs);
      if (fs > best) { best = fs; bestOsr = osr; }
      if (fs >= 500) break;
    }
    if (best >= 150) {
      configP(bestOsr, true);
      fsNominal = best;
    } else {
      configP(0, false);  // záloha: normální režim 200 Hz
      fsNominal = 200;
    }
  } else {
    wr(L_REG_CTRL2, 0x80);
    delay(10);
    wr(L_REG_SETRESET, 0x01);
    applyRange();
    fsNominal = 200;
  }
  Serial.printf("[mag] cip %s na 0x%02X, ~%.0f vz/s\n", chipName, addr, fsNominal);
  return true;
}

// ---------- měřicí úloha ----------
static void magTask(void *) {
  float mx = 0, my = 0, mz = 0;      // klouzavé průměry (DC složka)
  float px = 0, py = 0;              // předchozí vzorek bez DC
  bool havePrev = false, dcInit = false;
  double S = 0, E = 0;               // vektorový součin, energie
  double ex = 0, ey = 0;             // energie jednotlivých os (výběr osy pro frekvenci)
  // synchronní detekce (lock-in) – banka filtrů, každý na jiné frekvenci
#if LOCK_AUTO
  const int NF = (int)((LOCK_FMAX - LOCK_FMIN) / LOCK_STEP + 1.5f);
#else
  const int NF = 1;
#endif
  static float fBin[64];
  static double Xc[64], Xs[64], Yc[64], Ys[64];
  for (int k = 0; k < NF; k++) {
#if LOCK_AUTO
    fBin[k] = LOCK_FMIN + k * LOCK_STEP;
#else
    fBin[k] = LOCKIN_HZ;
#endif
    Xc[k] = Xs[k] = Yc[k] = Ys[k] = 0;
  }
  // historie posledních oken pro průměrování směru (vzájemné spektrum – nezávisí na fázi okna)
  double histIm[AVG_WINS], histP[AVG_WINS];
  int histN = 0, histPos = 0;
  double Wsum = 0;                         // součet vah Hannova okna
  // detekce pohybu: průměr pole (váhovaný Hannovým oknem → 50 Hz se vyruší) v po sobě jdoucích oknech
  double Mx = 0, My = 0, Mz = 0;
  float prevM[3] = {0, 0, 0};
  bool havePrevM = false;
  int rawMax = 0;                          // největší surová hodnota v okně (pro návrat na jemnější rozsah)
  uint8_t quietWins = 0;                   // počet oken v klidu od posledního pohybu
  uint32_t t0us = micros();
  uint32_t zcx = 0, zcy = 0;         // průchody nulou s hysterezí
  int8_t sx = 0, sy = 0;
  uint32_t n = 0, ovf = 0, errors = 0;
  uint32_t tWin = millis();
  uint32_t seq = 0;
  uint32_t lastRetry = 0;
  float thr = 0.2f;                  // hystereze průchodu nulou (µT)

  for (;;) {
    if (paused) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }
    if (chip == CHIP_NONE) {
      if (millis() - lastRetry > 1000) {
        lastRetry = millis();
        if (detect()) {
          dcInit = havePrev = false;
          S = E = ex = ey = 0; n = zcx = zcy = ovf = errors = 0;
          for (int k = 0; k < NF; k++) Xc[k] = Xs[k] = Yc[k] = Ys[k] = 0;
          Wsum = 0; histN = 0;
          tWin = millis(); t0us = micros();
        } else {
          portENTER_CRITICAL(&mux);
          shared.sensorOk = false;
          shared.info = scanInfo;
          shared.seq++;
          portEXIT_CRITICAL(&mux);
        }
      }
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }

    uint8_t st;
    if (!rd(regStatus, &st, 1)) {
      if (++errors > 50) chip = CHIP_NONE;  // senzor odpojen -> znovu hledat
      vTaskDelay(1);
      continue;
    }
    if (st & 0x01) {
      uint8_t b[6];
      if (!rd(regData, b, 6)) { errors++; continue; }
      errors = 0;
      uint32_t tus = micros();
      int16_t rx = (int16_t)(b[1] << 8 | b[0]), ry = (int16_t)(b[3] << 8 | b[2]), rz = (int16_t)(b[5] << 8 | b[4]);
      // přetečení posuzujeme podle hodnot (bit OVFL se u klonů čipu chová různě)
      if (abs(rx) > 30000 || abs(ry) > 30000 || abs(rz) > 30000) ovf++;
      int m3 = max(abs(rx), max(abs(ry), abs(rz)));
      if (m3 > rawMax) rawMax = m3;
      float x = rx / lsbPerUT;
      float y = ry / lsbPerUT;
      float z = rz / lsbPerUT;
      if (!dcInit) { mx = x; my = y; mz = z; dcInit = true; }
      // DC filtr: časová konstanta ~ 100 ms (nezávisle na fs)
      float a = 10.0f / fsNominal;
      if (a > 0.2f) a = 0.2f;
      mx += (x - mx) * a;
      my += (y - my) * a;
      mz += (z - mz) * a;
      float hx = x - mx, hy = y - my;
      // váha Hannova okna (čas od začátku okna)
      float tw = (tus - t0us) * 1e-6f;
      float u = tw / (WINDOW_MS * 1e-3f);
      float w = u < 1.0f ? 0.5f - 0.5f * cosf(2.0f * PI * u) : 0.0f;
      Mx += w * x; My += w * y; Mz += w * z;
      if (havePrev) {
        S += (double)px * hy - (double)py * hx;
        E += (double)hx * hx + (double)hy * hy;
        ex += (double)hx * hx;
        ey += (double)hy * hy;
        // průchody nulou s hysterezí
        if (sx >= 0 && hx < -thr) { if (sx > 0) zcx++; sx = -1; }
        else if (sx <= 0 && hx > thr) { if (sx < 0) zcx++; sx = 1; }
        if (sy >= 0 && hy < -thr) { if (sy > 0) zcy++; sy = -1; }
        else if (sy <= 0 && hy > thr) { if (sy < 0) zcy++; sy = 1; }
        // Hannovo okno (w): potlačí únik pomalých změn pole (pohyb měřáku v poli Země) do filtru
        float wx = w * hx, wy = w * hy;
        for (int k = 0; k < NF; k++) {
          float ph = 2.0f * PI * fBin[k] * tw;
          float c = cosf(ph), sn = sinf(ph);
          Xc[k] += wx * c; Xs[k] += wx * sn;
          Yc[k] += wy * c; Ys[k] += wy * sn;
        }
        n++;
      }
      Wsum += w;
      px = hx; py = hy; havePrev = true;
    } else {
      // nic nového – krátce počkat, ať nevytěžujeme sběrnici naprázdno
      delayMicroseconds(150);
    }

    uint32_t now = millis();
    if (now - tWin >= WINDOW_MS) {
      float dt = (now - tWin) / 1000.0f;
      tWin = now;
      MagResult r = {};
      r.sensorOk = true;
      r.addr = addr;
      r.chip = chipName;
      r.fs = n / dt;
      if (r.fs > 50) fsNominal = fsNominal * 0.8f + r.fs * 0.2f;
      // Synchronní detekce: složky obou os na frekvenci f jako komplexní čísla X, Y.
      // Pro pole točící se proti směru hod. ručiček Y zaostává za X o 90° → Im(conj(X)·Y) < 0.
      // Z banky filtrů vybereme frekvenci s největším výkonem (motor na měniči nemusí mít 50 Hz).
      int best = 0;
      double bestP = -1;
      int k50 = -1;
      for (int k = 0; k < NF; k++) {
        double Pk = Xc[k] * Xc[k] + Xs[k] * Xs[k] + Yc[k] * Yc[k] + Ys[k] * Ys[k];
        if (Pk > bestP) { bestP = Pk; best = k; }
        if (fabsf(fBin[k] - LOCKIN_HZ) < 0.1f) k50 = k;
      }
      // síťová frekvence má přednost, pokud je skoro stejně silná (stabilnější volba)
      if (k50 >= 0 && best != k50) {
        double P50 = Xc[k50] * Xc[k50] + Xs[k50] * Xs[k50] + Yc[k50] * Yc[k50] + Ys[k50] * Ys[k50];
        if (P50 > 0.6 * bestP) best = k50;
      }
      double P = Xc[best] * Xc[best] + Xs[best] * Xs[best] + Yc[best] * Yc[best] + Ys[best] * Ys[best];
      double Im = Xs[best] * Yc[best] - Xc[best] * Ys[best];
      r.ampUT = Wsum > 0 ? sqrtf(2.0 * P) / Wsum : 0;
      r.freq = fBin[best];
      float rotNow = P > 0 ? (float)(-2.0 * Im / P) : 0;
      r.lockin = true;
      for (int k = 0; k < NF; k++) Xc[k] = Xs[k] = Yc[k] = Ys[k] = 0;
      // pohyb měřáku: průměrné pole se proti minulému oknu výrazně změnilo
      float span = 0;
      if (Wsum > 0) {
        float cm[3] = {(float)(Mx / Wsum), (float)(My / Wsum), (float)(Mz / Wsum)};
        if (havePrevM) {
          float dx = cm[0] - prevM[0], dy = cm[1] - prevM[1], dz = cm[2] - prevM[2];
          span = sqrtf(dx * dx + dy * dy + dz * dz);
        }
        for (int k = 0; k < 3; k++) prevM[k] = cm[k];
        havePrevM = true;
      }
      Mx = My = Mz = 0;
      Wsum = 0;
      t0us = micros();          // začátek dalšího okna (fáze filtru i Hannova okna)
      float motThr = fmaxf(MOTION_UT, MOTION_REL * r.ampUT);
      bool movedNow = span > motThr;
      if (movedNow) histN = 0;  // nové místo → historie směru od začátku
      else {
        histIm[histPos] = Im; histP[histPos] = P;
        histPos = (histPos + 1) % AVG_WINS;
        if (histN < AVG_WINS) histN++;
      }
      // průměr přes poslední okna: silnější okna mají větší váhu, šum se vyruší
      double sIm = 0, sP = 0;
      for (int k = 0; k < histN; k++) {
        int idx = (histPos - 1 - k + 2 * AVG_WINS) % AVG_WINS;
        sIm += histIm[idx]; sP += histP[idx];
      }
      float rot = sP > 0 ? (float)(-2.0 * sIm / sP) : 0;
      if (rot > 1.0f) rot = 1.0f;
      if (rot < -1.0f) rot = -1.0f;
      // "Drž v klidu" jen po velkém pohybu, dokud nejsou aspoň 2 okna (400 ms) v klidu
      r.moving = histN < 2;
      r.rot = rot;
      r.conf = fabsf(rot);
      r.overflow = ovf > 0;
      // přetečení -> přepnout na hrubší rozsah
      // přetečení → hrubší rozsah (2 G → 8 G → 30 G); QMC5883L umí jen 2 a 8 G
      uint8_t maxLvl = chip == CHIP_P ? 2 : 1;
      if (ovf > 2 && rangeLvl < maxLvl) {
        rangeLvl++;
        Serial.printf("[mag] pretizeni -> rozsah %s\n", rangeLvl == 1 ? "8G" : "30G");
        applyRange();
        dcInit = havePrev = false;
        histN = 0;
      }
      // slabé pole delší dobu (10 oken, 2 s) → zpět na jemnější rozsah
      else if (rangeLvl > 0 && ovf == 0 && rawMax < 6000) {
        if (++quietWins >= 10) {
          quietWins = 0;
          rangeLvl--;
          applyRange();
          dcInit = havePrev = false;
          histN = 0;
        }
      } else {
        quietWins = 0;
      }
      rawMax = 0;
      r.rangeG = rangeLvl == 0 ? 2 : rangeLvl == 1 ? 8 : 30;
      thr = r.ampUT * 0.3f;
      if (thr < 0.15f) thr = 0.15f;
      r.seq = ++seq;

      portENTER_CRITICAL(&mux);
      shared = r;
      portEXIT_CRITICAL(&mux);

      Serial.printf("fs=%.0f amp=%.2fuT (sirokopasmove %.2fuT) f=%.1fHz rot1=%+.2f rot=%+.2f n=%d pohyb=%.1fuT%s\n", r.fs, r.ampUT, n ? sqrtf(E / n) : 0, r.freq, rotNow, r.rot, histN, span,
                    r.overflow ? " OVF" : "");
      S = E = ex = ey = 0;
      n = zcx = zcy = ovf = 0;
    }
  }
}

void magBegin() {
  Wire.begin(PIN_SDA, PIN_SCL, I2C_FREQ);
  Wire.setTimeOut(20);
  disableCore0WDT();  // úloha dotazuje senzor nepřetržitě
  xTaskCreatePinnedToCore(magTask, "mag", 6144, nullptr, 5, nullptr, 0);
}

MagResult magGet() {
  portENTER_CRITICAL(&mux);
  MagResult r = shared;
  portEXIT_CRITICAL(&mux);
  return r;
}

void magPause(bool p) { paused = p; }
