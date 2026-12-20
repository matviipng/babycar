// «Второй этаж» v2 на крышку двойной коробки BTS7960: свет (4× D4184) + руль (BTS7960).
// Приклеивается на 5 проставках 12 мм к крышке нижней коробки — под ним воздух.
// Углы вырезаны: 4 винта нижней крышки остаются открытыми, её можно открутить вместе со вторым этажом.
//
// Провода — как у нижней коробки:
//   −X (левая стенка на виде сверху) — силовые: питание и выходы света, питание и мотор руля;
//   +X (правая стенка) — тонкие к ESP32: PWM света + GND, 8-пин руля.
// Отсек света — низкий. Модуль D4184 «заезжает» в гнездо: край со штырьками задвинуть под 2 жёстких
//   крючка (по углам, там на плате только отверстия), потом опустить край с клеммами между упорами.
//   Пружинящих защёлок нет — ломаться нечему. Снять: приподнять край с клеммами и вытянуть.
//   Как в первой версии: ряды повёрнуты друг к другу — клеммы DC обоих рядов смотрят в средний
//   канал (одна пара + и − на WAGO, ввод через −X стенку), клеммы OUT — наружу.
//   Провода прикрутить к модулю ДО установки. Из каналов OUT — дырки в дне: провода к фарам
//   уходят вниз, под этаж, и дальше куда удобно.
// Отсек руля — высокий: BTS7960 радиатором вниз (рельсы, винты M3×8 справа или на клей).
// Крышки: у каждого отсека своя, плоская, саморезы M3 (свет — 3, руль — 3). Ничего не прижимают.
//
// part: "box", "lid_lights", "lid_steer", "spacer" (печатать 5 шт.), "all" — вид в сборе

include <babycar_lib.scad>

part = "all";

// ---------- размеры ----------
notchR = 4.25;           // вырез над каждым винтом нижней крышки (скруглённый, до угла)
ix   = 80;
chOutA = 11;             // канал у торца: OUT переднего ряда, дырки в дне
chMid  = 10;             // средний канал: DC+/DC− всех модулей, WAGO
chOutB = 7;              // канал у перегородки: OUT заднего ряда, дырки в дне
modL = 34; modW = 17; pcbT = 1.6;
clr = 0.3;
// гнездо: крючки у штырьков, упоры у клемм
hookBack = 2.0;          // толщина крючка за краем платы
hookOver = 2.2;          // насколько крючок заходит на плату
hookGap  = 0.4;          // зазор над платой под крючком
endSlide = 0.6;          // ход платы к клеммам (меньше hookOver — не выскочит)
endIn  = 0.2 + hookBack;            // гнездо за краем платы у штырьков
endOut = endSlide + 1.6;            // ... у клемм
sideOut = clr + 1.6;
rowW = modW + 2*sideOut;
iyL  = chOutA + rowW + chMid + rowW + chOutB;   // отсек света по Y
dv   = 2.4;                                      // перегородка
iyS  = 52;                                       // отсек руля по Y
ox = ix + 2*w;
yDiv = w + iyL;
yS0  = yDiv + dv;
oy = yS0 + iyS + w;
izL = 22;  ztopL = f + izL;     // свет — низкий
izS = 52;  ztopS = f + izS;     // руль
spacerH = 12;

// ---------- свет ----------
railH = 3.5;
lpcbZ = f + railH;  lpcbTop = lpcbZ + pcbT;
edgeX = 1.0;
// в каждом ряду 2 гнезда по (endIn + modL + endOut); endIn = endOut, поэтому платы стоят одинаково
pcbX = [w + edgeX + endIn, w + edgeX + 2*endIn + modL + endOut + 1.2];   // левый край платы
rowY = [w + chOutA + sideOut, w + chOutA + rowW + chMid + sideOut];
lightsY = w + chOutA + rowW + chMid/2;
lPowOpen = 26; lPowZ = f + 5;  lPowGap = 4;
lSigOpen = 16; lSigZ = f + 9;  lSigGap = 3.5;

// ---------- руль ----------
gapL = 10; hsGap = 1;
pcbZ = f + hsGap + 23;
pcbTop = pcbZ + 1.5;
function mX(mx) = w + gapL + 26 + mx;
function mY(mz) = yS0 + 1 + 25 + mz;
powerOpen = 26; powerY = -4; powerZ = pcbTop + 0.5; powerGap = 4.5;   // чуть к перегородке — дальше от выреза угла
sigOpen = 20;   sigZ = pcbTop + 17;   sigGap = 3.5;

