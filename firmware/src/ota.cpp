// Aktualizace firmwaru přes WiFi.
// 1) Pokud je ve wifi_secrets.h vyplněná domácí síť, tester se k ní připojí (max. 15 s).
// 2) Jinak (nebo když připojení selže) vytvoří vlastní WiFi síť OTA_AP_SSID, IP 192.168.4.1.
// Nahrání z PC:  pio run -e cyd2usb_ota -t upload   (v platformio.ini nastav upload_port)

#include <WiFi.h>
#include <ArduinoOTA.h>
#include "config.h"
#if __has_include("wifi_secrets.h")
#include "wifi_secrets.h"
#else
#include "wifi_secrets.example.h"   // vlastní wifi_secrets.h chybí → výchozí hodnoty
#endif
#include "ota.h"

static OtaState st = OTA_OFF;
static uint32_t t0 = 0;
static char addr[20] = "";
static char msg[48] = "";
static void (*progressHook)(int) = nullptr;

static void beginOta() {
  ArduinoOTA.setHostname(OTA_HOSTNAME);
  if (strlen(OTA_PASSWORD)) ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() {
    st = OTA_UPLOADING;
    if (progressHook) progressHook(0);
  });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    static int last = -1;
    int pc = total ? (int)(done * 100ULL / total) : 0;
    if (pc != last && progressHook) progressHook(pc);
    last = pc;
  });
  ArduinoOTA.onError([](ota_error_t e) {
    st = OTA_ERROR;
    const char *t = e == OTA_AUTH_ERROR      ? "špatné heslo"
                    : e == OTA_BEGIN_ERROR   ? "málo místa (oddíly)"
                    : e == OTA_CONNECT_ERROR ? "spojení"
                    : e == OTA_RECEIVE_ERROR ? "příjem dat"
                                             : "zápis";
    snprintf(msg, sizeof msg, "Chyba: %s", t);
  });
  // po úspěšném nahrání se ESP32 samo restartuje
  ArduinoOTA.begin();
}

static void startAP() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(OTA_AP_SSID, OTA_AP_PASS);
  strlcpy(addr, WiFi.softAPIP().toString().c_str(), sizeof addr);
  beginOta();
  st = OTA_READY_AP;
}

void otaStart() {
  if (st != OTA_OFF) return;
  if (strlen(WIFI_SSID)) {
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(OTA_HOSTNAME);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    st = OTA_CONNECTING;
    t0 = millis();
  } else {
    startAP();
  }
}

void otaLoop() {
  if (st == OTA_CONNECTING) {
    if (WiFi.status() == WL_CONNECTED) {
      strlcpy(addr, WiFi.localIP().toString().c_str(), sizeof addr);
      beginOta();
      st = OTA_READY_STA;
    } else if (millis() - t0 > 15000) {
      startAP();   // domácí síť nedostupná → vlastní síť
    }
    return;
  }
  if (st != OTA_OFF) ArduinoOTA.handle();
}

OtaState otaState() { return st; }
const char *otaAddress() { return addr; }
const char *otaMessage() { return msg; }
void otaSetProgressHook(void (*hook)(int)) { progressHook = hook; }
