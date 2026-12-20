// Площадка без крышки на 4 модуля огней ANMBEST D4184 (34×17 мм, высота с клеммами ~12 мм).
// Модуль: слева (x=0) штырьки TRIG/PWM и GND, справа две клеммы:
//   OUT− OUT+ (провода выходят вбок, в +Y), DC− DC+ (провода в −Y).
// Раскладка 2×2:
//   верхний ряд — клеммы DC смотрят вниз, в середину; OUT — наружу (вверх);
//   нижний ряд повёрнут на 180° — DC смотрят вверх, в середину; OUT — наружу (вниз).
//   В середине — общие +12 В и минус (WAGO на 5 проводов или пайка), прихватить стяжкой.
// Крепление модулей без винтов: плата ложится на рельсы и защёлкивается под 4 крючка
//   (2 по углам у штырьков, 2 по бокам посередине). Снять — отогнуть крючки у штырьков.
// Площадка к кузову — 2 самореза посередине (или двусторонний скотч).
//
// part: "tray" — площадка, "test" — одно гнездо (проверка защёлки, ~20 мин), "all" — вид с модулями

$fn = 40;
part = "all";

modL = 34; modW = 17; pcbT = 1.6;
baseT = 2.2;                 // толщина площадки
railH = 3.5;                 // плата над площадкой: под ней пайка штырьков и клемм
pcbZ = baseT + railH;        // низ платы
pcbTop = pcbZ + pcbT;
blockTop = pcbZ + 12;
clr = 0.3;                   // зазор вокруг платы

hookOver = 0.5;              // насколько крючок заходит на плату
fingT = 1.0;                 // толщина пружинящего пальца
hookH = 1.2;                 // высота крючка над платой (со скосом)

endIn = clr + fingT;         // сколько гнездо занимает за краем платы со стороны штырьков
endOut = clr + 1.6;          // ... со стороны клемм (упоры)
sideOut = clr + fingT;       // ... по бокам

gapX = 3;                    // между модулями в ряду: клеммы могут свисать за плату до ~2 мм
midGap = 8;                  // между рядами: провода питания DC (у рядов они в разных местах)
edge = 1.5;                  // поля площадки

pitchX = endIn + modL + endOut + gapX;
L = 2*edge + 2*(endIn + modL + endOut) + gapX;
W = 2*edge + 2*(modW + 2*sideOut) + midGap;

rowB_y = edge + sideOut;                       // нижний ряд (повёрнут на 180°)
rowA_y = rowB_y + modW + 2*sideOut + midGap;   // верхний ряд
// у повёрнутого модуля штырьки справа: сдвигаем так, чтобы гнёзда стояли на тех же местах
function modX(k, rot) = edge + k*pitchX + (rot == 0 ? endIn : endOut);
mods = [for (k = [0, 1]) [modX(k, 0), rowA_y, 0], for (k = [0, 1]) [modX(k, 180), rowB_y, 180]];

module at_mod(m) {
  translate([m[0], m[1], 0])
    if (m[2] == 0) children();
    else translate([modL, modW, 0]) rotate([0, 0, 180]) children();
}

// пружинящий палец с крючком; стоит снаружи края платы, крючок смотрит в +X (на плату)
module finger(wd) {
  cube([fingT, wd, pcbTop + 0.15 + hookH + 0.6 - baseT + 0.01]);
  translate([0, 0, pcbTop + 0.15 - baseT]) hull() {
    cube([fingT + clr + hookOver, wd, 0.6]);
    translate([0, 0, hookH + 0.6 - 0.01]) cube([fingT, wd, 0.01]);
  }
}

// гнездо в координатах модуля (плата 0..modL × 0..modW, штырьки у x=0), z от верха площадки
module seat() {
  translate([0, 0, baseT - 0.01]) {
    // рельсы под длинными краями платы
    for (y = [0, modW - 1.8]) translate([1, y, 0]) cube([modL - 2, 1.8, railH + 0.01]);
    // 2 защёлки по углам у штырьков (там на плате только отверстия)
    for (y = [0.6, modW - 0.6 - 3.5]) translate([-clr - fingT, y, 0]) finger(3.5);
    // 2 защёлки по бокам посередине (у транзисторов края платы свободны)
    translate([18 + 2, -clr - fingT, 0]) rotate([0, 0, 90]) finger(4);
    translate([18 - 2, modW + clr + fingT, 0]) rotate([0, 0, -90]) finger(4);
    // упоры у клемм — только до уровня платы, чтобы не задеть свисающие клеммы
    for (y = [0.5, modW - 0.5 - 3]) translate([modL + clr, y, 0]) cube([1.6, 3, pcbTop - 0.3 - baseT + 0.01]);
  }
}

// прорезь под стяжку (поперёк X)
module tie_slot(x, y) { translate([x - 2, y - 1, -1]) cube([4, 2, baseT + 2]); }

module tray() {
  difference() {
    hull() for (x = [3, L - 3]) for (y = [3, W - 3]) translate([x, y, 0]) cylinder(r = 3, h = baseT);
    // 2 самореза к кузову посередине, потай
    for (x = [10, L - 10]) translate([x, W/2, 0]) {
      translate([0, 0, -1]) cylinder(d = 3.4, h = baseT + 2);
      translate([0, 0, baseT - 1.7]) cylinder(d1 = 3.4, d2 = 6.6, h = 1.71);
    }
    // облегчение под платами
    for (m = mods) at_mod(m) translate([6, 4, -1]) cube([modL - 12, modW - 8, baseT + 2]);
  }
  for (m = mods) at_mod(m) seat();
}

module test_seat() {
  difference() {
    translate([-endIn - 3, -sideOut - 3, 0]) cube([modL + endIn + endOut + 6, modW + 2*sideOut + 6, baseT]);
    translate([6, 4, -1]) cube([modL - 12, modW - 8, baseT + 2]);
  }
  seat();
}

module mod_ghost(m) {
  at_mod(m) {
    color("RoyalBlue", 0.8) translate([0, 0, pcbZ]) cube([modL, modW, pcbT]);
    color("DeepSkyBlue") translate([modL - 10, 0, pcbTop]) cube([11, modW, blockTop - pcbTop]);
    color("Gold") for (y = [6, 11]) translate([3.5, y, pcbTop]) cylinder(d = 0.8, h = 8);
  }
}

if (part == "tray") tray();
if (part == "test") test_seat();
if (part == "all") { color("Orange") tray(); for (m = mods) mod_ghost(m); }
echo(str("площадка ", L, " x ", W, " мм"));