// ---------- стойки крышек ----------
bossD = 7;
bossL = [[31, w + 3.5], [70, w + 3.5], [w + 3.5, yDiv - 3.5], [ox - w - 3.5, yDiv - 3.5]];
bossS = [[w + 3.5, yS0 + 3.5], [ox - w - 3.5, yS0 + 3.5], [68, oy - w - 3.5]];
// проставки (координаты этой коробки); на нижней крышке — минус 7 мм по X и Y
spacers = [[31, 8], [70, 8], [42, 57], [22, 113], [63, 113]];
// винты нижней крышки (координаты этой коробки)
screws = [[4.5, 4.5], [ox - 4.5, 4.5], [4.5, 119.3], [ox - 4.5, 119.3]];
// дырки в дне под провода OUT (вниз, под этажом 12 мм воздуха — выводи куда удобно)
wireHoles = [[[12, 19], w + chOutA - 3], [[47, 56], w + chOutA - 3], [[29, 38], yDiv - chOutB/2], [[64, 72], yDiv - chOutB/2]];

// ---------- контур с вырезанными углами ----------
// углы сглажены: острые «рожки» у вырезов срезаны и скруглены (r 3), внутренние углы — r 1.5
module outline() {
  offset(r = -1.5) offset(r = 1.5) offset(r = 3) offset(delta = -3) difference() {
    offset(r = 2) offset(delta = -2) square([ox, oy]);
    for (i = [0 : 3]) hull() {
      translate(screws[i]) circle(r = notchR);
      translate([(i % 2 == 0 ? 0 : ox) - 1, (i < 2 ? 0 : oy) - 1]) square(2);
    }
  }
}
module inner() { offset(delta = -w) outline(); }

// задний ряд (r=1) как есть: штырьки в −X, DC смотрит в −Y (в середину), OUT в +Y.
// передний ряд (r=0) повёрнут на 180°: штырьки в +X, DC в +Y (в середину), OUT в −Y.
module at_mod(c, r) {
  if (r == 1) translate([pcbX[c], rowY[1], 0]) children();
  else translate([pcbX[c] + modL, rowY[0] + modW, 0]) rotate([0, 0, 180]) children();
}

// гнездо (координаты платы: 0..modL × 0..modW, штырьки у x=0)
module seat() {
  translate([0, 0, f - 0.01]) {
    // рельсы под длинными краями
    for (y = [0, modW - 1.8]) translate([1, y, 0]) cube([modL - 2, 1.8, railH + 0.01]);
    // 2 жёстких крючка по углам у штырьков: стойка + козырёк над платой
    for (y = [0.4, modW - 0.4 - 3.6]) {
      translate([-0.2 - hookBack, y, 0]) cube([hookBack, 3.6, lpcbTop + hookGap + 1.6 - f]);
      translate([-0.2 - hookBack, y, lpcbTop + hookGap - f]) cube([hookBack + 0.2 + hookOver, 3.6, 1.6]);
    }
    // упоры у клемм — до уровня платы (клеммы свисают над ними)
    for (y = [0.5, modW - 3.5]) translate([modL + endSlide, y, 0]) cube([1.6, 3, lpcbTop - 0.3 - f]);
    // боковые упоры
    for (y = [-clr - 1.6, modW + clr]) translate([7, y, 0]) cube([5, 1.6, lpcbTop + 1.5 - f]);
  }
}

