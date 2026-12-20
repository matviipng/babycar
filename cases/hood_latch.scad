// BabyCar — замок капота целиком: маунт (по замерам оригинала) + петля. v7 (ось +1.3 вперёд, выемка -6, Г 7.5 без выступа)
// Маунт: ширина 19.6, длина 26.06, плоская площадка 9.64, саморез на 4.3 от края, высота ушей 13.3.
// Ось — винт/саморез M3 x 20: в одном ухе 3.4 (проходит), в петле 3.5 (крутится), во втором 2.6 (держит).
// X — вдоль (от заднего края к петле), Y — поперёк, Z — от кузова вверх, z = 0 — кузов.
// part = "set" (собрано) | "base" | "loop" | "plate" (оба на один стол)
part = "plate";
$fn = 56;

// ---- маунт (замеры оригинала) ----
Wt    = 19.6;        // ширина
mL    = 26.06;       // длина до переднего края ушей
tabL  = 9.64;        // плоская площадка до начала подъёма
tabT  = 3;           // толщина площадки (оригинал 2.5)
screwX = 4.3;        // центр самореза от заднего края
screwD = 3.5;
wallDrop = 6;        // середина задней стенки между ушами ниже на 6 мм (v6: 4)
headD = 7.5; headH = 1.5;  // под шляпку самореза сверху + выпуклость снизу (в кузове ямка)
mH    = 13.3;        // высота ушей
axFront = 5.6 - 1.3; // ось сдвинута на 1.3 вперёд, от маунта (v6: 5.6)
axZ   = 6.4;         // ось от кузова (по фото)
axX   = mL - axFront;
cutX  = (mL - 5.6) - 8.6 / 2 - 0.8;   // стенка за кольцом остаётся где была → зазор 0.8 + 1.3
earT  = 2.8;         // толщина ушей (оригинал ~2.5)
gap   = 0.3;         // зазор петля—уши с каждой стороны

// ---- петля ----
loopL = 24 - 1.3;    // ось ушла вперёд на 1.3 — крючок остаётся на старом месте
axEnd = 3;           // ось на 3 мм от торца (замер)
L1    = loopL - axEnd;
loopW = 19;          // ширина рамки
knW   = Wt - 2 * (earT + gap);   // 13.4 — часть петли между ушами
knD   = 8.6;         // утолщение вокруг оси
frameR = 7.5;        // где петля расширяется (за ушами — не цепляет при повороте)
lt    = 4.5;         // толщина рамки
side  = 4;           // ширина боковин
endBar = 8;          // сплошная перемычка на конце
holeL = 3.5;
// крючок — J-образный, загнут назад к оси
hookW = 11;          // ширина
hookD = 7.5;         // Г вниз от петли (v6: 9 + выступ, подрезано до ~7)
ht    = 4;           // толщина стойки
gT    = 2.5;           // зев: щель между стойкой и загибом (сюда заходит защёлка)
lipT  = 2;           // толщина загиба
lipH  = 0.8;         // загиб поднимается над центром дуги
barb  = 0.5;         // кончик загиба наклонён к стойке — держит, не соскакивает
rootR = 1.5;
dropL = 0;           // выступ вниз на конце Г (с запасом, подрезать по месту)
dropT = 2.5;         // его толщина

module base() {
  difference() {
    union() {
      // площадка
      linear_extrude(tabT) hull() {
        for (y = [3, Wt - 3]) translate([3, y]) circle(3);
        translate([tabL, 0]) square([1, Wt]);
      }
      // блок с ушами (профиль сбоку)
      translate([0, Wt, 0]) rotate([90, 0, 0]) linear_extrude(Wt) hull() {
        polygon([[tabL, 0], [tabL, tabT], [tabL + 3.5, mH], [tabL + 3.5, 0]]);
        translate([mL - 2, 2]) circle(2);
        translate([mL - 2, mH - 2]) circle(2);
      }
      // выпуклость под саморезом снизу — садится в ямку кузова
      translate([screwX, Wt / 2, -headH]) cylinder(d = headD, h = headH + 0.01);
    }
    // углубление под шляпку сверху
    translate([screwX, Wt / 2, tabT - headH]) cylinder(d = headD, h = headH + 1);
    // выемка в задней стенке: боковые уши на месте, середина на wallDrop ниже
    translate([tabL - 1, earT, mH - wallDrop]) cube([axX - tabL + 1, Wt - 2 * earT, wallDrop + 1]);
    // вырез между ушами под петлю
    translate([cutX, earT, -1]) cube([20, Wt - 2 * earT, mH + 2]);
    // ось
    translate([axX, -1, axZ]) rotate([-90, 0, 0]) cylinder(d = 3.4, h = earT + 1.5);
    translate([axX, Wt - earT - 1, axZ]) rotate([-90, 0, 0]) cylinder(d = 2.6, h = earT + 2);
    // саморез
    translate([screwX, Wt / 2, -headH - 1]) cylinder(d = screwD, h = tabT + headH + 2);
  }
}

