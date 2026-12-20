// BabyCar — универсальный тоггл-замок капота (3 оси), ставится вместо старой петли.
// Основание = посадка старого маунта (19.6 x 26.06, саморез на 4.3 от края).
// Сборка без винтов: рычаг цапфами в Г-пазы ушей, тяга защёлкивается на ось B рычага,
// крюк тяги накидывается на зуб ответки, ручку вниз — щёлк через мёртвую точку.
// Мёртвая точка: B позади оси A и на eB выше линии A–крюк, натяжение прижимает ручку вниз.
// Регулировка: 3 тяги (вылет 22.5 / 27.5 / 32.5 от оси) + пазы ответки ±6 мм + проставка 3 мм.
// X — к капоту, Z — от кузова, z = 0 — кузов.
part = "plate";   // set | open | base | lever | link | keeper | plate
linkI = 1;        // 0/1/2 — какая тяга в set
$fn = 48;

// ---- основание ----
Wt = 19.6; mL = 26.06; tabL = 9.64; tabT = 3.5; screwX = 4.3; screwD = 3.5;
mH = 13.3; axFront = 5.6; axZ = 8; axX = mL - axFront; earT = 2.8; gap = 0.3;
stubD = 4; slotD = 4.4; floorT = 2;

// ---- рычаг ----
lw = Wt - 2 * (earT + gap);     // 13.4 — между ушами
fork = 7.6;                     // щель между щёчками под тягу
Bx = -3.5; eB = 0.8;            // ось тяги: позади A, на 0.8 выше
lL = 28; lTop = 4.5; lBot = -4;
stopX = 22; stopZ = 2.7;        // упор: ручка ложится на тягу

// ---- тяга ----
lkW = 7; lkH = 5; cR = 4.3; legT = 3.5; legD = 5.5; lean = 0.8;
linkLs = [26, 31, 36];          // от оси B до внутренней грани крюка

// ---- ответка ----
kpL = 30; kpW = 26; kpT = 3; toothX = 10; toothT = 5.2; toothH = 6.5; toothW = 7;
slotY = 9; slotX0 = 6; slotX1 = 18;

module base() {
  difference() {
    union() {
      linear_extrude(tabT) hull() {
        for (y = [3, Wt - 3]) translate([3, y]) circle(3);
        translate([tabL, 0]) square([1, Wt]);
      }
      translate([0, Wt, 0]) rotate([90, 0, 0]) linear_extrude(Wt) hull() {
        polygon([[tabL, 0], [tabL, tabT], [tabL + 3.5, mH], [tabL + 3.5, 0]]);
        translate([mL - 2, 2]) circle(2);
        translate([mL - 2, mH - 2]) circle(2);
      }
    }
    // вырез между ушами под рычаг (пол спереди оставляем)
    difference() {
      translate([axX - 7.6, earT, -1]) cube([20, Wt - 2 * earT, mH + 2]);
      translate([axX + 2, 0, -1]) cube([20, Wt, floorT + 1]);
    }
    // Г-паз под цапфы: сверху вниз, потом вперёд к оси (с горкой 0.8 — цапфа садится)
    translate([0, Wt + 1, 0]) rotate([90, 0, 0]) linear_extrude(Wt + 2) {
      hull() { translate([axX - 3, axZ + 0.8]) circle(d = slotD); translate([axX, axZ]) circle(d = slotD); }
      translate([axX - 3 - slotD / 2, axZ + 0.8]) square([slotD, mH]);
    }
    // паз под саморез ±1.2 мм
    translate([0, 0, -1]) linear_extrude(tabT + 2) hull() {
      translate([screwX - 1.2, Wt / 2]) circle(d = screwD);
      translate([screwX + 1.2, Wt / 2]) circle(d = screwD);
    }
  }
}

module rod(d, l) {   // стержень вдоль +Y, «капелька» вниз — печать без поддержки
  rotate([-90, 0, 0]) linear_extrude(l) intersection() {
    hull() { circle(d = d); translate([0, d * 0.7]) circle(d = 0.1); }
    circle(d = d + 0.25);
  }
}

