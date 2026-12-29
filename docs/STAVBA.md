# Stavba testeru směru otáčení

Návod postupně: díly → tisk → zapojení → sestavení → firmware → kalibrace → měření.
Počítej zhruba s jedním odpolednem práce plus časem tisku.

---

## 1. Díly

| Díl | Ks | Poznámka |
|---|---|---|
| CYD ESP32-2432S028 | 1 | verze s **USB-C + micro-USB** (displej ST7789). Starší verze jen s micro-USB (ILI9341) jde také, viz kap. 5 |
| Modul magnetometru QMC5883P | 1 | HW-127 / GY-271, na čipu „5883P“ nebo „HP 5883“, cca 19 × 13 mm. Napájení **3,3 V** |
| Článek 18650 | 1 | např. 2600 mAh, 70 × Ø 20 mm (s obalem). Výdrž cca 10 h |
| Nabíječka TP4056 s ochranou, USB-C | 1 | 28 × 17,5 mm, piny B+ B− OUT+ OUT− |
| Step-up MT3608 | 1 | 37,5 × 16,3 mm. **Před zapojením nastavit na 5,0–5,1 V** |
| Kolébkový vypínač | 1 | 20 × 12 mm (otvor v pouzdru 20,2 × 12,2 mm) |
| Rezistor 100 kΩ | 2 | dělič pro měření napětí baterie |
| Kondenzátor 100 nF | 1 | volitelně, mezi IO35 a GND |
| Rezistor 4,7 kΩ | 2 | volitelně, pull-up I2C, pokud je modul nemá |
| Kabel JST 1,25 mm 4pin | 2 | dodávají se k CYD (senzor → CN1, napájení → konektor P1) |
| Šroub M3 × 6 samořezný | 4 | CYD do horního dílu |
| Šroub M3 × 18 metrický | 5 | spojení dílů. Ideálně **nerez nebo mosaz** (nemagnetické) |
| Zatavovací matice M3 | 5 | vnější Ø 4,6–5 mm, délka do 6 mm |
| Podložky / distanční kroužky | 4 | pod CYD, aby rámeček netlačil na dotykovou vrstvu (viz kap. 4) |
| Oboustranná páska, vteřinové lepidlo | | baterie, step-up, modul senzoru |

Nářadí: páječka, multimetr (nastavení step-upu), páječka nebo hrot na zatavení matic, 3D tiskárna.

---

## 2. 3D tisk

Soubory jsou ve složce [`hardware/`](../hardware).

| Soubor | Orientace na podložce | Co obsahuje |
|---|---|---|
| `horni.stl` | čelem (oknem displeje) dolů | rámeček displeje, nápis ▲ K MOTORU, sloupky pro CYD, otvory pro matice |
| `spodni.stl` | zády dolů | slot senzoru v horní hraně (stěna 1 mm, značka ⊕), kolébka baterie, vodítko TP4056, otvor USB-C na konci rukojeti, otvor vypínače v boku |

- PLA nebo PETG, vrstva 0,2 mm, 3 perimetry, výplň 20 %, **bez podpor**.
- Rozměry hotového měřáku jsou zhruba 93 × 192 × 26 mm.
- Tip: hrot s nápisem lze tisknout světlou barvou (změna filamentu ve výšce nápisu), nápis je pak čitelnější.

![Rozložené díly](../hardware/nahled_rozlozeno.png)

### Úprava rozměrů (OpenSCAD)

Desky CYD se mezi sériemi liší. **Než vytiskneš všechno, vytiskni jen horní díl a vyzkoušej, jestli CYD sedí.**
Parametry jsou na začátku `hardware/tester_merak.scad`:

| Parametr | Význam |
|---|---|
| `pcb_l`, `pcb_w`, `pcb_t` | rozměry DPS CYD |
| `hole_x`, `hole_y` | střed montážních děr od hran DPS |
| `lcd_h` | výška displeje nad DPS |
| `lcd_gap` | mezera mezi rámečkem a dotykovou vrstvou (0,6 mm) |
| `win_off`, `win_dx`, `win_dy` | posun okna displeje |
| `usb_end` | na které straně má DPS USB konektory |
| `mod_l`, `mod_w`, `mod_d` | slot pro modul senzoru |
| `bat_l`, `bat_d` | článek 18650 |
| `tp_*`, `mt_*`, `sw_*` | TP4056, MT3608, vypínač |
| `grip_w`, `grip_l`, `nose_l` | šířka a délka rukojeti, délka výstupku se senzorem |
| `insert_d`, `insert_h` | otvor pro zatavovací matici |

Export STL:
```
openscad -o horni.stl  -D 'part="horni"'  tester_merak.scad
openscad -o spodni.stl -D 'part="spodni"' tester_merak.scad
```
Náhled s rozmístěnými moduly: `part = "moduly"` nebo `part = "moduly_shora"`.

![Rozmístění modulů](../hardware/nahled_moduly.png)

---

## 3. Zapojení

### 3.1 Napájení