module box() {
  difference() {
    union() {
      // стенки: свет низкий, руль высокий
      difference() {
        union() {
          intersection() { linear_extrude(ztopL) outline(); translate([-1, -1, 0]) cube([ox + 2, yDiv + 1, 100]); }
          intersection() { linear_extrude(ztopS) outline(); translate([-1, yDiv, 0]) cube([ox + 2, oy, 100]); }
        }
        translate([0, 0, f]) linear_extrude(100) inner();
      }
      translate([0, yDiv, 0]) cube([ox, dv, ztopS]);                 // перегородка
      intersection() {
        linear_extrude(100) inner();
        union() {
          for (b = bossL) translate([b[0], b[1], 0]) cylinder(d = bossD, h = ztopL);
          for (b = bossS) translate([b[0], b[1], 0]) cylinder(d = bossD, h = ztopS);
          // руль: рельсы под платой
          translate([mX(18.9), yS0, f - 0.01]) cube([ox - mX(18.9), iyS, pcbZ - f + 0.01]);
          translate([mX(-25), yS0, f - 0.01]) cube([mX(-20.3) - mX(-25), iyS, pcbZ - f + 0.01]);
        }
      }
      for (c = [0, 1]) for (r = [0, 1]) at_mod(c, r) seat();
      // воротники вырезов
      on_wall("-x", mY(powerY), ox, oy) slot_collar(powerOpen, ztopS);
      on_wall("+x", mY(-6), ox, oy) slot_collar(sigOpen, ztopS);
      on_wall("-x", lightsY, ox, oy) slot_collar(lPowOpen, ztopL);
      on_wall("+x", lightsY, ox, oy) slot_collar(lSigOpen, ztopL);
    }
    // саморезы крышек
    for (b = bossL) translate([b[0], b[1], ztopL - 12]) cylinder(d = selfM3, h = 13);
    for (b = bossS) translate([b[0], b[1], ztopS - 14]) cylinder(d = selfM3, h = 15);
    // гнёзда под проставки (снизу, под клей)
    for (s = spacers) translate([s[0], s[1], -1]) cylinder(d = 12.6, h = 1 + 1.2);
    // руль: винты платы M3×8 в правый рельс
    for (s = [-1, 1]) translate([mX(21.2), mY(s*20), pcbZ - 10]) cylinder(d = 2.5, h = 11);
    // вырезы под провода
    on_wall("-x", mY(powerY), ox, oy) slot_cut(powerOpen, powerZ, ztopS);
    on_wall("+x", mY(-6), ox, oy) slot_cut(sigOpen, sigZ, ztopS);
    on_wall("-x", lightsY, ox, oy) slot_cut(lPowOpen, lPowZ, ztopL);
    on_wall("+x", lightsY, ox, oy) slot_cut(lSigOpen, lSigZ, ztopL);
    // вентиляция дна: под радиатором руля
    translate([mX(-11), mY(-21), -1]) slots_x(5, 30, 3, 7, f + 2);
    // вентиляция дна: под модулями света и в среднем канале
    for (c = [0, 1]) for (r = [0, 1]) at_mod(c, r) translate([8, 5, -1]) slots_x(4, 6.5, 3, 6, f + 2);
    // дырки под провода OUT вниз
    for (hl = wireHoles) translate([0, hl[1], -1]) hull() for (x = hl[0]) translate([x, 0, 0]) cylinder(d = 5, h = f + 2);
  }
}

// ---------- крышки (нарисованы в координатах коробки, ровной стороной вниз) ----------
module lid_plate(y0, y1, bosses) {
  difference() {
    union() {
      intersection() { linear_extrude(lidT) outline(); translate([-1, y0, -1]) cube([ox + 2, y1 - y0, 10]); }
      // бортик внутрь
      intersection() {
        translate([0, 0, lidT - 0.01]) linear_extrude(3) difference() { offset(delta = -w - 0.4) outline(); offset(delta = -w - 2) outline(); }
        translate([-1, y0 + w + 0.4, 0]) cube([ox + 2, y1 - y0 - 2*w - 0.8, 10]);
      }
      children();
    }
    for (b = bosses) {
      translate([b[0], b[1], -1]) cylinder(d = clearM3, h = 20);
      translate([b[0], b[1], -0.01]) cylinder(d1 = 6.4, d2 = clearM3, h = 1.6);
      translate([b[0], b[1], lidT]) cylinder(d = bossD + 1.5, h = 10);     // бортик не мешает стойке
    }
  }
}

module lid_lights() {
  difference() {
    lid_plate(0, yDiv, bossL) {
      on_wall("-x", lightsY, ox, oy) slot_tongue(lPowOpen, lPowZ, ztopL, lPowGap);
      on_wall("+x", lightsY, ox, oy) slot_tongue(lSigOpen, lSigZ, ztopL, lSigGap);
    }
    // вентиляция над модулями
    for (c = [0, 1]) for (r = [0, 1]) translate([pcbX[c] + 6, rowY[r] + 3, -1]) slots_x(4, 11, 3, 6.5, lidT + 2);
  }
}

