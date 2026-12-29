# Bezkontaktní tester směru otáčení 3f motorů

Měřák do jedné ruky. Hlava nese displej CYD ESP32-2432S028 (verze s USB-C a micro-USB), v horní hraně výstupku
nad displejem je magnetometr QMC5883P a v rukojeti LiPo článek s nabíječkou.
Měřák se přiloží **horní hranou (značka ⊕)** kolmo k čelu běžícího motoru a displej máš celou dobu shora před sebou.
Po oddálení zůstane výsledek ještě 5 s na displeji (automatické podržení). Tester ukáže, jestli se motor točí DOPRAVA (CW), nebo DOLEVA (CCW),
při pohledu na konec hřídele (podle ČSN EN 60034-8).

## Princip

Rozptylové točivé pole statoru vystupuje i z čela motoru. Magnetometr vzorkuje pole asi 500–1500× za sekundu.
Firmware odstraní stejnosměrnou složku (pole Země, zmagnetizovaná ocel) a z vektorového součinu
po sobě jdoucích vzorků určí, kterým směrem se vektor pole otáčí. Ten směr je stejný jako směr otáčení rotoru.

## Kusovník

| Díl | Poznámka |
|---|---|
| CYD ESP32-2432S028 | máš ho z Flight radaru |
| Modul QMC5883P (dratek.cz) | 19 × 13 mm, napájení 3,3 V (není 5V tolerantní) |
| Li-Ion článek 18650 (2600 mAh) | 70 × Ø 20 mm v obalu, leží v kolébce v rukojeti, výdrž cca 10–12 h |
| TP4056 s ochranou a USB-C | nabíjení, USB-C vede koncem rukojeti |
| MT3608 step-up | **před připojením nastav trimrem 5,0 V** |
| Kolébkový vypínač 20 × 12 mm | zacvakne se do boku rukojeti (otvor 20,2 × 12,2 mm) |
| 2× rezistor 100 kΩ (a volitelně 100 nF) | dělič pro měření baterie |
| 2× rezistor 4,7 kΩ | pull-up I2C (doporučeno, hlavně pro kabel delší než 30 cm) |
| 4 tenké vodiče ~8 cm | od senzoru k CYD přes JST 1,25 mm (kabel dodávaný s CYD) |
| 4× šroub M3 × 6 samořezný | CYD do horního dílu |
| 5× šroub M3 × 18 metrický (ideálně nerez/mosaz) + 5× zatavovací matice M3 | spojení dílů |
| oboustranná páska | baterie, step-up, modul ve slotu |

## Zapojení

### Senzor ve výstupku → konektor CN1 na CYD
Pořadí pinů si ověř podle popisu na desce.

| QMC5883P | CN1 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SDA | IO27 |
| SCL | IO22 |

Pull-up rezistory 4,7 kΩ ze SDA a SCL na 3V3 jsou doporučené, pokud je modul sám nemá.
Vodiče baterie a od step-upu k CYD zkruť dohromady. Proud do displeje kolísá a netwistované vodiče
by mohly přidat rušení. Vodiče od senzoru veď nejkratší cestou ke konektoru CN1.

### Napájení
```
LiPo + ──> TP4056 B+          TP4056 OUT+ ──> vypínač ──┬──> MT3608 VIN+
LiPo − ──> TP4056 B−          TP4056 OUT− ──────────────┼──> MT3608 VIN−
                                                         │
                                   (za vypínačem) 100k ──┴── IO35 (konektor P3) ── 100k ── GND
MT3608 VOUT+ (5,0 V) ──> CYD 5V   (pin VIN na 4pinovém JST vedle USB: VIN/TX/RX/GND)
MT3608 VOUT−         ──> CYD GND
```
- Dělič je za vypínačem, takže ve vypnutém stavu baterii nevybíjí. Mezi IO35 a GND můžeš dát 100 nF.
- USB konektor CYD je uvnitř pouzdra (napájí se jen z baterie). Při programování pouzdro otevři
  a **vypni vypínač**, jinak by se setkaly dva 5V zdroje.
- Bez děliče firmware v hlavičce ukáže „USB“.

## Firmware

PlatformIO, stejné prostředí jako u Flight radaru:
```
cd firmware
pio run -e cyd2usb -t upload
pio device monitor        # ladicí výpis: vz/s, pole, frekvence, rot
```
- Fonty s češtinou jsou předgenerované v `data/`. Znovu je vytvoří `python tools/make_font.py`.
- Kalibrace dotyku se převezme z Flight radaru (je uložená v NVS). Tlačítka jsou velká, takže to stačí.
- Nastavení je v `src/config.h`: otočení obrazu `SCREEN_FLIP` (pro tento měřák nastaveno na 1, při textu vzhůru nohama přepni), piny, frekvence I2C (při kabelu delším než 1 m dej 100 kHz), prahy vyhodnocení a korekce baterie `BAT_CAL`.
- Firmware si sám najde senzor. QMC5883P hledá na adresách 0x2C, 0x0C a 0x3C, záložně umí i QMC5883L/GY-271.
  Zvolí nejvyšší kvalitu vzorkování, která ještě dá alespoň 500 vz/s. Při přetečení se sám přepne na rozsah ±8 G.

## Ovládání

| Tlačítko | Funkce |
|---|---|
| **Měřím z: VENTILÁTOR / HŘÍDEL** | ze které strany motoru měříš (ukládá se) |
| **DRŽET** | zmrazí poslední platný výsledek |
| **Polarita: NORMÁL / OBRÁCENĚ** | otočí vyhodnocení, slouží ke kalibraci (ukládá se) |

