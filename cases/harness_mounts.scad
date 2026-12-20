// BabyCar — крепления 5-точечного ремня (стропа 25 мм, конец без петли).
// Каждый ремень обматывается вокруг перекладины и уходит обратно в свой регулятор.
//  1) спинка, окна 48.6 x 20.3: заглушка спереди (прорезь под стропу) + планка-«тогл» сзади.
//     Стропу обернуть вокруг планки, планку торцом протолкнуть в окно и повернуть поперёк —
//     она упирается в стенку слева/справа от окна. Снять — повернуть и вытащить.
//  2) сиденье, штатное место: пластина на 2 штатных самореза (центры ~112.5) + мостик под стропу.
part = "bars";    // plug | bar | bars | dam | dam_print | plate
$fn = 48;

// ---- стропа ----
webW = 25; webT = 1.3;

// ---- спинка ----
winW = 48.6; winH = 20.3;      // окно
plugD = 5;                     // сколько заходит в окно (толщина стенки неизвестна — короче, чтобы не упиралось)
flange = 4; flT = 2.4;         // бортик вокруг окна
slotW = webW + 3; slotH = 2 * webT + 3.5;   // прорезь под стропу туда-обратно
barL = 70; barH = 10; barT = 12;            // планка за стенкой: 76 → 70 (по 3 мм с торцов — встаёт в штатный паз)
barSlitL = webW + 1.0; barSlitW = 1.8;      // щель впритык под стропу 25x1.3 — не болтается
barRamp = 3;                                // рёбра-откосы 45° на ступеньках 12→8 (там концентратор)
barMidL = 36;                               // середина полной толщины (по эскизу ~половина длины)
barEndT = barT * 2 / 3;                     // концы: срезана треть толщины сверху (12 → 8), низ ровный

// ---- нижняя пластина ----
scC = 112.5;                   // центры саморезов (123.39 - 10.93)
scD = 3.8; scSlot = 1.5;       // отверстие + запас ±1.5 вдоль
headD = 8; headH = 2;          // под шляпку
pW = 129; pH = 24; pT = 5; pR = 5;
brIn = webW + 3;               // мостик: проём под стропу
brGap = 4.5;                   // высота проёма
brPost = 7; brBar = 7; brD = 12;   // стойки, толщина перекладины, глубина мостика

module rrect(w, h, r) { offset(r) offset(-r) square([w, h], center = true); }

module plug() {   // бортиком на стол
  difference() {
    union() {
      linear_extrude(flT) rrect(winW + 2 * flange, winH + 2 * flange, 3);
      linear_extrude(flT + plugD) rrect(winW - 0.5, winH - 0.5, 1.5);
      // рёбра на натяг
      for (sx = [-1, 1], sy = [-1, 1]) translate([sx * (winW / 2 - 8), sy * (winH / 2 - 0.25), flT])
        cylinder(d = 1.2, h = plugD, $fn = 12);
    }
    // прорезь под стропу, скруглённые кромки
    translate([0, 0, -1]) linear_extrude(flT + plugD + 2) rrect(slotW, slotH, slotH / 2 - 0.01);
    translate([0, 0, -0.01]) linear_extrude(1.2, scale = [slotW / (slotW + 2.4), slotH / (slotH + 2.4)])
      rrect(slotW + 2.4, slotH + 2.4, slotH / 2 + 1.19);
    // облегчение рамки
    for (sx = [-1, 1]) translate([sx * (winW / 2 + slotW / 2) / 2 + sx * 0, 0, flT])
      linear_extrude(plugD + 1) rrect((winW - slotW) / 2 - 5, winH - 6, 1);
  }
}

