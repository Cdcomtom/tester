#pragma once
// VZOR: zkopíruj jako wifi_secrets.h a vyplň svou WiFi. Soubor wifi_secrets.h se na GitHub neodesílá.
// Přihlášení k WiFi pro aktualizaci firmwaru (OTA).
// Prázdné WIFI_SSID = tester si vytvoří vlastní síť (viz OTA_AP_SSID v config.h).
#define WIFI_SSID ""
#define WIFI_PASS ""

// Heslo, které chce tester při nahrávání firmwaru (musí sedět s --auth v platformio.ini)
#define OTA_PASSWORD "tester"
