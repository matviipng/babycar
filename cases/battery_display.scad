// ЧЕРНОВИК: накладка на АКБ с дисплеем CYD (ESP32-2432S028R) сверху.
// Крепится на 2 родных ушка прижима АКБ (шурупы через 150 мм), прижимает АКБ сверху.
// Все размеры ниже со знаком «?» — уточнить замерами.
// TODO (решено 2026-12-05): карман под СВОЮ понижайку дисплея MP1584 (~22×17×4 мм) + место под
//   держатель предохранителя 1 А; питание CYD прямо от АКБ, 5 В на VIN разъёма питания CYD.
//
// Координаты: центр накладки — (0,0); X — вдоль линии шурупов, Y — поперёк; z=0 — верх АКБ.
// part: "cover" (печатать верхом вниз не нужно — как нарисовано), "all" — вид с АКБ и дисплеем

$fn = 40;
part = "all";

// ---- замеры (уточнить) ----
earSpan  = 150;    // между шурупами ушек, центр–центр
earY     = 0;      // ?  смещение линии шурупов от середины накладки поперёк (+ — к минусовой клемме)
earZ     = 0;      // ?  верх ушка относительно верха АКБ (минус — ниже АКБ)
earScrew = 4.0;    // ?  шуруп в ушке (отверстие на 0.5 больше)
batL = 130; batW = 100;   // ?  АКБ (вид в сборе)
termH = 18;        // ?  клеммы с надетыми проводами над верхом АКБ

// ---- дисплей CYD ----
cydL = 86; cydW = 50; cydT = 1.6;
cydHoleIn = 3.5;   // ?  центры отверстий от краёв платы (проверить на плате)
cydHoleD  = 2.6;   // под саморез M3 в пластик
cydUnder  = 6;     // под платой: модуль ESP32, разъёмы — место
cydTop    = 5;     // над платой: стекло экрана

// ---- накладка ----
W = 90;            // ширина (поперёк)
T = 3;             // толщина плиты
H = termH + 4;     // плита над верхом АКБ — чтобы не задеть клеммы
padL = 16;         // площадки под шурупы по краям
L = earSpan + padL;

module plate() {
  // плита с рёбрами снизу для жёсткости
  translate([-L/2, -W/2, H]) cube([L, W, T]);
  for (y = [-W/2 + 1, -1, W/2 - 3]) translate([-L/2 + padL, y, H - 6]) cube([L - 2*padL, 2, 6.01]);
}

module legs() {
  // стойки к ушкам
  for (s = [-1, 1]) translate([s*earSpan/2, earY, earZ]) difference() {
    cylinder(d = 12, h = H + T - earZ);
    translate([0, 0, -1]) cylinder(d = earScrew + 0.5, h = 100);
  }
  // 2 ноги в середине давят на АКБ (не над клеммами — их место уточнить)
  for (y = [-W/4, W/4]) translate([0, y, 0]) cylinder(d = 10, h = H + 0.01);
}

// ---- рамка дисплея: закрывает всю плату, видно только экран ----
// Плата без винтов: лежит углами на 4 подушках, рамка прижимает её сверху за края стекла.
// Рамка крепится к плите 4 саморезами M3×10 снизу, через плиту.
winW = 59; winH = 45;  // ?  окно = видимая часть экрана 57.6×43.2 + запас
winOffX = 0;           // ?  смещение экрана от середины платы (уточнить по плате)
bzWall = 2.4; bzTop = 2;
bzIn = [cydL + 1, cydW + 1];
bzH = cydUnder + cydT + cydTop;           // от плиты до низа верхней стенки
bzR = 6;                                  // скругление углов
bzScrew = [cydL/2 + 3.2, cydW/2 + 3.2];   // саморезы в углах, снаружи платы
bzOut = [cydL + 2*(3.2 + 3.5), cydW + 2*(3.2 + 3.5)];

module rbox(sz, r, h) {
  hull() for (sx = [-1, 1]) for (sy = [-1, 1]) translate([sx*(sz[0]/2 - r), sy*(sz[1]/2 - r), 0]) cylinder(r = r, h = h);
}

// рамка в координатах сборки (низ — на плите)
module bezel() {
  zb = H + T;
  translate([0, 0, zb]) difference() {
    rbox(bzOut, bzR, bzH + bzTop);
    translate([-bzIn[0]/2, -bzIn[1]/2, -1]) cube([bzIn[0], bzIn[1], bzH + 1]);
    // окно экрана со скосом наружу
    translate([winOffX, 0, bzH - 0.01]) hull() {
      translate([-winW/2, -winH/2, 0]) cube([winW, winH, 0.01]);
      translate([-winW/2 - bzTop, -winH/2 - bzTop, bzTop + 0.02]) cube([winW + 2*bzTop, winH + 2*bzTop, 0.01]);
    }
    for (sx = [-1, 1]) for (sy = [-1, 1]) translate([sx*bzScrew[0], sy*bzScrew[1], -1]) cylinder(d = 2.6, h = 12);
  }
}

module cyd_mount() {
  // 4 подушки под углами платы (высота — место под модулем ESP32 и разъёмами)
  zb = H + T;
  for (sx = [-1, 1]) for (sy = [-1, 1])
    translate([sx*(cydL/2 - 3) - 3, sy*(cydW/2 - 3) - 3, zb - 0.01]) cube([6, 6, cydUnder + 0.01]);
}

module cover() {
  difference() {
    union() { plate(); legs(); cyd_mount(); }
    // проход проводов дисплея вниз (под платой)
    translate([-15, -8, H - 7]) cube([30, 16, T + 8]);
    // саморезы рамки снизу через плиту
    for (sx = [-1, 1]) for (sy = [-1, 1]) translate([sx*bzScrew[0], sy*bzScrew[1], H - 10]) cylinder(d = 3.4, h = 20);
    // головки шурупов в площадках
    for (s = [-1, 1]) translate([s*earSpan/2, earY, H + T - 2]) cylinder(d = 9, h = 3);
    // вентиляция АКБ
    for (x = [-L/2 + padL + 4 : 6 : -cydL/2 - 8]) for (sx = [-1, 1]) translate([sx*x, -W/2 + 8, H - 7]) cube([3, W - 16, T + 8]);
  }
}

if (part == "cover") cover();
// рамку печатать лицом вниз — лицевая сторона будет гладкой
if (part == "bezel") translate([0, 0, H + T + bzH + bzTop]) rotate([180, 0, 0]) bezel();
if (part == "all") {
  color("DimGray", 0.6) translate([-batL/2, -batW/2, -60]) cube([batL, batW, 60]);
  color("Orange") cover();
  color("Gold") translate([-cydL/2, -cydW/2, H + T + cydUnder]) cube([cydL, cydW, cydT]);
  color("Black") translate([-35, -25, H + T + cydUnder + cydT]) cube([70, 50, cydTop - 0.3]);
  color("RoyalBlue") translate([-57.6/2, -43.2/2, H + T + cydUnder + cydT + cydTop - 0.29]) cube([57.6, 43.2, 0.1]);
  color("DarkSlateGray") bezel();
}
