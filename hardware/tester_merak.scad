// Tester směru otáčení – měřák do jedné ruky
// Hlava s displejem CYD (ESP32-2432S028), nad displejem výstupek se senzorem QMC5883P,
// pod hlavou rukojeť s LiPo článkem, nabíječkou a vypínačem.
// Měří se přiložením HORNÍ HRANY výstupku (značka ⊕) na čelo motoru, displej je celou dobu vidět shora.
//
// Díly (proměnná `part`):
//   "horni"        – horní polovina: rámeček displeje, nápis ▲ K MOTORU (tisk čelem dolů)
//   "spodni"       – spodní polovina: záda, spojovací trubky, slot senzoru v horní hraně, baterie, nabíječka, vypínač (tisk zády dolů)
//   "sestava"      – složený měřák
//   "rozlozeno"    – obě poloviny vedle sebe
//   "moduly"       – rozložený náhled s orientačně vloženými moduly
//   "moduly_shora" – pohled do spodní poloviny s moduly (bez CYD)
//
// !!! Před tiskem změř šuplérou CYD, modul senzoru, baterii, TP4056 a vypínač a uprav parametry !!!
// Souřadnice: x = šířka, y = podél měřáku (výstupek v záporném y, rukojeť v kladném), z = tloušťka (0 = záda).

part = "sestava";
$fn = 48;

// ---------------- CYD ----------------
// podle výkresu ESP32-2432S028R: DPS 86,1 x 49,9 mm, díry Ø3,2 mm, středy 4,0 mm od hran (rozteč 78 x 42)
pcb_l = 86.1;  pcb_w = 49.9;  pcb_t = 1.73;   // tloušťka změřena
hole_x = 4.0;  hole_y = 4.0;    // střed díry od hran DPS
lcd_h = 3.82;                   // výška displeje nad DPS (změřeno: DPS + displej 5,55 mm)
lcd_gap = 0.6;                  // mezera mezi čelem a dotykovou vrstvou – rámeček nesmí tlačit na dotyk!
win_l = 60.0;  win_w = 45.0;    // okno (aktivní plocha 57,6 x 43,2 + rezerva)
usb_end = -1;                   // konec DPS s USB konektory: -1 = vlevo (x = 0), +1 = vpravo
win_off = 1.95;                 // aktivní plocha: 16,2 mm od konce s USB, posun 1,95 mm OD USB (změřeno)
win_dx = -usb_end * win_off;    // posun okna od středu DPS podél delší hrany
win_dy = 0.0;                   // posun podél kratší hrany
comp_h = 5.0;                    // nejvyšší součástka na zadní straně DPS

// ---------------- výstupek se senzorem a rukojeť ----------------
nose_l = 24;          // délka výstupku nad displejem (odstup senzoru od DPS)
nose_w = 56;          // šířka výstupku
sens_t = 1.0;         // tloušťka horní hrany před senzorem
// modul HW-127 (19 x 13 mm) leží na šířku, stojí kolmo zády k horní hraně, piny míří do strany (+x)
mod_l = 19.6; mod_w = 13.4;   // rozměry + vůle
mod_d = 4.5;                  // hloubka slotu: DPS 1,6 + cín na zadní straně + součástky
chip_x = 8.1;                 // střed čipu od konce s dírami (bez pinů)
wire_gap = 8;                 // volné místo za pinovým koncem pro ohnutí vodičů
grip_w = 48;          // vnější šířka rukojeti (vedle článku 18650 musí být místo pro kolébkový vypínač)
grip_l = 95;          // délka rukojeti
neck_l = 18;          // délka přechodu hlava -> rukojeť

// ---------------- napájení ----------------
// článek 18650 v obalu (změřeno 70 x Ø20), leží podél rukojeti, posunutý k pravé stěně
bat_l = 70; bat_d = 20;
bat_y = 58;                                          // začátek článku (od horní hrany hlavy)
// TP4056 (změřeno): DPS 28 x 17 x 1 mm, USB-C 3,5 mm vysoký, zarovnaný s hranou DPS; v modelu + vůle
tp_l = 28.4; tp_w = 17.5; tp_pcb = 1.0; tp_h = tp_pcb + 3.5;
tp_usb_over = 0;                                      // přesah USB-C přes hranu DPS
tp_usb_w = 9.5; tp_usb_h = tp_h - tp_pcb + 0.6;
// kolébkový vypínač (změřeno 20 x 12 mm) v levém boku rukojeti, delší strana podél rukojeti
sw_l = 20.2; sw_w = 12.2;     // otvor pro tělo vypínače (zacvakne se do stěny 2 mm)
sw_y = 75;                    // vzdálenost středu vypínače od konce rukojeti
sw_depth = 16;                // hloubka těla vč. kontaktů (jen pro náhled)
mt_l = 37.5; mt_w = 16.25; mt_h = 5.98;   // MT3608 (změřeno)
mt_x = 16; mt_y = 12;                      // poloha MT3608 v hlavě (levý dolní roh desky)

