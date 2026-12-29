# Bezkontaktní tester směru otáčení 1f a 3f motorů

Ruční měřák, který z rozptylového magnetického pole běžícího motoru pozná, jestli se motor točí
**DOPRAVA (CW)**, nebo **DOLEVA (CCW)**. Není potřeba sundávat kryt ventilátoru ani vidět na hřídel.
Funguje i u motorů na frekvenčním měniči (20–90 Hz).

<p align="center">
  <img src="docs/foto_mereni.jpg" width="45%" alt="Měření na čerpadle s frekvenčním měničem">
  <img src="docs/foto_mereni2.jpg" width="45%" alt="Měření na motoru dmychadla">
</p>

- deska **CYD ESP32-2432S028** (2,8" dotykový displej, verze s USB-C a micro-USB)
- magnetometr **QMC5883P** (modul HW-127 / GY-271 s čipem „5883P“) ve výstupku nad displejem
- článek **18650**, nabíjení přes USB-C (TP4056), step-up MT3608
- 3D tištěné pouzdro do jedné ruky (OpenSCAD, parametrické)
- česká grafika, aktualizace firmwaru přes WiFi (OTA)

👉 **Návod na stavbu krok za krokem: [docs/STAVBA.md](docs/STAVBA.md)**

## Jak to funguje

Stator trojfázového motoru vytváří točivé magnetické pole. Jeho malá část vystupuje i z čela motoru
(přes kryt ventilátoru) a otáčí se stejným směrem jako rotor.

Magnetometr vzorkuje pole asi 550–650× za sekundu. Firmware:

1. odstraní stejnosměrnou složku (pole Země, zmagnetizovaná ocel),
2. banka synchronních detektorů (lock-in) s Hannovým oknem 200 ms najde nejsilnější frekvenci
   v rozsahu 20–90 Hz (síť 50 Hz nebo výstup měniče),
3. ze vzájemné fáze složek X a Y na této frekvenci určí, kam se vektor pole otáčí,
4. výsledek průměruje přes 1 s a spočítá **jistotu** („kruhovost“ pole: 100 % = čistě točivé pole).

Rušení z elektroniky na jiných frekvencích (obnova displeje, harmonické) se tím potlačí.

## Struktura repozitáře

```
firmware/     PlatformIO projekt (Arduino, ESP32)
  src/        zdrojové kódy, nastavení v config.h
  data/       předgenerované fonty s češtinou
  tools/      generátor fontů
hardware/     OpenSCAD model pouzdra, STL pro tisk, náhledy
docs/         návod na stavbu, fotky
```

## Rychlý start

```
git clone https://github.com/Cdcomtom/tester.git
cd firmware
copy src\wifi_secrets.example.h src\wifi_secrets.h     (Linux/Mac: cp)
pio run -e cyd2usb -t upload
```

Podrobnosti (zapojení, tisk, kalibrace, OTA) jsou v [docs/STAVBA.md](docs/STAVBA.md).

## Omezení

- Spolehlivé hlavně u **3f asynchronních motorů**. U jednofázových motorů je pole eliptické a výsledek
  závisí na poloze měřáku.
- Dva motory těsně vedle sebe se navzájem ovlivňují.
- Těsně u ocelového krytu bývá pole zkreslené. Nejlepší výsledky jsou **5–25 cm od čela v ose hřídele**.
- Pod 20 Hz (měnič na velmi nízkých otáčkách) frekvenci nenajde.
- Před prvním použitím je nutná jednorázová kalibrace na motoru se známým směrem (záleží na osazení čipu).

## Bezpečnost

Měří se bezkontaktně, ale pracuješ u točících se strojů pod napětím. Dodržuj pravidla pro práci
u elektrických zařízení a měřák nestrkej do mřížky ventilátoru.

## Licence

[MIT](LICENSE)
