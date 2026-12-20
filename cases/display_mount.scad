// BabyCar — крепление дисплея CYD (ESP32-2432S028R) на АКБ. v4 (рельс «ласточкин хвост» + палочки-стопоры).
// 3 детали: ПЛАНКА (плоско на аккум, сверху ребро-замок) + КОРЫТО (канавка на ребро, наклон 12°) + РАМКА.
// Корыто надеваешь с торца, ездит влево-вправо. Два штырька в ряд отверстий — стопор.
// Z — вверх (z=0 = верх ребра = низ дна корыта), X — вдоль, Y+ — назад (выше).
part = "all";   // plate | tray | bezel | all | asm | section | schem
$fn = 48;

/* ===== планка ===== */
plHx = 165.1; plHy = 25.4;              // монтаж к аккуму: 6.5" вдоль, 1" поперёк
plL = plHx + 24; plW = plHy + 18;       // 189 x 43.4
holeD = 4.2;
baseT = 4;                              // плоское основание (прижато к аккуму)

// ребро-замок «ласточкин хвост»
ribH = 5; ribBot = 10; ribTop = 15;     // узкое снизу, широкое сверху → корыто не снять вверх
// ряд глухих отверстий под палочки-стопоры
pinD = 3.4; pinDepth = 4.5; pinPitch = 9;

/* ===== дисплей / общие ===== */
// по чертежу CYD: плата 86x50x1.6, отверстия 78x42 (4 мм от краёв, d3.2),
// стекло TFT 70x50, толщина 4 мм над платой, по центру платы; активная зона 57.6x43.2
pcbL = 86; pcbW = 50; pcbT = 1.6;
glassL = 70; glassT = 4;
winL = 61; winW = 46;                   // окно рамки — только экран (+~1.5 мм чёрной каймы)
wall = 2; clr = 0.4; rc = 0.45;         // rc — зазор скольжения по ребру
compClear = 6;                          // под платой: ESP32 / разъёмы ~3.5 мм
floorT = 2;
buckBay = 0;            // отдельного отсека нет — понижайка в гнезде-защёлке под платой
tilt = 12; tanT = tan(tilt);

// --- понижайка MP1584: гнездо-защёлка на дне ---
bL = 22; bW = 17; bT = 1.6;     // плата буста (Д x Ш x толщина). Напечатано так; стоит мини 17.3x12.2 — держится на скотче/клее
bcx = 4; bcy = 8;               // под дисплеем, у высокого края (там больше места)
bc = 0.4;                       // зазор вокруг платы буста
bpH = 5;                        // высота стенок кармана над дном
bpWall = 1.8; bpLip = 1.2;      // стенка, губка (заходит на край платы)
lipT = 1.2; lipZ = floorT + bT + 0.8;   // губка над платой с зазором 0.8 (пайка снизу не заклинит)
bpXs = bcx - bL/2 - bc;         // въезд (слева) — тут ворота
bpXe = bcx + bL/2 + bc;         // упор (справа)
gateT = 1.6;                    // ворота-пластинка
gateX0 = bpXs - gateT - 0.2;    // где стоят ворота

inL = pcbL + 2*clr; inW = pcbW + 2*clr;
trayL = pcbL + buckBay + 2*wall;
trayW = inW + 2*wall;
pcbCx = -buckBay/2;
hX = 78/2; hY = 42/2;

zc      = floorT + compClear + (pcbW/2)*tanT;
boardTopC = zc + pcbT;
baseZ   = boardTopC + glassT;          // стенки вровень со стеклом, рамка ложится сверху
function postTopZ(y) = zc + y*tanT;

// --- выход проводов слева + маленький прижим ВНУТРИ (4 провода 28AWG) ---
slotW = 14; slotH = 8;                  // окно 14x8
slotZ0 = floorT + 1;                    // низ окна почти у дна — провода идут прямо в прижим
clX = -trayL/2 + wall + 7;              // центр прижима (7 мм от стенки внутрь)
clHole = 5.5;                           // 2 винта M3 (y = ±5.5)
clBossH = 2.5;                          // бобышки (низко — над ними разъёмы платы)
clT = 1.6; clRidge = 1.8;               // пластина 1.6 + выступ 1.8 → зазор ~0.7 мм, провода зажаты

// --- обойма под корытом (чуть шире прежней) + рёбра ---
skirtW = 23;                            // было 19 → губки ~3.5 мм сверху
gussetX = [-35, -12, 12, 35];

module rrect(l, w, r) { hull() for (sx=[-1,1], sy=[-1,1]) translate([sx*(l/2-r), sy*(w/2-r)]) circle(r); }

