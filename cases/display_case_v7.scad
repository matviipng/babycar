// BabyCar — корпус дисплея CYD 2.8" (ESP32-2432S028R), v7 «приборка», облегчённый.
// Тонкие стенки, внутри отсек ~22 мм под понижайку, INA226 и провода (клеить термоклеем на дно).
// Козырёк над экраном с надписью, решётка спереди, имя сбоку.
// Садится на ТУ ЖЕ планку-рельс (DISPLAY_PLATE из display_mount.scad) — планку не перепечатывать.
// Окна в обоих торцах под USB-C, micro-USB и microSD.
// Детали: КОРПУС (дном на стол) + РАМКА (лицом на стол). Поддержки не нужны.
// Z — вверх (z=0 = низ корпуса, лежит на основании планки; верх ребра = ribH), X — вдоль, Y+ — назад (выше).
part = "asm";   // case | bezel | all | asm | section
$fn = 48;

name = "IVANKA";
font = "Liberation Sans:style=Bold";

/* ===== рельс (как у планки v4, не менять) ===== */
ribH = 5; ribBot = 10; ribTop = 15; rc = 0.45;

/* ===== дисплей CYD ===== */
pcbL = 86; pcbW = 50; pcbT = 1.6;
glassL = 70; glassT = 4;
winL = 61; winW = 46;              // окно рамки — экран
hX = 78/2; hY = 42/2;              // отверстия платы d3.2

/* ===== корпус ===== */
clr = 0.4;
wall = 1.8;          // стенка (2 периметра с каждой стороны)
ledge = 1.6;         // полка, на которой лежит рамка
floorT = 1.6;
bay = 22;            // свободно от дна до платы у нижнего (переднего) края
tilt = 12; tanT = tan(tilt);
flare = 2;           // расширение книзу (на сторону)
rOut = 6;            // радиус углов
hoodH = 14;          // высота козырька у задней стенки
bezT = 1.8;          // толщина рамки
humpT = 1.6;         // крыша над канавкой рельса

inL = pcbL + 2*clr;  inW = pcbW + 2*clr;   // полость (плата проходит)
upL = inL + 2*ledge; upW = inW + 2*ledge;  // проём над полкой (рамка)
outL = upL + 2*wall; outW = upW + 2*wall;  // снаружи по верху
botL = outL + 2*flare; botW = outW + 2*flare;

zc = floorT + bay + (pcbW/2)*tanT;         // низ платы в центре
boardTopC = zc + pcbT;
function postTopZ(y) = zc + y*tanT;
zTaper = floorT + bay - 4;                 // до этой высоты полость расширяется книзу (стенка ровная)

module rrect(l, w, r) { hull() for (sx=[-1,1], sy=[-1,1]) translate([sx*(l/2-r), sy*(w/2-r)]) circle(r); }
// система координат экрана: z=0 — верх платы, z=glassT — полка / низ рамки
module F() translate([0,0,boardTopC]) rotate([tilt,0,0]) children();

/* --- выход проводов (слева), над горбом рельса --- */
slotW = 16; slotH = 9; slotZ0 = ribH + humpT + 1;

/* --- решётка спереди: 7 щелей --- */
gN = 7; gPitch = 7; gW = 3.2; gZ0 = floorT + 5; gH = 12;

/* --- окна в торцах под USB-C / micro-USB / microSD (оба торца, под платой) --- */
portW = 32;          // вдоль торца
portZ0 = -pcbT - 8;  // от низа разъёмов (8 мм под платой)
portZ1 = 0.8;        // до верха платы (+0.8)

module body() hull() {
  linear_extrude(0.5) rrect(botL, botW, rOut + flare);
  F() translate([0,0,glassT-0.5]) linear_extrude(0.5) rrect(outL, outW, rOut);
}

module cavity() {
  translate([0, 0, floorT]) linear_extrude(100) rrect(inL, inW, 2);
  hull() {
    translate([0, 0, floorT]) linear_extrude(0.01) rrect(botL - 2*wall, botW - 2*wall, rOut + flare - wall);
    translate([0, 0, zTaper]) linear_extrude(0.01) rrect(inL, inW, 2);
  }
}

// профиль козырька: 0 спереди → hoodH сзади, плавно
hy0 = -outW/2 + 6; hy1 = outW/2;
function hh(t) = hoodH * pow(t, 1.7);
module hood_cutter() rotate([90,0,90]) linear_extrude(outL + 20, center=true)
  polygon(concat([[hy0 - 50, -1]],
                 [for (i=[0:20]) let(t=i/20) [hy0 + t*(hy1-hy0), hh(t)]],
                 [[hy1 + 10, hoodH], [hy1 + 10, -1]]));

module hood() F() translate([0,0,glassT - 0.01]) intersection() {
  linear_extrude(hoodH + 1) difference() {
    rrect(outL, outW, rOut);
    rrect(upL, upW, rOut - wall);
  }
  hood_cutter();
}

// закруглённая щель (вертикальная)
module vslot(w, h, d) hull() for (z=[w/2, h-w/2]) translate([0,0,z]) rotate([-90,0,0]) cylinder(d=w, h=d);