// ---------------- konstrukce ----------------
wall = 2.0; plate = 2.0; floor_t = 2.0; clr = 0.5; r_out = 5;
clr_x = 1.5;          // vůle na kratších koncích DPS (přesah USB konektorů a slotu SD)
groove = 1.0; lip_h = 2.0; pilot = 2.5;
post_d = 5.0;         // sloupky pod DPS – u konce s USB je sklo displeje jen ~6,6 mm od hrany
                      // CYD se šroubuje jen do horního dílu: 4x M3 x 6 samořezný zezadu desky
joint_d = 9.0;        // sloupky pro spojení dílů: 5x M3 x 18 (metrický) zespodu do zatavovací matice
insert_d = 4.0;       // otvor pro zatavovací matici M3 (pro vnější Ø 4,6–5 mm; uprav podle svých matic)
insert_h = 6.0;       // hloubka otvoru pro matici
in_l = pcb_l + 2 * clr_x;  in_w = pcb_w + 2 * clr;
head_l = in_l + 2 * wall;          // šířka hlavy (x)
head_w = in_w + 2 * wall;          // výška hlavy (y)
top_h = plate + lcd_gap + lcd_h + pcb_t;     // horní polovina končí na zadní straně DPS
bot_h = 18.0;                      // spodní polovina vč. zad (vnitřní výška celkem ~21,5 mm kvůli 18650)
cx = head_l / 2;
bat_x = cx + grip_w / 2 - wall - 0.5 - bat_d / 2;   // osa článku 18650
slot_x0 = cx - chip_x - 0.3;  // začátek slotu senzoru → čip vyjde přesně pod značku ⊕
y_end = head_w + neck_l + grip_l;  // konec rukojeti
sens_z = floor_t + mod_w / 2;      // výška středu senzoru nad zády

// spojovací body (souřadnice spodního dílu) – mimo DPS, co nejdál od senzoru
joints = [
  [cx - 32, -3], [cx + 32, -3],              // vedle výstupku
  [cx - 28, head_w + 4.5], [cx + 28, head_w + 4.5],   // ramena u rukojeti
  [cx - 12, head_w + neck_l + grip_l - 10]   // konec rukojeti (vedle nabíječky)
];
holes = [[hole_x, hole_y], [pcb_l - hole_x, hole_y], [hole_x, pcb_w - hole_y], [pcb_l - hole_x, pcb_w - hole_y]];
module at_pcb() { translate([wall + clr_x, wall + clr, 0]) children(); }

// 2D obrys měřáku
module outline(o = 0) {
  offset(r = o) offset(r = r_out) offset(delta = -r_out) union() {
    square([head_l, head_w]);
    hull() {                                   // výstupek nad displejem
      translate([cx - nose_w / 2, -nose_l]) square([nose_w, nose_l]);
      square([head_l, 8]);
    }
    hull() {                                   // přechod do rukojeti
      translate([0, head_w - 10]) square([head_l, 10]);
      translate([cx - grip_w / 2, head_w + neck_l]) square([grip_w, 1]);
    }
    translate([cx - grip_w / 2, head_w]) square([grip_w, neck_l + grip_l]);
  }
}
module inner2d() { outline(-wall); }

// ---------------- horní polovina ----------------
module horni() {
  difference() {
    union() {
      difference() {
        linear_extrude(top_h) outline();
        translate([0, 0, plate]) linear_extrude(top_h) inner2d();
      }
      at_pcb() for (h = holes) translate([h[0], h[1], 0]) cylinder(d = post_d, h = plate + lcd_gap + lcd_h);
      // spojovací sloupky (horní díl je při skládání otočený kolem podélné osy → x zrcadlově)
      for (j = joints) translate([head_l - j[0], j[1], 0]) cylinder(d = joint_d, h = top_h);
    }

    // okno displeje (prochází čelem) se zkosením
    at_pcb() translate([pcb_l / 2 + win_dx, pcb_w / 2 + win_dy, 0]) hull() {
      translate([0, 0, plate / 2 + 0.5]) cube([win_l, win_w, plate + 1], center = true);
      translate([0, 0, -0.5]) cube([win_l + 2 * plate, win_w + 2 * plate, 1], center = true);
    }
    at_pcb() for (h = holes) translate([h[0], h[1], plate - 1]) cylinder(d = pilot, h = 20);
    // otvory pro zatavovací matice (vkládají se ze strany spoje) + průchod pro konec šroubu
    for (j = joints) translate([head_l - j[0], j[1], 0]) {
      translate([0, 0, top_h - insert_h]) cylinder(d = insert_d, h = insert_h + 1);
      translate([0, 0, plate - 1]) cylinder(d = 3.2, h = 20);
    }
    // nápis u horní hrany, čitelný zepředu, když držíš měřák rukojetí dolů (tisk čelem dolů → zrcadlově)
    translate([cx, -nose_l + 7.0, -0.01]) mirror([0, 1, 0]) linear_extrude(0.6)
      text("▲ K MOTORU", size = 4.2, font = "DejaVu Sans:style=Bold", halign = "center", valign = "baseline");
    // drážka zámku
    translate([0, 0, top_h - lip_h]) linear_extrude(lip_h + 1) outline(-wall + groove);
    // vroubky na rukojeti
    for (i = [0:5]) translate([cx - grip_w / 2 - 1, head_w + neck_l + 20 + i * 9, 0])
      rotate([0, 90, 0]) cylinder(d = 2.4, h = grip_w + 2);
  }
}