/* ---- планка (рельс): плоское основание + ребро + ряд отверстий ---- */
nP = floor((plL-24)/pinPitch);
module dovetail_rib(L) hull() {
  translate([0,0,baseT+0.25])      cube([L, ribBot, 0.5], center=true);
  translate([0,0,baseT+ribH-0.25]) cube([L, ribTop, 0.5], center=true);
}
module plate() {
  difference() {
    union() {
      linear_extrude(baseT) rrect(plL, plW, 5);   // основание на аккум
      dovetail_rib(plL);                           // ребро-замок по всей длине
    }
    // отверстия в аккум (с потаем сверху основания)
    for (x=[-1,1], y=[-1,1]) translate([x*plHx/2, y*plHy/2, -1]) cylinder(d=holeD, h=baseT+2);
    for (x=[-1,1], y=[-1,1]) translate([x*plHx/2, y*plHy/2, baseT-1.4]) cylinder(d1=holeD, d2=holeD+3.5, h=1.5);
    // ряд глухих отверстий в верхушке ребра под палочки-стопоры
    for (i=[0:nP]) translate([-nP*pinPitch/2 + i*pinPitch, 0, baseT+ribH-pinDepth])
      cylinder(d=pinD, h=pinDepth+0.5);
  }
}

/* ---- корыто (клин) с канавкой-замком под ребро ---- */
module tray() {
  difference() {
    union() {
      // тело-клин: низ плоский (z0), верх наклонный
      hull() {
        linear_extrude(0.5) rrect(trayL, trayW, 3);
        translate([0,0,baseZ-0.5]) rotate([tilt,0,0]) linear_extrude(0.5) rrect(trayL, trayW, 3);
      }
      // обойма под дном (в ней канавка-ласточкин хвост)
      translate([0, 0, -ribH/2]) cube([trayL, skirtW, ribH], center=true);
      // рёбра жёсткости: косынки 45° от обоймы к дну, по 4 с каждой стороны
      for (x = gussetX, sy = [-1,1]) translate([x, 0, 0]) rotate([90,0,90])
        linear_extrude(2, center=true)
          polygon([[sy*skirtW/2, -ribH], [sy*skirtW/2, 0], [sy*(skirtW/2 + ribH), 0]]);
    }
    // полость под плату/компоненты
    translate([pcbCx, 0, floorT]) linear_extrude(80) square([inL, inW], center=true);
    // === выход проводов ===
    translate([-trayL/2 - 1, -slotW/2, slotZ0]) cube([wall + 2, slotW, slotH]);
    // === КАНАВКА-ЗАМОК под ребро (открыта по торцам X → надеваешь с торца) ===
    hull() {
      translate([0,0,-0.25])       cube([trayL+30, ribTop + 2*rc, 0.5], center=true);  // широкий верх
      translate([0,0,-ribH+0.25])  cube([trayL+30, ribBot + 2*rc, 0.5], center=true);  // узкий низ
    }
  }
  // 4 стойки под M3 (разной высоты — экран под наклоном)
  for (sx=[-1,1], sy=[-1,1]) let(z = postTopZ(sy*hY))
    translate([pcbCx + sx*hX, sy*hY, floorT]) difference() {
      cylinder(d=6, h = z - floorT);
      translate([0,0,z-floorT-8]) cylinder(d=2.6, h=9);
    }
  // рёбра жёсткости стоек
  for (sx=[-1,1], sy=[-1,1]) let(H = postTopZ(sy*hY) - floorT - 1)
    translate([pcbCx + sx*hX, sy*hY, floorT]) hull() {
      cylinder(d=4, h = H);
      translate([-2, sy*(inW/2 - hY) - 0.05, 0]) cube([4, 0.1, H]);
    }
  // --- прижим проводов внутри: 2 бобышки M3 на дне ---
  for (sy=[-1,1]) translate([clX, sy*clHole, floorT]) difference() {
    cylinder(d=6, h=clBossH);
    translate([0,0,-floorT+0.3]) cylinder(d=2.6, h=clBossH+floorT);
  }
  buck_pocket();
}

/* ---- карман под понижайку: заезжает слева по пазам, справа упор, слева ворота ---- */
module buck_pocket() {
  yi = bW/2 + bc;                          // внутренняя грань стенки от центра кармана
  x0 = bpXs - gateT - 0.4 - 1.5;           // начало стенок (с запасом за воротами)
  x1 = bpXe + 2;                           // конец (за упором)
  difference() {
    union() {
      for (sy=[-1,1]) {
        // стенка
        translate([x0, bcy + sy*yi + (sy>0 ? 0 : -bpWall), floorT]) cube([x1 - x0, bpWall, bpH]);
        // губка внутрь — плата едет под ней (по всей длине кармана)
        translate([bpXs, bcy + sy*yi + (sy>0 ? -bpLip : 0), lipZ]) cube([bpXe - bpXs, bpLip, lipT]);
        // косынка над губкой (45°) — губку не вырвать
        translate([bpXs, 0, 0]) rotate([90,0,90]) linear_extrude(bpXe - bpXs)
          polygon([[bcy + sy*(yi - bpLip), lipZ + lipT], [bcy + sy*yi, lipZ + lipT], [bcy + sy*yi, lipZ + lipT + bpLip]]);
        // рёбра снаружи стенки
        for (gx = [bpXs + 2, bcx, bpXe - 2]) translate([gx, 0, 0]) rotate([90,0,90]) linear_extrude(1.6, center=true)
          polygon([[bcy + sy*(yi + bpWall), floorT], [bcy + sy*(yi + bpWall + 3), floorT], [bcy + sy*(yi + bpWall), floorT + bpH]]);
      }
      // задний упор
      translate([bpXe, bcy - yi, floorT]) cube([2, 2*yi, bT + 2]);
    }
    // пазы под ворота в обеих стенках
    translate([bpXs - gateT - 0.4, bcy - yi - 0.9, floorT]) cube([gateT + 0.4, 2*yi + 1.8, bpH + 1]);
  }
}