module hook_profile() {   // Г: прямая полка вперёд от конца петли, без загиба
  zt = lt / 2;
  zb = -zt - hookD;
  union() {
    hull() {
      translate([L1 - ht, -zt + 0.01]) square([ht, 0.01]);
      translate([L1 - ht + 0.6, zb]) square([ht - 0.6, 0.01]);   // кончик чуть скошен
      translate([L1 - ht, zb + 0.6]) square([0.01, 0.01]);
    }
    polygon([[L1 - ht, -zt + 0.01], [L1 - ht - rootR, -zt + 0.01], [L1 - ht, -zt - rootR]]); // косынка
        // v7: выступа нет — просто Г
  }
}

module loop() {          // ось в начале координат, петля вдоль +X, по ширине центрована
  difference() {
    union() {
      translate([0, -knW / 2, 0]) rotate([-90, 0, 0]) cylinder(d = knD, h = knW);
      // шейка между ушами
      translate([0, -knW / 2, -lt / 2]) cube([frameR + 3, knW, lt]);
      // рамка
      translate([0, 0, -lt / 2]) linear_extrude(lt) difference() {
        hull() {
          translate([frameR + 2.8, -loopW / 2]) square([0.1, loopW]);
          translate([frameR, -knW / 2]) square([0.1, knW]);       // скос 45° к шейке
          for (y = [-loopW / 2 + 3, loopW / 2 - 3]) translate([L1 - 3, y]) circle(3);
        }
        translate([frameR + 1.5, -loopW / 2 + side])
          square([L1 - frameR - 1.5 - endBar, loopW - 2 * side]);
      }
      // крючок
      translate([0, hookW / 2, 0]) rotate([90, 0, 0]) linear_extrude(hookW) hook_profile();
    }
    translate([0, -knW / 2 - 1, 0]) rotate([-90, 0, 0]) cylinder(d = holeL, h = knW + 2);
  }
}

// печатная ось (если нет винта M3x20): лежит на столе, слои вдоль — так крепче.
// ствол 3.3 крутится в петле, кончик 2.9 туго забивается во второе ухо (2.6) + капля суперклея.
module pin() {
  difference() {
    union() {
      cylinder(d = 6, h = 1.6);
      cylinder(d = 3.3, h = 1.6 + Wt - earT);
      cylinder(d = 2.9, h = 1.6 + Wt);
    }
  }
}
module pin_flat() {      // на боку, низ срезан на 0.3 для прилипания
  difference() {
    translate([0, 0, 1.65 - 0.3]) rotate([0, 90, 0]) pin();
    translate([-1, -5, -10]) cube([Wt + 5, 10, 10]);
  }
}

module loop_in_place() { translate([axX, Wt / 2, axZ]) loop(); }

if (part == "set")  { color("dimgray") base(); color("orange") loop_in_place(); }
if (part == "base") base();
if (part == "loop") loop();
module plate_set() {
  translate([0, 0, headH]) base();   // выпуклость снизу стоит на столе
  // петля на боку: слои вдоль петли. Под шейкой — поддержка от стола.
  translate([0, Wt + 14, loopW / 2]) rotate([90, 0, 0]) translate([knD / 2, 0, 0]) loop();
  translate([2, -8, 0]) pin_flat();
}
if (part == "plate")  plate_set();
if (part == "plate2") { plate_set(); translate([45, 0, 0]) plate_set(); }   // 2 комплекта
echo(str("маунт ", mL, " x ", Wt, " x ", mH, "; ось x=", axX, " z=", axZ, "; петля ", loopL, " x ", loopW, ", между ушами ", knW));
