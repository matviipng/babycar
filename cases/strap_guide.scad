// Направляющая плечевого ремня на спинку сиденья (универсальная, 2 шт).
// Пластина прикручивается к спинке 2 саморезами по бокам, ремень 25x1.3 проходит под мостиком.
// Ставить на высоте плеч ребёнка, ближе к центру — ремень не уходит наружу с плеча.
part = "pair";   // guide | pair
$fn = 48;

webW = 25; webT = 1.3;
chW = webW + 2;        // ширина канала под ремень
chH = 3;               // высота канала (ремень скользит свободно)
L = 18;                // длина вдоль ремня
T = 3;                 // толщина пластины
legW = 4;              // стойки мостика
roofD = 4;             // крыша мостика (скруглённая — ремень не трётся)
holeX = chW / 2 + legW + 4.5;
plW = 2 * (holeX + 5);
screwD = 3.8; headD = 7.5;

module rrect(w, h, r) { offset(r) offset(-r) square([w, h], center = true); }

module guide() {
  difference() {
    union() {
      linear_extrude(T) rrect(plW, L, 5);
      // стойки
      for (sx = [-1, 1]) translate([sx * (chW / 2 + legW / 2), 0, T + chH / 2])
        cube([legW, L, chH + 0.01], center = true);
      // крыша: скруглённые кромки по входу/выходу ремня
      hull() for (sy = [-1, 1]) translate([0, sy * (L / 2 - roofD / 2), T + chH + roofD / 2])
        rotate([0, 90, 0]) cylinder(d = roofD, h = chW + 2 * legW, center = true);
    }
    // саморезы с потаем
    for (sx = [-1, 1]) translate([sx * holeX, 0, 0]) {
      translate([0, 0, -1]) cylinder(d = screwD, h = T + 2);
      translate([0, 0, T - (headD - screwD) / 2]) cylinder(d1 = screwD, d2 = headD, h = (headD - screwD) / 2 + 0.01);
      translate([0, 0, T]) cylinder(d = headD, h = 10);
    }
  }
}

if (part == "guide") guide();
if (part == "pair") for (i = [0, 1]) translate([0, i * (L + 6), 0]) guide();
