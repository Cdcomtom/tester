#pragma once
#include <Arduino.h>
#include "config.h"

// Napětí baterie (V); < 2,5 V znamená, že dělič není zapojen (napájení z USB)
inline float batteryVolts() {
  static float v = -1;
  uint32_t mv = 0;
  for (int i = 0; i < 16; i++) mv += analogReadMilliVolts(PIN_BAT);
  float now = mv / 16.0f / 1000.0f * BAT_DIVIDER * BAT_CAL;
  v = (v < 0) ? now : v * 0.8f + now * 0.2f;
  return v;
}

// Přibližné procento nabití Li-Ion/LiPo článku podle napětí (bez zátěže)
inline int batteryPercent(float v) {
  static const float V[] = {3.30f, 3.50f, 3.68f, 3.75f, 3.85f, 4.00f, 4.20f};
  static const float P[] = {0, 5, 20, 40, 60, 80, 100};
  if (v <= V[0]) return 0;
  for (int i = 1; i < 7; i++)
    if (v < V[i]) return lroundf(P[i - 1] + (P[i] - P[i - 1]) * (v - V[i - 1]) / (V[i] - V[i - 1]));
  return 100;
}