module name_cut() {
  H = boardTopC + glassT;
  lean = atan(flare / H);
  zt = 14;
  xf = botL/2 - flare * zt / H;
  translate([xf - 0.7, 0, zt]) rotate([0, -lean, 0]) rotate([90,0,90])
    linear_extrude(5) text(name, size=7, font=font, halign="center", valign="center");
}

// имя на козырьке (внутренняя сторона задней стенки, видно спереди над экраном)
module hood_name_cut() F() translate([0, upW/2 + 0.6, glassT + bezT + 4]) rotate([90,0,0])
  linear_extrude(2) text(name, size=6, font=font, halign="center", valign="center");

// горб над канавкой рельса (внутри, по дну)
module hump() intersection() {
  body();
  translate([0, 0, (ribH + humpT)/2]) cube([botL, ribTop + 2*rc + 2*humpT, ribH + humpT], center=true);
}

module case_() {
  difference() {
    union() {
      difference() { body(); cavity(); }
      hood();
      hump();
    }
    // канавка-замок (открыта по торцам), снизу
    hull() {
      translate([0,0,ribH-0.25]) cube([botL + 30, ribTop + 2*rc, 0.5], center=true);
      translate([0,0,-1])        cube([botL + 30, ribBot + 2*rc, 0.01], center=true);
    }
    // выход проводов слева (скруглённое окно)
    translate([-botL/2 - 1, 0, slotZ0]) rotate([0,90,0])
      linear_extrude(botL/2 - inL/2 + 6) offset(r=2) offset(delta=-2)
        translate([-slotH, -slotW/2]) square([slotH, slotW]);
    // решётка спереди
    for (i = [0:gN-1]) translate([(i - (gN-1)/2) * gPitch, -botW/2 - 1, gZ0])
      vslot(gW, gH, botW/2 - inW/2 + 4);
    // окна под разъёмы платы в обоих торцах
    F() for (sx=[-1,1]) translate([sx*(inL/2 + 12), 0, (portZ0 + portZ1)/2]) rotate([0,90,0])
      linear_extrude(24, center=true) offset(r=2) offset(delta=-2)
        square([portZ1 - portZ0, portW], center=true);
    // имя сбоку и на козырьке
    name_cut();
    hood_name_cut();
  }
  // 4 стойки под плату (саморез M3), с конусом у дна
  for (sx=[-1,1], sy=[-1,1]) let(z = postTopZ(sy*hY))
    translate([sx*hX, sy*hY, floorT - 0.01]) difference() {
      union() {
        cylinder(d=7, h = z - floorT);
        cylinder(d1=13, d2=7, h=6);
      }
      translate([0,0,z-floorT-9]) cylinder(d=2.6, h=10);
    }
}

/* ---- рамка: ложится на полку и стекло, 4 самореза M3 сквозь плату в стойки ---- */
module bezel() {
  bl = upL - 0.6; bw = upW - 0.6;
  difference() {
    union() {
      translate([0,0,glassT]) linear_extrude(bezT) rrect(bl, bw, rOut - wall - 0.3);
      for (sx=[-1,1], sy=[-1,1]) translate([sx*hX, sy*hY, 0]) cylinder(d=6, h=glassT + 0.1);
    }
    translate([0,0,-1]) linear_extrude(glassT + bezT + 2) rrect(winL, winW, 1.5);   // окно
    // фаска вокруг окна
    translate([0,0,glassT + bezT - 1]) hull() {
      linear_extrude(0.01) rrect(winL, winW, 1.5);
      translate([0,0,1.01]) linear_extrude(0.01) rrect(winL + 2, winW + 2, 2.5);
    }
    for (sx=[-1,1], sy=[-1,1]) translate([sx*hX, sy*hY, -1]) cylinder(d=3.4, h=glassT + bezT + 3);
    for (sx=[-1,1], sy=[-1,1]) translate([sx*hX, sy*hY, glassT + bezT - 1.5]) cylinder(d1=3.4, d2=6.4, h=1.51);
  }
}

/* ===== вывод ===== */
if (part == "case")  case_();
if (part == "bezel") bezel();

module assembly() {
  color("#e8923a") case_();
  // понижайка и INA226 на дне (для примера)
  color("#7a3ea8") translate([-30, 12, floorT]) cube([17.3, 12.2, 5]);
  color("#2a6fd0") translate([12, -24, floorT]) cube([25, 13, 3]);
  F() {
    color("#f0b400") translate([0,0,-pcbT/2]) cube([pcbL, pcbW, pcbT], center=true);
    color("#222")    translate([0,0,glassT/2]) cube([glassL, pcbW, glassT], center=true);
    color("#3a7bd5") translate([0,0,glassT+0.05]) cube([57.6, 43.2, 0.1], center=true);
    color("#2e5e86") bezel();
  }
}
if (part == "asm") assembly();
if (part == "section") intersection() { assembly(); translate([-500, -500, -50]) cube([500, 1000, 200]); }
if (part == "all") {
  translate([0, -38, 0]) case_();
  translate([0, 40, glassT + bezT]) rotate([180,0,0]) bezel();
}
echo(str("корпус снизу ", botL, " x ", botW, "; верх козырька ~", boardTopC + glassT + outW/2*tanT + hoodH, " мм"));