// ---------------- spodní polovina ----------------
module spodni() {
  difference() {
    union() {
      difference() {
        linear_extrude(bot_h) outline();
        translate([0, 0, floor_t]) linear_extrude(bot_h) inner2d();
      }
      // zámek
      translate([0, 0, bot_h - 0.01]) linear_extrude(lip_h - 0.2) difference() {
        outline(-wall + groove - 0.15);
        outline(-wall - 0.1);
      }
      // spojovací trubky
      for (j = joints) translate([j[0], j[1], 0]) cylinder(d = joint_d, h = bot_h);
      // slot senzoru u horní hrany: modul stojí kolmo, zády k hraně, součástkami k displeji
      translate([slot_x0 - 1.5, -nose_l + wall - 0.01, floor_t]) difference() {
        cube([mod_l + wire_gap + 3, sens_t + mod_d + 1.5 - wall, mod_w]);
        // slot pro desku + prostor pro vodiče za pinovým koncem
        translate([1.5, sens_t - wall, -1]) cube([mod_l + wire_gap, mod_d, mod_w + 2]);
        // zadní lišta drží jen část desky bez pájecích plošek; u pinů je otevřeno pro vodiče
        translate([1.5 + mod_l - 4.5, -1, -1]) cube([wire_gap + 10, 20, mod_w + 2]);
        translate([5, -1, 4]) cube([mod_l - 12, 20, mod_w]);   // okénko v liště
      }
      // vodítka MT3608 (deska se zasune mezi lišty, pojistit páskou)
      translate([mt_x - 1.5, mt_y - 1.5, floor_t]) difference() {
        cube([mt_w + 0.6 + 3, mt_l + 0.6 + 3, 2.5]);
        translate([1.5, 1.5, -1]) cube([mt_w + 0.6, mt_l + 0.6, 5]);
        translate([4, -1, -1]) cube([mt_w + 0.6 - 5, mt_l + 6, 5]);   // průchod vodičů na koncích
      }
      // kolébka článku 18650 – dvě sedla a zarážky na koncích
      for (yy = [bat_y + 8, bat_y + bat_l - 18]) translate([bat_x - bat_d / 2 - 1.5, yy, floor_t]) difference() {
        cube([bat_d + 3, 10, bat_d / 2]);
        translate([bat_d / 2 + 1.5, -1, bat_d / 2 + 0.3]) rotate([-90, 0, 0]) cylinder(d = bat_d + 0.6, h = 12);
      }
      for (yy = [bat_y - 2, bat_y + bat_l + 0.6]) translate([bat_x - 6, yy, floor_t]) cube([12, 1.6, 6]);
      // vodítko TP4056 na konci rukojeti (USB-C ven koncem rukojeti)
      translate([cx + 6 - tp_w / 2 - 1.5, y_end - wall - tp_usb_over - tp_l, floor_t]) difference() {
        cube([tp_w + 3, tp_l, 2.6]);
        translate([1.5, -1, 1.0]) cube([tp_w, tp_l + 2, 5]);
        translate([3.0, -1, -1]) cube([tp_w - 3, tp_l + 2, 5]);
      }
    }
    // spojovací šrouby + zahloubení hlavy zespodu
    for (j = joints) translate([j[0], j[1], 0]) {
      translate([0, 0, -1]) cylinder(d = 3.4, h = 50);
      translate([0, 0, -1]) cylinder(d = 6.2, h = 4);
    }
    // zeslabená horní hrana před senzorem
    translate([slot_x0, -nose_l + sens_t, floor_t]) cube([mod_l, wall - sens_t + 0.02, mod_w + 0.5]);
    // značka středu senzoru na horní hraně (kroužek s křížkem)
    translate([cx, -nose_l + 0.6 - 0.01, sens_z]) rotate([90, 0, 0]) {
      difference() {
        cylinder(d = 11, h = 0.6);
        translate([0, 0, -1]) cylinder(d = 8.6, h = 3);
      }
      translate([-0.6, -2.8, 0]) cube([1.2, 5.6, 0.6]);
      translate([-2.8, -0.6, 0]) cube([5.6, 1.2, 0.6]);
    }
    // USB-C nabíječky (konec rukojeti)
    translate([cx + 6 - tp_usb_w / 2, y_end - wall - 1, floor_t + 1.0 + tp_pcb - 0.3]) cube([tp_usb_w, wall + 2, tp_usb_h]);
    // vypínač v boku rukojeti (levý bok)
    translate([cx - grip_w / 2 - 1, y_end - sw_y - sw_l / 2, floor_t + 2]) cube([wall + 2, sw_l, sw_w]);
  }
}