/* ---- рамка-прижим ---- */
// z=0 — верх платы. Пластина лежит на стекле (z=glassT) и на стенках,
// 4 бобышки вниз до платы — винт M3: рамка → бобышка → плата → стойка.
module bezel() {
  difference() {
    union() {
      translate([0,0,glassT]) linear_extrude(1.5) rrect(trayL, trayW, 3);
      for (sx=[-1,1], sy=[-1,1]) translate([sx*hX, sy*hY, 0]) cylinder(d=6, h=glassT + 0.1);
    }
    translate([0,0,-1]) linear_extrude(glassT + 5) rrect(winL, winW, 1.5);          // окно = экран
    for (sx=[-1,1], sy=[-1,1]) translate([sx*hX, sy*hY, -1]) cylinder(d=3.4, h=glassT + 5);
    for (sx=[-1,1], sy=[-1,1]) translate([sx*hX, sy*hY, glassT + 1.5 - 1.6]) cylinder(d1=3.4, d2=6.4, h=1.61); // потай
  }
}

/* ---- прижимная пластина проводов (2 самореза M3 в площадку) ---- */
// печать выступом вверх; ставится выступом вниз на провода между бобышками
module clamp_plate() difference() {
  union() {
    linear_extrude(clT) rrect(7, 2*clHole + 6, 1.5);
    translate([0,0,clT]) linear_extrude(clRidge) square([7, 4.6], center=true);   // выступ давит провода
  }
  for (sy=[-1,1]) translate([0, sy*clHole, -1]) cylinder(d=3.4, h=clT+clRidge+2);
}

/* ---- ворота кармана: просто пластинка, вставить сверху в пазы + капля клея ---- */
module gate() {
  gW = bW + 2*bc + 1.8 - 0.4;
  translate([0, -gW/2, 0]) cube([gateT, gW, bpH]);
}

/* ===== ВЫВОД ===== */
plankZ = baseT + ribH;   // чтобы верх ребра встал на z=0

if (part == "plate") plate();
if (part == "tray")  tray();
if (part == "bezel") bezel();
if (part == "clamp") clamp_plate();
if (part == "gate")  gate();

module assembly() {
  color("#9aa")    translate([0,0,-plankZ]) plate();
  // палочки-стопоры (пример: спереди и сзади корыта)
  color("#c22") for (sx=[-1,1]) translate([sx*63, 0, -pinDepth]) cylinder(d=pinD-0.3, h=pinDepth+6);
  color("#e8923a") tray();
  color("#555")    translate([clX, 0, floorT + clBossH + clT]) rotate([180,0,0]) clamp_plate();   // прижим проводов
  color("#7a3ea8") translate([bcx, bcy, floorT + bT/2]) cube([bL, bW, bT], center=true);   // понижайка в кармане
  color("#7a3ea8") translate([bcx + 2, bcy, floorT + bT]) cylinder(d=6, h=3);                  // дроссель
  color("#555")    translate([gateX0, bcy, floorT]) gate();                                    // ворота
  translate([pcbCx,0,boardTopC]) rotate([tilt,0,0]) {
    color("#f0b400") translate([0,0,-pcbT/2]) cube([pcbL, pcbW, pcbT], center=true);   // плата
    color("#222")    translate([0,0,glassT/2]) cube([glassL, pcbW, glassT], center=true); // стекло TFT
    color("#3a7bd5") translate([0,0,glassT+0.05]) cube([57.6, 43.2, 0.1], center=true);  // активная зона
    color("#2e5e86") bezel();
  }
}
if (part == "asm") assembly();
if (part == "section") intersection(){ assembly(); translate([pcbCx-500, -500, -50]) cube([500, 1000, 200]); }

if (part == "all") {
  translate([0,  42, 0])    plate();
  translate([-40, -42, ribH]) tray();
  translate([62, -42, glassT + 1.5]) rotate([180,0,0]) bezel();   // рамкой на стол
  translate([30, 3, 0]) clamp_plate();
  translate([45, 3, gateT]) rotate([0,90,0]) gate();      // ворота плашмя
}
echo(str("планка ", plL, "x", plW, " база ", baseT, "+ребро ", ribH, "; отверстий ", nP+1, " шаг ", pinPitch));