```
18650 +  ──> TP4056 B+           TP4056 OUT+ ──> vypínač ──┬──> MT3608 VIN+
18650 −  ──> TP4056 B−           TP4056 OUT− ──────────────┼──> MT3608 VIN−
                                                           │
                      (za vypínačem) OUT+ ── 100k ──┬── 100k ── GND
                                                    └──> IO35 (konektor P3)   (+ volitelně 100 nF na GND)

MT3608 VOUT+ (5,0–5,1 V) ──> CYD 5V   (konektor P1: VIN / TX / RX / GND)
MT3608 VOUT−             ──> CYD GND
```

1. **Nejdřív nastav step-up.** Připoj MT3608 k baterii, změř výstup multimetrem a trimrem nastav 5,0–5,1 V.
   Teprve potom připoj CYD. Továrně bývá nastavený mnohem výš a desku by zničil.
2. Dělič 100k/100k je **za vypínačem**, takže ve vypnutém stavu baterii nevybíjí.
3. Na konektoru **P3** je IO35 pin vedle GND (ověř podle popisu na DPS).
4. Vodiče od baterie a step-upu **zkruť** a veď co nejdál od výstupku se senzorem.
   Proud do displeje kolísá a mohl by rušit.

> Displej může ukazovat o něco nižší napětí než multimetr na článku, protože při zátěži napětí klesá.
> Případný rozdíl dorovnáš konstantou `BAT_CAL` v `config.h`.

### 3.2 Senzor → konektor CN1

| Modul QMC5883P | CN1 na CYD |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SDA | IO27 |
| SCL | IO22 |

- Modul napájej jen z **3,3 V**.
- Pokud modul nemá pull-up rezistory, přidej 4,7 kΩ ze SDA a SCL na 3V3.
- Vodiče ke konektoru veď nejkratší cestou (stačí ~8 cm).

---

## 4. Sestavení

1. **Zatav matice** do 5 otvorů v horním dílu (páječka cca 200–220 °C, matici tlač kolmo a pomalu).
   Samořezné šrouby přímo do plastu sloupky praskají, proto matice.
2. **Senzor** zasuň do slotu v horní hraně spodního dílu **stranou bez součástek k hraně**
   (součástkami k displeji) a zajisti kapkou lepidla. Vodiče ohni do volného místa za piny.
3. **Baterii** vlož do kolébky v rukojeti, přichyť páskou.
4. **TP4056** zasuň do vodítka na konci rukojeti, USB-C musí lícovat s otvorem.
5. **Vypínač** zacvakni do otvoru v boku rukojeti.
6. **MT3608** přilep páskou v hlavě podle náhledu `moduly`.
7. **CYD** přišroubuj do horního dílu (4× M3 × 6).
   **Důležité:** rámeček nesmí tlačit na dotykovou vrstvu displeje. Jinak dotyk „sám kliká“ nebo nereaguje.
   Pokud se to stane, podlož desku podložkami nebo zvětši `lcd_gap`.
8. Zapoj konektory, zkontroluj, že žádný vodič nevede přes výstupek se senzorem.
9. Díly sešroubuj 5× M3 × 18 zespodu.

**Do výstupku ani poblíž senzoru nedávej magnet ani ocelový šroub.** Senzor by se přesytil nebo by měřil zkresleně.

---

## 5. Firmware

### 5.1 Instalace (Windows)

