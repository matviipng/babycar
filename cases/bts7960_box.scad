// Корпус для BTS7960 (IBT_2): N = 1 (руль) или 2 (задние моторы).
// Размеры модуля сняты с 3D-модели BTS7960.stp:
//   плата 50×50, отверстия квадратом 40×40 (центр смещён на 1.2 мм к правому краю),
//   радиатор вниз 23 мм и заходит под ЛЕВЫЕ отверстия, детали сверху до 18.5 мм.
// Сборка: подключи все провода к модулю, опусти его сверху радиатором вниз —
//   провода лягут в U-вырезы. Правый край — 2 винта M3×8 в рельс.
//   Крышка: 2 упора прижимают левый край платы, язычки прижимают провода в вырезах.
//   На кончики упоров и язычков — вспененный двусторонний скотч ~1 мм.
//
// part: "box", "lid", "all" — вид в сборе

N = 2;
part = "all";
// N = 1 (руль) — компактный вариант: меньше места слева, ниже, колонны в стенке,
// без ушей — крепится 2 саморезами через дно (под радиатором, вкрутить до установки модуля).
// compact задаётся ДО include: переопределения ниже вычисляются на месте первого присваивания (в библиотеке).
compact = (N == 1);

include <babycar_lib.scad>

col = compact ? 7 : 9;
colO = compact ? 3.5 : 2;
collarD = compact ? 5 : 8;

gapL = compact ? 4 : 12;   // слева место под провода в зелёную клемму
gapR = 3;
gapY = 1;
pitchY = 53;    // шаг модулей
hsGap = 1;      // радиатор над дном

ix = gapL + 51 + gapR;
iy = N*50 + (N - 1)*3 + 2*gapY;
iz = compact ? 52 : 56;
ztop = f + iz;
o = outer(ix, iy);
ox = o[0]; oy = o[1];

pcbZ = f + hsGap + 23;                 // низ платы
pcbTop = pcbZ + 1.5;
function mX(mx) = w + gapL + 26 + mx;  // локальная X модели -> коробка
function mY(k, mz) = w + gapY + 25 + k*pitchY + mz;

powerOpen = 30; powerZ = pcbTop + 0.5; powerGap = 4.5;   // силовые провода в клемму
sigOpen = 20;   sigZ = pcbTop + (compact ? 17 : 15);    sigGap = 3.5;     // провода с разъёма 8 пин

// упоры крышки давят на левый край платы (там винтов нет — мешает радиатор)
postsXY = [[-22.6, 21.5], [-22.6, -21.5]];

module box() {
  difference() {
    union() {
      shell(ix, iy, iz);
      // рельсы под платой
      translate([mX(18.9), w, f - 0.01]) cube([w + ix - mX(18.9), iy, pcbZ - f + 0.01]);
      translate([mX(-25), w, f - 0.01]) cube([mX(-20.3) - mX(-25), iy, pcbZ - f + 0.01]);
      for (k = [0 : N - 1]) {
        on_wall("-x", mY(k, 0), ox, oy) slot_collar(powerOpen, ztop);
        on_wall("+x", mY(k, -6), ox, oy) slot_collar(sigOpen, ztop);
      }
      if (!compact) {
        flange(ox, oy, -1, [ox*0.2, ox*0.8], [ox*0.5]);
        flange(ox, oy,  1, [ox*0.2, ox*0.8], [ox*0.5]);
      }
    }
    // компакт: 2 самореза к кузову через дно, потай изнутри (головка под радиатором)
    if (compact) for (s = [-1, 1]) translate([mX(-16.4), mY(0, s*15), 0]) {
      translate([0, 0, -1]) cylinder(d = clearM3, h = f + 2);
      translate([0, 0, f - 1.6]) cylinder(d1 = clearM3, d2 = 6.4, h = 1.61);
    }
    for (k = [0 : N - 1]) {
      // винты платы M3×8 в правый рельс (левые отверстия закрыты радиатором)
      for (s = [-1, 1]) translate([mX(21.2), mY(k, s*20), pcbZ - 10]) cylinder(d = 2.5, h = 11);
      on_wall("-x", mY(k, 0), ox, oy) slot_cut(powerOpen, powerZ, ztop);
      on_wall("+x", mY(k, -6), ox, oy) slot_cut(sigOpen, sigZ, ztop);
      // вентиляция в дне под радиатором
      translate([mX(-11), mY(k, -21), -1]) for (i = [0:6]) translate([0, i*7, 0]) hull() for (x = [0, 26]) translate([x, 0, 0]) cylinder(d = 3, h = f + 2);
    }
    // вентиляция в боковых стенках, низ — к радиаторам
    for (y = [-1, oy - w - 0.5]) translate([mX(-12), y, f + 5]) for (i = [0:5]) translate([i*6, 0, 0]) hull() for (z = [0, 13]) translate([0, 0, z]) rotate([-90, 0, 0]) cylinder(d = 3, h = w + 2);
  }
}