// ---------------- orientační moduly (jen pro náhled) ----------------
module moduly(cyd_lift = 0, show_cyd = true, top_lift = 0) {
  pcb_z = bot_h + cyd_lift;
  if (show_cyd) at_pcb() {
    color("gold") translate([0, 0, pcb_z]) cube([pcb_l, pcb_w, pcb_t]);
    color("black") translate([(pcb_l - 69.2) / 2, 0, pcb_z + pcb_t]) cube([69.2, pcb_w, lcd_h - 0.5]);
    color("royalblue") translate([pcb_l / 2 + win_dx - 57.6 / 2, pcb_w / 2 + win_dy - 43.2 / 2, pcb_z + pcb_t + lcd_h - 0.5])
      cube([57.6, 43.2, 0.3]);
    color("darkgray") translate([pcb_l / 2 - 9, 14, pcb_z - 3.2]) cube([18, 25.5, 3.2]);    // ESP32 modul
  }
  // senzor QMC5883P u horní hrany – stojí kolmo, zády k hraně, součástkami k displeji
  translate([slot_x0 + 0.3, -nose_l + sens_t + 0.1, floor_t + 0.2]) {
    color("purple") cube([19, 1.6, 13]);
    color("black") translate([chip_x - 1.5, 1.6, 13 / 2 - 1.5]) cube([3, 0.9, 3]);
    for (i = [0:4]) color("silver") translate([19 - 2, 1.6, 1.5 + i * 2.54]) cube([1.2, 1, 1.2]);   // pájecí plošky
    color("red") translate([19 - 1.8, 2.6, 1.5]) cube([0.8, 6, 0.8]);                                // vodič dozadu
  }
  // MT3608 step-up v hlavě
  translate([mt_x + 0.3, mt_y + 0.3, floor_t]) {
    color("darkgreen") cube([mt_w, mt_l, 1.6]);
    color("dimgray") translate([4, 20, 1.6]) cube([7.5, 7.5, mt_h - 1.6]);      // cívka
    color("deepskyblue") translate([3, 8, 1.6]) cube([9.5, 10, 4.8]);          // trimr
  }
  // LiPo článek v rukojeti
  color("lightskyblue") translate([bat_x, bat_y, floor_t + bat_d / 2 + 0.3]) rotate([-90, 0, 0]) cylinder(d = bat_d, h = bat_l);
  // TP4056 s USB-C na konci rukojeti
  translate([cx + 6 - 17 / 2, y_end - wall - tp_usb_over - 28, floor_t + 1.0]) {
    color("blue") cube([17, 28, tp_pcb]);
    color("silver") translate([17 / 2 - 4.5, 28 - 7 + tp_usb_over, tp_pcb]) cube([9, 7, tp_h - tp_pcb]);
  }
  // vypínač
  color("red") translate([cx - grip_w / 2 - 2, y_end - sw_y - 21 / 2, floor_t + 2 - 1.5]) cube([2, 21, 15]);   // rámeček + kolébka
  color("black") translate([cx - grip_w / 2 + wall, y_end - sw_y - 20 / 2, floor_t + 2]) cube([sw_depth - wall, 20, 12]);
}

// ---------------- výběr ----------------
if (part == "horni") horni();
else if (part == "spodni") spodni();
else if (part == "rozlozeno") { spodni(); translate([head_l + 15, 0, 0]) horni(); }
else if (part == "moduly") {
  color("silver", 0.9) spodni();
  moduly(cyd_lift = 30, top_lift = 65);
  color("dimgray", 0.45) translate([head_l, 0, bot_h + top_h + 65]) rotate([0, 180, 0]) horni();
}
else if (part == "moduly_shora") { color("silver") spodni(); moduly(show_cyd = false); }
else {
  color("silver") spodni();
  color("dimgray") translate([head_l, 0, bot_h + top_h]) rotate([0, 180, 0]) horni();
}