1. Nainstaluj [VS Code](https://code.visualstudio.com/) a v něm rozšíření **PlatformIO IDE**.
2. Otevři složku **`firmware`** (ne celý repozitář). Musí v ní být `platformio.ini`.
3. Zkopíruj `src/wifi_secrets.example.h` jako `src/wifi_secrets.h` a vyplň svou WiFi
   (nebo nech prázdné, viz kap. 5.3). Soubor `wifi_secrets.h` je v `.gitignore` a na GitHub se neodešle.
4. Příkazy spouštěj v **PlatformIO terminálu** (ikona mravence → *New Terminal*).
   V běžném terminálu Windows příkaz `pio` nemusí existovat.

### 5.2 První nahrání přes USB

Otevři pouzdro, **vypni vypínač** (jinak by se setkaly dva zdroje 5 V) a připoj CYD kabelem.

```
pio run -e cyd2usb -t upload
pio device monitor
```

| Prostředí | Deska |
|---|---|
| `cyd2usb` | CYD s USB-C + micro-USB (ST7789) |
| `cyd` | starší CYD jen s micro-USB (ILI9341) |
| `cyd2usb_ota` | nahrávání přes WiFi |

V sériovém monitoru uvidíš nalezený čip a každých 200 ms řádek podobný tomuto:
`fs=590 amp=4.50uT f=25.0Hz rot1=+0.95 rot=+0.96 n=5 pohyb=0.8uT`.

### 5.3 Aktualizace přes WiFi (OTA)

1. Na měřáku **podrž 1 s tlačítko DRŽET**. Zapne se WiFi a na displeji se ukáže IP adresa.
   - Při vyplněné domácí WiFi se připojí k ní.
   - Při prázdné vytvoří vlastní síť **TesterSmeru** (heslo `tester123`, IP `192.168.4.1`).
2. V `platformio.ini` u `[env:cyd2usb_ota]` nastav `upload_port` na IP z displeje
   (`tester-smeru.local` ve Windows často nefunguje).
3. Spusť `pio run -e cyd2usb_ota -t upload`. Po dokončení se měřák sám restartuje.
4. `--auth=tester` musí odpovídat `OTA_PASSWORD` ve `wifi_secrets.h`.

### 5.4 Nastavení (`src/config.h`)

| Konstanta | Výchozí | Význam |
|---|---|---|
| `SCREEN_FLIP` | 1 | otočení obrazu o 180° |
| `LOCK_AUTO` | 1 | automatické hledání frekvence (0 = pevně `LOCKIN_HZ`) |
| `LOCK_FMIN`, `LOCK_FMAX` | 20, 90 Hz | rozsah hledání frekvence |
| `AVG_WINS` | 5 | průměrování směru (5 × 200 ms) |
| `AMP_MIN_UT` | 1,0 µT | pod tím „Slabý signál“ |
| `CONF_MIN` | 0,30 | minimální jistota pro zobrazení směru |
| `MOTION_UT`, `MOTION_REL` | 15 µT, 50 % | detekce velkého pohybu měřáku |
| `AUTO_HOLD_MS` | 5000 | jak dlouho zůstane poslední výsledek po oddálení |
| `BAT_CAL` | 1,00 | korekce měření baterie |
| `BAT_WARN_V`, `BAT_CUT_V` | 3,45 / 3,30 V | varování „NABÍJET!“ a vypnutí měření |
| `I2C_FREQ` | 400 kHz | při dlouhém kabelu k senzoru dej 100 kHz |

Kalibrace dotyku se načte z NVS, pokud ji deska už má z jiného projektu. Tlačítka jsou velká, takže to stačí.

---

## 6. Kalibrace směru (jednou)

Směr závisí na tom, jak je čip osazený na modulu a jak modul leží ve slotu. Proto:

1. Změř motor, u kterého **znáš směr otáčení** (šipka na krytu, viditelný ventilátor).
2. Tlačítkem **Měřím z** nastav, ze které strany měříš (VENTILÁTOR / HŘÍDEL).
3. Pokud měřák ukazuje opak, **podrž 1 s tlačítko Polarita** → OBRÁCENĚ. Nastavení se uloží natrvalo.

---

## 7. Měření

![Správné držení](foto_mereni.jpg)

1. Motor musí běžet (stačí naprázdno).
2. Namiř hranu s ⊕ na čelo motoru **do osy hřídele**, displej máš shora před sebou.
3. Začni zhruba **20 cm od čela** a pomalu se přibližuj, dokud jistota roste.
   Těsně u ocelového krytu bývá pole zkreslené a jistota klesá.
4. Drž měřák chvíli v klidu, směr se průměruje 1 s.
5. **Výsledek ber jako platný, když je zelený nebo oranžový a jistota je nad 60 %.**
6. Po oddálení zůstane výsledek 5 s s nápisem POSLEDNÍ. Tlačítko **DRŽET** ho zmrazí natrvalo.

### Hlášení na displeji

| Hlášení | Co dělat |
|---|---|
| **DOPRAVA / DOLEVA** | směr při pohledu na konec hřídele (podle ČSN EN 60034-8), resp. ze strany nastavené tlačítkem „Měřím z“ |
| **Slabý signál** | pole pod 1 µT. Přibliž se, zkontroluj, že motor běží |
| **Nejasné pole** | pole pulzuje, ale netočí se. Posuň měřák do osy, zkus jinou vzdálenost |
| **Drž v klidu** | měřák se výrazně pohnul, chvíli ho podrž |
| **NABÍJET!** | baterie pod 3,45 V. Pod 3,30 V se měření vypne |
| **Frekvence** | 50 Hz = přímo ze sítě, jiná hodnota = motor na měniči |

### Tipy z praxe

- U motoru na měniči měřák ukáže frekvenci měniče (např. 25 Hz). Pod 20 Hz ji nenajde.
- Přes tenký plechový kryt to obvykle funguje.
- Neměř u kabelů nebo skříně s měničem. Mají vlastní střídavé pole, které s otáčením motoru nesouvisí.
- Dva běžící motory vedle sebe se navzájem ovlivňují, měř co nejblíž a v ose toho správného.
- Jednofázové motory dávají eliptické pole. Výsledek závisí na poloze, ber ho jen orientačně.

---

## 8. Řešení problémů

| Problém | Příčina / řešení |
|---|---|
| „Chybí senzor“ | zkontroluj vodiče CN1, napájení 3,3 V. Na displeji je výpis nalezených I2C adres |
| Pole i daleko od motoru nad 0,5 µT | rušení z vlastního napájení. Zkruť vodiče a odveď je od výstupku |
| Dotyk nereaguje nebo kliká sám | rámeček tlačí na dotykovou vrstvu, podlož CYD |
| Text vzhůru nohama | `SCREEN_FLIP` v `config.h` |
| Napětí na displeji nesedí | `BAT_CAL` v `config.h` |
| `pio` není rozpoznaný příkaz | použij PlatformIO terminál ve VS Code |
| OTA: „Host not found“ | v `upload_port` použij IP adresu z displeje |
