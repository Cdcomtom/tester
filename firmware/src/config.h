#pragma once
// ---------------- Zapojení ----------------
// Sonda QMC5883P na konektoru CN1 (JST 1,25 mm, 4 piny): GND, IO22, IO27, 3V3
#define PIN_SDA 27
#define PIN_SCL 22
#define I2C_FREQ 400000   // při kabelu delším než ~1 m zkus 100000

// Měření baterie: dělič 100k/100k z baterie (za vypínačem) na IO35 (konektor P3)
#define PIN_BAT 35
#define BAT_DIVIDER 2.0f   // poměr děliče (100k+100k)/100k
#define BAT_CAL 1.00f      // doladění podle multimetru (např. 1.03)
#define BAT_WARN_V 3.45f   // pod tímto napětím bliká v hlavičce "NABÍJET!"
#define BAT_CUT_V 3.30f    // pod tímto napětím (déle než 5 s) měřák přestane měřit

// RGB LED na desce (aktivní v log. 0) – vypneme
#define PIN_LED_R 4
#define PIN_LED_G 16
#define PIN_LED_B 17

// ---------------- Vyhodnocení ----------------
#define WINDOW_MS 200        // délka jednoho vyhodnocovacího okna (10 period 50 Hz)
// Úzkopásmový filtr (synchronní detekce) na síťové frekvenci – potlačí rušení z elektroniky.
// 50 = síť 50 Hz, 60 = síť 60 Hz, 0 = širokopásmové vyhodnocení (pro motory na měniči s jinou frekvencí)
#define LOCKIN_HZ 50
// 1 = filtr si sám najde frekvenci pole v rozsahu LOCK_FMIN..LOCK_FMAX (motory na měniči),
// 0 = pevně LOCKIN_HZ
#define LOCK_AUTO 1
#define LOCK_FMIN 20.0f
#define LOCK_FMAX 90.0f      // nad 90 Hz bývá rušení od displeje
#define LOCK_STEP 2.5f
#define AVG_WINS 5           // směr se průměruje přes tolik oken (5 × 200 ms = 1 s)
// Detekce pohybu jen pro velké pohyby (přibližování, máchnutí). U ocelového krytu motoru
// je stejnosměrné pole velmi nehomogenní, takže i třes ruky dává změny jednotek µT.
#define MOTION_REL 0.50f     // pohyb až při změně o víc než 50 % amplitudy pole
#define MOTION_UT 15.0f      // a zároveň o víc než 15 µT za okno
#define AMP_MIN_UT 1.0f      // minimální rozptylové pole (µT RMS), pod tím "slabý signál" (pod 1 µT už měřák chytá spíš rušení)
// Pozn.: nejspolehlivější výsledky bývají 5–25 cm od čela motoru v ose, ne těsně na krytu.
#define AMP_NEAR_UT 2.0f     // nepoužívá se (šedý stav zrušen)
#define CONF_MIN 0.30f       // minimální "kruhovost" pole (0..1) pro platný výsledek
#define AUTO_HOLD_MS 5000   // jak dlouho zůstane výsledek po oddálení od motoru (ms)
#define FREQ_MIN 20.0f       // povolený rozsah frekvence (Hz) – pokrývá i měniče
#define FREQ_MAX 120.0f

// Otočení obrazu o 180° (když je text v měřáku vzhůru nohama)
#define SCREEN_FLIP 1

// ---------------- Aktualizace přes WiFi ----------------
// Zapíná se dlouhým stiskem (1 s) tlačítka DRŽET. Domácí WiFi a heslo jsou ve wifi_secrets.h.
#define OTA_HOSTNAME "tester-smeru"      // v síti jako tester-smeru.local
#define OTA_AP_SSID "TesterSmeru"        // vlastní síť testeru, když domácí není nastavená/dostupná
#define OTA_AP_PASS "tester123"          // heslo vlastní sítě (min. 8 znaků)

#define SCREEN_W 320
#define SCREEN_H 240
