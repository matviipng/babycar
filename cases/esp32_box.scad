// Корпус для ESP32 DevKit (30 ножек, 52×29 мм) + понижайка MP1584EN (17.3×12.2 мм).
// Сборка: надень все провода на ESP32, опусти её сверху на 4 стойки, 4 самореза M2.5×6.
//   Понижайку (уже с припаянными проводами) — в карман на дне без винтов, провода в открытые торцы.
//   Провода ложатся в U-вырезы. Крышка: упор прижимает понижайку, язычки — провода.
//   На кончики упоров и язычков — вспененный двусторонний скотч ~1 мм.
// Отверстия ESP32: 24 мм поперёк, вдоль — 47 мм (ПРОВЕРЬ тестовой пластиной перед печатью корпуса).
// USB — окно в левой стенке, прошивать можно не открывая.
//
// part: "box", "lid", "test" (тестовая пластина), "all"

include <babycar_lib.scad>

part = "all";

ix = 95; iy = 64; iz = 40;
ztop = f + iz;
o = outer(ix, iy);
ox = o[0]; oy = o[1];

espL = 52; espW = 29;
espHoleL = 47; espHoleW = 24;
espX0 = w + 4;                // левый край платы (сторона USB)
espY0 = w + (iy - espW)/2;
standH = 30;                  // высота стоек: под платой «мамы» dupont + изгиб проводов
espZ = f + standH;            // низ платы
espTop = espZ + 1.6;

buckL = 17.3 + 0.8; buckW = 12.2 + 0.8;
buckX = w + 70; buckY = w + iy - buckW - 2.6;   // у задней стенки, в стороне от пучка проводов к драйверам
// Понижайка лежит на столике 1.8 мм под серединой платы: 4 угловые площадки с припаянными
// проводами (IN+ IN− OUT+ OUT−) висят свободно — ни снизу, ни сбоку ничего не мешает.
// От сдвига держат бортики посередине длинных сторон и упоры посередине коротких (между проводами).
buckLift = 1.8;
buckTop = f + buckLift + 1.2 + 3.5;   // верх дросселя (примерно; добирает скотч)
buckRim = buckLift + 1.2 + 1.5;       // высота бортиков и упоров

mainOpen = 34; mainZ = f + 6; mainGap = 4;     // провода к драйверам
mainY = w + 25;                                 // вырез ближе к передней стенке — понижайка у задней
pwrOpen = 12;  pwrZ = f + 4;  pwrGap = 3.5;    // +12 В на понижайку

function espHoles() = [for (sx = [0, 1]) for (sy = [-1, 1])
  [espX0 + (espL - espHoleL)/2 + sx*espHoleL, espY0 + espW/2 + sy*espHoleW/2]];

module box() {
  difference() {
    union() {
      shell(ix, iy, iz);
      for (h = espHoles()) translate([h[0], h[1], f - 0.01]) cylinder(d = 5, h = standH + 0.01);
      // карман понижайки: бортики по длинным сторонам, торцы открыты под провода
      translate([buckX + 4.5, buckY + 1.5, f - 0.01]) cube([buckL - 9, buckW - 3, buckLift + 0.01]);           // столик
      for (s = [0, 1]) translate([buckX + 4.5, buckY - 1.6 + s*(buckW + 1.6), f - 0.01]) cube([buckL - 9, 1.6, buckRim]);   // бортики
      for (s = [0, 1]) translate([buckX - 1.6 + s*(buckL + 1.6), buckY + buckW/2 - 2, f - 0.01]) cube([1.6, 4, buckRim]);  // упоры по торцам
      on_wall("+x", mainY, ox, oy) slot_collar(mainOpen, ztop);
      on_wall("+y", buckX + buckL/2, ox, oy) slot_collar(pwrOpen, ztop);
      flange(ox, oy, -1, [ox*0.2, ox*0.8], [ox*0.5]);
      flange(ox, oy,  1, [ox*0.12, ox*0.45], [ox*0.3]);
    }
    for (h = espHoles()) translate([h[0], h[1], espZ - 8]) cylinder(d = 2.2, h = 9);   // саморезы M2.5×6
    // окно USB
    translate([-1, espY0 + espW/2 - 7, espZ + 0.5]) cube([w + 2, 14, 9]);
    on_wall("+x", mainY, ox, oy) slot_cut(mainOpen, mainZ, ztop);
    on_wall("+y", buckX + buckL/2, ox, oy) slot_cut(pwrOpen, pwrZ, ztop);
  }
}

module lid_esp() {
  difference() {
    lid(ix, iy) {
      press_post(buckX + 6.5, buckY + buckW/2, buckTop, ztop, d = 6);   // на дроссель
      on_wall("+x", mainY, ox, oy) slot_tongue(mainOpen, mainZ, ztop, mainGap);
      on_wall("+y", buckX + buckL/2, ox, oy) slot_tongue(pwrOpen, pwrZ, ztop, pwrGap);
    }
    translate([w + 20, w + 12, -1]) slots_x(6, 26, 3, 6.5, lidT + 2);
  }
}

// Тестовая пластина ESP32 (печать 10 мин): штырьки по отверстиям платы, выше её ножек.
// Надень ESP32 без проводов: если все 4 штырька вошли — корпус подойдёт.
module test_plate() {
  difference() {
    cube([60, 36, 2]);
    translate([17, 16, 1.4]) linear_extrude(1) text("ESP32", size = 5);
  }
  for (sx = [0, 1]) for (sy = [-1, 1]) translate([30 - espHoleL/2 + sx*espHoleL, 18 + sy*espHoleW/2, 0]) {
    cylinder(d = 4.5, h = 2 + 10);
    cylinder(d = 2.3, h = 2 + 10 + 2.5);
  }
}

module esp_ghost() {
  color("Black") translate([espX0, espY0, espZ]) cube([espL, espW, 1.6]);
  color("Silver") translate([espX0 + 14, espY0 + 4, espTop]) cube([25, 18, 3]);
  color("Silver") translate([espX0 - 0.5, espY0 + espW/2 - 4, espTop]) cube([6, 8, 3]);
  for (sy = [-1, 1]) color("DimGray") translate([espX0 + 8, espY0 + espW/2 + sy*11.43 - 1.27, espZ - 22]) cube([38, 2.54, 22]);
  color("Purple") translate([espX0 + 8, mainY - 15, mainZ]) cube([ix - 12, 30, 1.6]);
  color("RoyalBlue") translate([buckX + 0.4, buckY + 0.4, f + buckLift]) cube([17.3, 12.2, 1.2]);
  color("Silver") translate([buckX + 3, buckY + 2.6, f + buckLift + 1.2]) cube([7, 7, 3.5]);
  for (sx = [0, 1]) for (sy = [0, 1]) color(sy ? "Red" : "Black")   // 4 провода с угловых площадок
    translate([buckX + 1.6 + sx*(buckL - 3.2), buckY + 1.6 + sy*(buckW - 3.2), f + buckLift + 1.2])
      rotate([0, sx ? 60 : -60, 0]) cylinder(d = 2.2, h = 14);
}

if (part == "box") box();
// для печати крышка отражена по X: после переворота (лево↔право) упоры и язычки встанут на место
if (part == "lid") translate([ox, 0, 0]) mirror([1, 0, 0]) lid_esp();
if (part == "test") test_plate();
if (part == "all") {
  color("Orange") box();
  esp_ghost();
  color("Gold", 0.45) translate([0, 0, ztop + lidT + 30]) mirror([0, 0, 1]) translate([0, 0, -lidT]) lid_esp();
}