Na displeji uvidíš směr (animovaná šipka, DOPRAVA/DOLEVA), sílu pole v µT, frekvenci a jistotu.
Jistota je „kruhovost“ pole: 100 % znamená čistě točivé pole, 0 % pole jen pulzující.

## Postup měření

1. Zapni motor (stačí naprázdno nebo jen krátce).
2. Přilož měřák **horní hranou** (značka ⊕) kolmo k čelu motoru, nejlépe k zadnímu čelu nebo krytu ventilátoru.
   Pootočení měřáku kolem jeho podélné osy výsledek nemění.
   - 2pólový motor (~3000 ot/min): značku co nejblíž ose.
   - 4 a vícepólový motor: v ose je pole slabé, posuň měřák zhruba do poloviny mezi osu a okraj.
3. Tlačítkem „Měřím z“ nastav, ze které strany měříš.
4. Výsledek čti přímo během měření. Po oddálení zůstane 5 s s nápisem „POSLEDNÍ“,
   delší podržení zajistí tlačítko DRŽET.
   Výsledek ber jako platný, když je jistota zelená (60 % a víc) a frekvence kolem 50 Hz.

### Kontrola vlastního rušení
Zapni měřák daleko od motorů a kabelů. Údaj „Pole“ by měl být hluboko pod 0,4 µT a měřák má hlásit „Slabý signál“.
Pokud je vyšší, přeroutuj vodiče napájení dál od výstupku se senzorem a zkruť je.

### Jednorázová kalibrace
Směr se nedá ověřit „naslepo“, protože záleží na tom, jak je čip osazený na modulu. Postup:
1. Vyzkoušej tester na motoru se známým směrem otáčení. Stačí i jednofázový motor s kondenzátorem
   (stolní ventilátor, čerpadlo), i ten má točivé pole.
2. Pokud tester ukazuje opak, přepni **Polarita** na OBRÁCENĚ. Nastavení se uloží natrvalo.

## 3D tisk (`hardware/`)

| Soubor | Orientace | Poznámka |
|---|---|---|
| `horni.stl` | čelem dolů | rámeček displeje s oknem, nápis ▲ K MOTORU, sloupky šroubů, vroubky |
| `spodni.stl` | zády dolů | slot senzoru v horní hraně (stěna 1 mm, značka ⊕), trubky šroubů, zarážky baterie, vodítko TP4056, USB-C na konci rukojeti, vypínač v boku |

PLA nebo PETG, vrstva 0,2 mm, 3 perimetry, podpory nejsou potřeba. Rozměry jsou 93 × 192 × 26 mm, rukojeť má 48 × 26 mm.
Modul QMC5883P se zasune do slotu u horní hrany **stranou bez součástek k hraně** (součástkami k displeji) a zajistí se kapkou lepidla.
Rozmístění modulů ukazují `part = "moduly"` a `part = "moduly_shora"` v OpenSCADu.

**Spojení:** CYD se přišroubuje do horního dílu čtyřmi šrouby M3 × 6 zezadu desky. Díly se spojují pěti šrouby
M3 × 18 zespodu do zatavovacích matic v horním dílu (otvor Ø 4,0 × 6 mm, parametry `insert_d`, `insert_h`) přes samostatné sloupky mimo desku (dva vedle výstupku, dva v ramenech u rukojeti, jeden na konci rukojeti).
Pouzdro jde otevřít bez povolování displeje.

**Před tiskem změř svoji CYD** a uprav parametry na začátku `tester_krabicka.scad`:
rozteč děr (`hole_x`, `hole_y`), polohu okna displeje (`win_dx`, `win_dy`), výšku displeje (`lcd_h`)
a dál rozměry modulu senzoru (`mod_*`), baterie (`bat_*`), TP4056 (`tp_*`) a vypínače (`sw_*`). Upravit jde i délka a šířka rukojeti (`grip_l`, `grip_w`) a délka výstupku se senzorem (`nose_l`). Výchozí hodnoty jsou typické, ale desky se mezi sériemi liší.
Doporučuju nejdřív vytisknout jen horní polovinu a vyzkoušet, jestli CYD sedí.

Export jednotlivých dílů:
```
openscad -o horni.stl -D 'part="horni"' tester_merak.scad
```

Do výstupku ani poblíž senzoru nedávej magnet ani ocelový šroub, senzor by přesytil.

## Aktualizace firmwaru přes WiFi

Po prvním nahrání této verze přes USB (mění se rozdělení paměti) už pouzdro otevírat nemusíš.

1. Zkopíruj `src/wifi_secrets.example.h` jako `src/wifi_secrets.h` (ten se na GitHub neodesílá) a vyplň v něm domácí WiFi (`WIFI_SSID`, `WIFI_PASS`). Když necháš prázdné, tester si vytvoří
   vlastní síť **TesterSmeru** (heslo `tester123`) a PC se připojí k ní.
2. Na testeru **podrž 1 s tlačítko DRŽET**. Zapne se WiFi a na displeji se ukáže IP adresa. Měření je mezitím vypnuté.
3. V PC spusť `pio run -e cyd2usb_ota -t upload`. Na displeji běží průběh, po dokončení se tester sám restartuje.
   - V `platformio.ini` je `upload_port = tester-smeru.local`. Když to Windows nenajdou, napiš tam IP z displeje
     (ve vlastní síti testeru `192.168.4.1`).
   - `--auth=tester` musí odpovídat `OTA_PASSWORD` ve `wifi_secrets.h`.
4. Režim aktualizace se ukončí tlačítkem **ZRUŠIT (restart)**.