module lid_steer() {
  difference() {
    lid_plate(yS0 - 0.01, oy, bossS) {
      on_wall("-x", mY(powerY), ox, oy) slot_tongue(powerOpen, powerZ, ztopS, powerGap);
      on_wall("+x", mY(-6), ox, oy) slot_tongue(sigOpen, sigZ, ztopS, sigGap);
    }
    // решётка Ø38 + 4 отверстия под кулер 40×40 (шаг 32)
    translate([mX(0), mY(0), -1]) intersection() {
      cylinder(d = 38, h = lidT + 2);
      for (i = [-3 : 3]) translate([i * 5.5 - 1.5, -20, 0]) cube([3, 40, lidT + 2]);
    }
    for (a = [-16, 16]) for (b = [-16, 16]) translate([mX(0) + a, mY(0) + b, -1]) cylinder(d = 3.2, h = lidT + 2);
  }
}

module spacer() { cylinder(d = 12, h = spacerH); }

module ghosts() {
  color("RoyalBlue", 0.8) translate([mX(-25), mY(-25), pcbZ]) cube([50, 50, 1.5]);
  color("DimGray", 0.8) translate([mX(-19.75), mY(-25), pcbZ - 23]) cube([38.25, 50, 20]);
  color("ForestGreen") translate([mX(-26), mY(-16), pcbTop]) cube([8, 30, 11]);
  color("Black") translate([mX(-17), mY(-12), pcbTop]) cylinder(d = 8, h = 17);
  for (c = [0, 1]) for (r = [0, 1]) at_mod(c, r) {
    color("RoyalBlue", 0.8) translate([0, 0, lpcbZ]) cube([modL, modW, pcbT]);
    color("DeepSkyBlue") translate([modL - 10, 0, lpcbTop]) cube([11, modW, 10]);
    color("Gold") for (y = [6, 11]) translate([3.5, y, lpcbTop]) cylinder(d = 0.8, h = 8);
  }
}

if (part == "box") box();
// крышки для печати отражены по X: после переворота лево↔право совпадут
if (part == "lid_lights") translate([ox, 0, 0]) mirror([1, 0, 0]) lid_lights();
if (part == "lid_steer")  translate([ox, 0, 0]) mirror([1, 0, 0]) lid_steer();
if (part == "spacer") spacer();
// коробка + 5 проставок рядом — одной печатью
if (part == "box_spacers") { box(); for (i = [0 : 4]) translate([ox + 24, 12 + i * 26, 0]) spacer(); }
// обе крышки одной печатью (между ними 12 мм)
if (part == "lids") translate([ox, 0, 0]) mirror([1, 0, 0]) { lid_lights(); translate([0, 10, 0]) lid_steer(); }
if (part == "top") { color("Orange") box(); ghosts(); }
if (part == "all") {
  // нижняя крышка (условно, с винтами по углам) и проставки
  color("SlateGray", 0.5) translate([0, 0, -spacerH - lidT]) difference() {
    hull() for (sc = screws) translate([sc[0], sc[1], 0]) cylinder(r = 4.5, h = lidT);
    for (sc = screws) translate([sc[0], sc[1], -1]) cylinder(d = 6.4, h = 10);
  }
  color("Gold") for (s = spacers) translate([s[0], s[1], -spacerH]) spacer();
  color("Orange") box();
  ghosts();
  color("Plum", 0.45) translate([0, 0, ztopL + lidT + 25]) mirror([0, 0, 1]) translate([0, 0, -lidT]) lid_lights();
  color("Plum", 0.45) translate([0, 0, ztopS + lidT + 25]) mirror([0, 0, 1]) translate([0, 0, -lidT]) lid_steer();
}
echo(str("второй этаж ", ox, " x ", oy, " мм; свет ", ztopL, " мм, руль ", ztopS, " мм; + проставки ", spacerH));
echo(str("модули X: ", pcbX[0] - endIn, "..", pcbX[0] + modL + endOut, " | ", pcbX[1] - endIn, "..", pcbX[1] + modL + endOut, " (внутри ", w, "..", ox - w, ")"));
echo(str("ряды Y: ", rowY[0], "..", rowY[0] + modW, " и ", rowY[1], "..", rowY[1] + modW, "; перегородка ", yDiv));