module lid_bts() {
  difference() {
    lid(ix, iy) {
      for (k = [0 : N - 1]) {
        for (p = postsXY) press_post(mX(p[0]), mY(k, p[1]), pcbTop, ztop, d = 5.5);
        on_wall("-x", mY(k, 0), ox, oy) slot_tongue(powerOpen, powerZ, ztop, powerGap);
        on_wall("+x", mY(k, -6), ox, oy) slot_tongue(sigOpen, sigZ, ztop, sigGap);
      }
    }
    // вентиляция над модулями
    for (k = [0 : N - 1]) translate([mX(-8), mY(k, -15), -1]) for (i = [0:4]) translate([i*6, 0, 0]) hull() for (y = [0, 30]) translate([0, y, 0]) cylinder(d = 3, h = lidT + 2);
  }
}

// упрощённый модуль для вида в сборе
module bts_ghost(k) {
  color("RoyalBlue", 0.8) translate([mX(-25), mY(k, -25), pcbZ]) cube([50, 50, 1.5]);
  color("DimGray", 0.8) translate([mX(-19.75), mY(k, -25), pcbZ - 23]) cube([38.25, 50, 20]);
  color("ForestGreen") translate([mX(-26), mY(k, -16), pcbTop]) cube([8, 30, 11]);
  color("Black") translate([mX(-17), mY(k, -12), pcbTop]) cylinder(d = 8, h = 17);
  color("Gold") translate([mX(18), mY(k, -14), pcbTop]) cube([5, 8, 8.5]);
  // провода
  color("Red") for (i = [0:3]) translate([mX(-26) - 25, mY(k, -12 + i*7.5), powerZ + 2]) rotate([0, 90, 0]) cylinder(d = 3.5, h = 26);
  color("Purple") translate([mX(19), mY(k, -14), pcbTop + 8.5]) cube([3, 8, 7]);
  color("Purple") translate([mX(20), mY(k, -14), sigZ]) cube([30, 8, 1.6]);
}

// Тест: только дно и рельсы одного модуля, без стенок (~1 ч печати, печатать с N=1).
// Поставь BTS7960 радиатором вниз: плата должна лечь ровно на оба рельса, радиатор не касается дна,
// правые отверстия платы — точно над отверстиями в рельсе (вкрути винты M3×8).
module test_rails() {
  intersection() {
    box();
    translate([mX(-25) - 2, w + 0.01, -1]) cube([(w + ix) - (mX(-25) - 2) - 0.01, iy - 0.02, pcbZ + 1]);
  }
}

// Быстрый плоский шаблон (~10 мин): рамка 2 мм по форме рельсов, окно под радиатор, 2 штырька.
// Держи модуль радиатором вниз и надвинь рамку снизу: радиатор проходит в окно,
// штырьки входят в 2 отверстия у разъёма 8 пин, рамка прилегает к плате. Значит, корпус подойдёт.
module template_bts() {
  t = 2;
  difference() {
    translate([-27, -29, 0]) cube([54, 58, t]);
    translate([-20.3, -26, -1]) cube([18.9 + 20.3, 52, t + 2]);              // окно: радиатор
  }
  for (s = [-1, 1]) translate([21.2, s*20, 0]) cylinder(d = 3.2, h = t + 3);
}

if (part == "box") box();
if (part == "test_rails") test_rails();
if (part == "template") template_bts();
// для печати крышка отражена по X: после переворота (лево↔право) упоры и язычки встанут на место
if (part == "lid") translate([ox, 0, 0]) mirror([1, 0, 0]) lid_bts();
if (part == "all") {
  color("Orange") box();
  for (k = [0 : N - 1]) bts_ghost(k);
  color("Gold", 0.45) translate([0, 0, ztop + lidT + 30]) mirror([0, 0, 1]) translate([0, 0, -lidT]) lid_bts();
}