// плашмя на стол. Ширина 10 (было 16, по 3 мм с боков), середина 12 толщиной, концы 8.
// Щель под стропу — СБОКУ: насквозь через ширину, посередине толщины.
module slit2d(dl, dw) rrect(barSlitL + dl, barSlitW + dw, (barSlitW + dw) / 2 - 0.01);
module bar() {
  difference() {
    hull() for (sx = [-1, 1]) translate([sx * (barL / 2 - barH / 2), 0, 0])
      linear_extrude(barT) circle(d = barH);
    // концы срезаны сверху на треть толщины, ступенька — откосом 45° (ребро жёсткости)
    for (sx = [-1, 1]) mirror([sx < 0 ? 1 : 0, 0, 0])
      translate([0, (barH + 2) / 2, 0]) rotate([90, 0, 0]) linear_extrude(barH + 2)
        polygon([[barMidL / 2, barT + 1], [barMidL / 2 + barRamp, barEndT], [barL, barEndT], [barL, barT + 1]]);
    // щель сбоку насквозь
    translate([0, 0, barT / 2]) rotate([90, 0, 0]) linear_extrude(barH + 2, center = true) slit2d(0, 0);
    // фаски по кромкам щели с обеих сторон — стропа не перетирается
    for (sy = [-1, 1]) hull() {
      translate([0, sy * barH / 2, barT / 2]) rotate([90, 0, 0]) linear_extrude(0.02, center = true) slit2d(1.2, 1.2);
      translate([0, sy * (barH / 2 - 0.8), barT / 2]) rotate([90, 0, 0]) linear_extrude(0.02, center = true) slit2d(0, 0);
    }
  }
}

module crotch() {
  difference() {
    union() {
      linear_extrude(pT) rrect(pW, pH, pR);
      // мостик: две стойки + перекладина
      for (sx = [-1, 1]) translate([sx * (brIn / 2 + brPost / 2), 0, 0])
        linear_extrude(pT + brGap + brBar) rrect(brPost, brD, 1.5);
      translate([0, 0, pT + brGap]) linear_extrude(brBar) rrect(brIn + 2 * brPost, brD, 1.5);
    }
    for (sx = [-1, 1]) translate([sx * scC / 2, 0, 0]) {
      translate([0, 0, -1]) linear_extrude(pT + 2) hull() for (d = [-scSlot, scSlot]) translate([d, 0]) circle(d = scD);
      translate([0, 0, pT - headH]) linear_extrude(headH + 1) hull() for (d = [-scSlot, scSlot]) translate([d, 0]) circle(d = headD);
    }
    // скругление нижних кромок перекладины под стропу
    translate([0, 0, pT + brGap]) rotate([0, 90, 0]) for (sy = [-1, 1])
      translate([0, sy * brD / 2, 0]) cylinder(r = 1.2, h = brIn, center = true, $fn = 4);
  }
}

// ---- «дамба» в канал между гнёздами сиденья (нижний ремень) ----
// X — вдоль канала, Y+ — к рулю, Z — от дна канала вверх. Ставится в канал, ушки — в гнёзда,
// сверху прижимает сиденье (штатные саморезы), снизу 2 самореза в дно канала.
chTop = 100.96; chBot = 94.62;   // длина канала вверху / внизу
chH = 30.55;                     // глубина до дна (до пазиков)
chW = 21.13;                     // ширина поперёк (минимальная из замеров)
cl = 0.3;                        // зазор с каждой стороны
dH = chH - 0.15;                 // верх заподлицо
dW = chW - 2 * cl;
earX = 10.95; earY = 12.0; earZ = 4.6;   // гнёзда под саморезы, глубина ~5
earOff = -(5.7 - 4.5) / 2;       // гнездо смещено к спине на 0.6
bossD = 7;                       // проход под штатную стойку самореза в гнезде
flD = 3.6; flHead = 8; flKeep = 6;   // саморезы в дно: отверстие, шляпка, сколько пластика под шляпкой
flX = 34;
// перекладина под ремень (по центру, сверху)
grW = webW + 2; grD = 3;         // канавка сверху — ремень лежит под сиденьем заподлицо
cavX = webW + 4; cavY = 16; cavZ = 16;
bY0 = -3; bY1 = 5; bZ = 8;       // перекладина 8 x 8 (усилено)

