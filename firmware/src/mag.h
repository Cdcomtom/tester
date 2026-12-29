#pragma once
#include <Arduino.h>

// Výsledek jednoho vyhodnocovacího okna (~250 ms)
struct MagResult {
  bool sensorOk;      // senzor odpovídá
  uint8_t addr;       // I2C adresa senzoru
  float fs;           // skutečná vzorkovací frekvence (Hz)
  float ampUT;        // RMS střídavé složky pole v rovině senzoru (µT)
  float freq;         // odhad frekvence pole (Hz)
  float conf;         // "kruhovost" 0..1 (1 = čistě točivé pole)
  float rot;          // vyhlazený podepsaný ukazatel rotace (+ = proti směru hod. ručiček z pohledu na čip)
  bool overflow;      // přetečení rozsahu
  uint8_t rangeG;     // aktuální rozsah senzoru (2, 8 nebo 30 G)
  bool moving;        // měřák se hýbe – výsledek neplatí
  bool lockin;        // vyhodnoceno synchronní detekcí na LOCKIN_HZ
  uint32_t seq;       // pořadí výsledku (mění se každé okno)
  const char *chip;   // název nalezeného čipu
  const char *info;   // výsledek skenu I2C, když senzor chybí
};

void magBegin();
MagResult magGet();
void magPause(bool p);   // pozastaví čtení senzoru (během aktualizace přes WiFi)
