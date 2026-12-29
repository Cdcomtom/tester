#pragma once
#include <Arduino.h>

// Aktualizace firmwaru přes WiFi (ArduinoOTA). WiFi se zapíná jen na vyžádání.
enum OtaState { OTA_OFF, OTA_CONNECTING, OTA_READY_STA, OTA_READY_AP, OTA_UPLOADING, OTA_ERROR };

void otaStart();                       // zapne WiFi (domácí síť, jinak vlastní AP) a OTA
void otaLoop();                        // volat ve smyčce, dokud je režim aktualizace
OtaState otaState();
const char *otaAddress();              // IP adresa
const char *otaMessage();              // text chyby
void otaSetProgressHook(void (*hook)(int percent));   // kreslení průběhu při nahrávání