module dam() {
  difference() {
    union() {
      // тело-трапеция (вид спереди)
      rotate([90, 0, 0]) linear_extrude(dW, center = true)
        polygon([[-(chBot / 2 - cl), 0], [chBot / 2 - cl, 0], [chTop / 2 - cl, dH], [-(chTop / 2 - cl), dH]]);
      // ушки в гнёзда + перемычка к телу (раньше ухо висело в воздухе: зазор 0.3–0.8 мм)
      for (sx = [-1, 1]) hull() {
        translate([sx * (chTop / 2 - cl - 2), earOff, dH - earZ / 2])          // срез внутри тела
          cube([0.1, earY - 2 * cl, earZ], center = true);
        translate([sx * (chTop / 2 + earX / 2 - cl / 2), earOff, dH - earZ / 2]) // само ухо
          cube([earX - 2 * cl + cl, earY - 2 * cl, earZ], center = true);
      }
    }
    for (sx = [-1, 1]) {
      // проход под стойку самореза в гнезде
      translate([sx * (chTop / 2 + earX / 2 - cl / 2), earOff, dH - earZ - 1]) cylinder(d = bossD, h = earZ + 2);
      // саморезы в дно: колодец сверху + отверстие
      translate([sx * flX, 0, -1]) cylinder(d = flD, h = dH + 2);
      translate([sx * flX, 0, flKeep]) cylinder(d = flHead, h = dH);
    }
    // полость под перекладиной + проёмы спереди/сзади
    difference() {
      // дно полости «крышей» 45° — при печати вверх ногами это потолок без провиса
      hull() {
        translate([-cavX / 2, -cavY / 2, dH - cavZ]) cube([cavX, cavY, cavZ + 1]);
        translate([-cavX / 2, -0.05, dH - cavZ - cavY / 2]) cube([cavX, 0.1, 0.1]);
      }
      translate([-cavX / 2 - 1, bY0, dH - grD - bZ]) cube([cavX + 2, bY1 - bY0, bZ]);
      // косынки 3 мм в углах перекладины со стенками
      for (sx = [-1, 1]) translate([sx * cavX / 2, bY0, dH - grD - bZ]) rotate([-90, 0, 0])
        linear_extrude(bY1 - bY0) polygon([[0, 0], [-sx * 3, 0], [0, 3]]);
    }
    // 2 щели 0.25 мм вдоль перекладины: слайсер обводит каждую стенками → перекладина сплошная при любом заполнении
    for (k = [1, 2]) translate([-cavX / 2 - 3, bY0 + k * (bY1 - bY0) / 3 - 0.125, dH - grD - bZ + 0.6])
      cube([cavX + 6, 0.25, bZ - 1.2]);
    // канавка сверху от перекладины до переднего края
    translate([-grW / 2, bY0, dH - grD]) cube([grW, dW, grD + 1]);
    // облегчение по бокам
    for (sx = [-1, 1]) translate([sx * (cavX / 2 + 7 + 9), 0, dH - 22]) hull() {
      translate([0, 0, (dW - 6) / 2]) linear_extrude(23 - (dW - 6) / 2) rrect(18, dW - 6, 2);
      translate([-9 + 2, -0.05, 0]) cube([14, 0.1, 0.1]);   // крыша 45°
    }
  }
}

if (part == "plug")   plug();
if (part == "bar")    bar();
if (part == "bars")   for (i = [0, 1]) translate([0, i * 18, 0]) bar();   // 2 планки на стол
if (part == "crotch") crotch();
if (part == "dam")    dam();
if (part == "dam_print") translate([0, 0, dH]) rotate([180, 0, 0]) dam();   // верхом на стол — без поддержек
if (part == "plate") {   // всё на один стол: 2 заглушки, 2 планки, дамба
  for (i = [0, 1]) translate([-35 + i * 70, 0, 0]) plug();
  for (i = [0, 1]) translate([0, 30 + i * 22, 0]) bar();
  translate([0, -38, dH]) rotate([180, 0, 0]) dam();
  // нижняя пластина отменена: гнёзда — это крепление самого сиденья
}