module cheek_profile() {
  hull() {
    translate([Bx, eB]) circle(r = 3.2);
    circle(r = 4);
    translate([-5, lBot]) square([lL - 1 + 5, 0.01]);
    translate([lL - 1, lBot]) square([1, lTop - lBot]);
    translate([0, lTop - 0.01]) square([lL - 1, 0.01]);
  }
  // язычок под палец
  polygon([[lL - 8, lTop], [lL, lTop], [lL, lTop + 3], [lL - 1.5, lTop + 3.5]]);
}

module lever() {   // ось A в начале координат, закрытое положение
  difference() {
    translate([0, lw / 2, 0]) rotate([90, 0, 0]) linear_extrude(lw) cheek_profile();
    // щель под тягу: снизу на всю длину, сверху — до упора
    translate([-20, -fork / 2, -20]) cube([60, fork, 20 + stopZ]);
    translate([-20, -fork / 2, -20]) cube([20 + stopX, fork, 40]);
  }
  translate([Bx, -fork / 2 - 0.5, eB]) rod(stubD, fork + 1);                    // ось B
  for (s = [-1, 1]) translate([0, s > 0 ? lw / 2 - 0.5 : -lw / 2 - earT, 0]) rod(stubD, earT + 0.5); // цапфы A
}

module link_profile(L) {   // ось B в начале координат, тяга вдоль +X
  difference() {
    union() {
      circle(r = cR);
      translate([0, -lkH / 2]) square([L + legT, lkH]);
      polygon([[L, -lkH / 2 + 0.1], [L + legT, -lkH / 2 + 0.1], [L + legT, -lkH / 2 - legD + 1],
               [L + legT - 1, -lkH / 2 - legD], [L - lean + 0.4, -lkH / 2 - legD],
               [L - lean, -lkH / 2 - legD + 0.4]]);
    }
    circle(d = stubD + 0.3);
    polygon([[-1.8, -0.5], [1.8, -0.5], [2.6, -cR - 1], [-2.6, -cR - 1]]);   // защёлка 3.6 < 4
  }
}
module link(L) { translate([0, lkW / 2, 0]) rotate([90, 0, 0]) linear_extrude(lkW) link_profile(L); }

module keeper(shim = false) {
  difference() {
    union() {
      cube([kpL, kpW, kpT]);
      if (!shim) translate([0, kpW / 2 + toothW / 2, 0]) rotate([90, 0, 0]) linear_extrude(toothW) polygon([
        [toothX - 4, kpT], [toothX + toothT, kpT], [toothX + toothT + lean * toothH / legD, kpT + toothH - 0.6],
        [toothX + toothT + 0.2, kpT + toothH], [toothX + 0.5, kpT + toothH], [toothX, kpT + toothH - 0.5],
        [toothX, kpT + 4]]);
    }
    for (y = [kpW / 2 - slotY, kpW / 2 + slotY]) translate([0, 0, -1]) linear_extrude(kpT + 2) hull() {
      translate([slotX0, y]) circle(d = 3.5); translate([slotX1, y]) circle(d = 3.5);
    }
  }
}

// ---- сборка для проверки ----
module set(openAng = 0) {
  L = linkLs[linkI];
  color("dimgray") base();
  translate([axX, Wt / 2, axZ]) rotate([0, -openAng, 0]) {
    color("orange") lever();
  }
  if (openAng == 0) {
    translate([axX + Bx, Wt / 2, axZ + eB]) color("tomato") link(L);
    hookIn = axX + Bx + L;
    kz = axZ + eB - lkH / 2 - 0.5 - kpT - toothH;
    color("steelblue") translate([hookIn - toothX - toothT - lean * 0.2, Wt / 2 - kpW / 2, kz]) keeper();
  }
}

module plate_set() {
  base();
  translate([7, 34, -lBot]) lever();
  for (i = [0 : 2]) translate([1 + cR, 52 + i * 13, lkW / 2]) linear_extrude(lkW, center = true) link_profile(linkLs[i]);
  translate([36, 0, 0]) keeper();
  translate([68, 0, 0]) keeper(true);
}

if (part == "set")    set();
if (part == "open")   set(80);
if (part == "base")   base();
if (part == "lever")  lever();
if (part == "link")   link(linkLs[linkI]);
if (part == "keeper") keeper();
if (part == "plate")  { plate_set(); translate([0, 92, 0]) plate_set(); }
