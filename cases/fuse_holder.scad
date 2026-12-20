// Компактный держатель стеклянного предохранителя 6x30 (2 А) — провода припаяны прямо к колпачкам.
// Порядок: припаять провода к торцам предохранителя -> вдавить в ложе (защёлкнется) ->
// провода в прорези на торцах -> надеть крышку до щелчка (язычки прижмут провода = разгрузка пайки).
// Корпус клеить на двусторонний скотч / термоклей плоским дном.
// part = "body" | "lid" | "plate" (оба на одном столе)
part = "plate";

fuseD   = 6.35;   // 6x30 (3AG): диаметр колпачков
fuseL   = 32.0;   // длина с колпачками (бывают 30–32)
wireD   = 1.8;    // провод 20–22 AWG в изоляции
solderL = 4.0;    // место под пайку с каждого торца
endT    = 2.4;    // торцевая стенка
wall    = 1.6;    // боковая стенка
baseT   = 1.2;    // дно
lidT    = 1.2;    // крышка
skirtT  = 1.2;    // юбка крышки
gap     = 0.25;   // зазор крышка/корпус
$fn = 48;

r   = fuseD / 2 + 0.2;            // ложе
c   = baseT + r;                  // ось предохранителя
H   = c + 1.9;                    // верх стенок: щель сверху ~5.6 < 6.35 — защёлка
L   = fuseL + 0.6 + 2 * solderL + 2 * endT;
W   = 2 * r + 2 * wall;
ceil_z = c + fuseD / 2 + 0.35;    // потолок крышки над предохранителем
slotW  = wireD - 0.25;            // прорезь чуть уже провода — зажимает изоляцию
bumpZ  = H - 1.6;                 // защёлки крышки

module body() {
  difference() {
    union() {
      translate([0, -W / 2, 0]) cube([L, W, H]);
      // защёлки по бокам
      for (s = [-1, 1]) translate([3, s * W / 2, bumpZ]) rotate([0, 90, 0]) cylinder(r = 0.45, h = L - 6, $fn = 16);
    }
    // ложе предохранителя
    translate([endT, 0, c]) rotate([0, 90, 0]) cylinder(r = r, h = L - 2 * endT);
    translate([endT, -(r - 0.6), c]) cube([L - 2 * endT, 2 * (r - 0.6), H]);   // щель сверху (защёлка)
    // зоны пайки — шире, под каплю припоя
    for (x = [endT, L - endT - solderL]) translate([x, -(r + 0.5), baseT]) cube([solderL, 2 * (r + 0.5), H]);
    // прорези под провод на торцах (сверху до оси)
    for (x = [-1, L - endT - 1]) {
      translate([x, -slotW / 2, c]) cube([endT + 2, slotW, H]);
      translate([x, 0, c]) rotate([0, 90, 0]) cylinder(d = slotW, h = endT + 2, $fn = 24);
      // заход-фаска сверху, чтобы провод легко вдавить
      translate([x + (endT + 2) / 2, 0, H]) rotate([45, 0, 0]) cube([endT + 2, 2.2, 2.2], center = true);
    }
  }
}

module lid() {
  Wl = W + 2 * gap + 2 * skirtT;
  topZ = ceil_z + lidT;
  skirtBot = bumpZ - 1.2;
  difference() {
    union() {
      // верх
      translate([-skirtT - gap, -Wl / 2, ceil_z]) cube([L + 2 * (skirtT + gap), Wl, lidT]);
      // юбки по бокам
      for (s = [-1, 1]) translate([-skirtT - gap, s > 0 ? W / 2 + gap : -W / 2 - gap - skirtT, skirtBot])
        cube([L + 2 * (skirtT + gap), skirtT, topZ - skirtBot]);
      // юбки на торцах (закрывают пайку сбоку)
      for (x = [-skirtT - gap, L + gap]) translate([x, -Wl / 2, skirtBot]) cube([skirtT, Wl, topZ - skirtBot]);
      // язычки — прижимают провода в прорезях
      for (x = [0.2, L - endT + 0.2]) translate([x, -(slotW - 0.3) / 2, c + wireD / 2 - 0.1]) cube([endT - 0.4, slotW - 0.3, ceil_z - (c + wireD / 2 - 0.1) + 0.01]);
      // заполнение над стенками (между стенкой и потолком) — крышка не болтается
      for (s = [-1, 1]) translate([endT, s > 0 ? r - 0.4 : -W / 2, H + gap]) cube([L - 2 * endT, W / 2 - r + 0.4, ceil_z - H - gap + 0.01]);
    }
    // выход проводов в торцевых юбках
    for (x = [-skirtT - gap - 1, L + gap - 1]) {
      translate([x, -wireD / 2 - 0.2, skirtBot - 1]) cube([skirtT + 2, wireD + 0.4, c - skirtBot + 1]);
      translate([x, 0, c]) rotate([0, 90, 0]) cylinder(d = wireD + 0.4, h = skirtT + 2, $fn = 24);
    }
    // окошко — видно, цел ли предохранитель
    translate([L / 2 - 8, -1.5, ceil_z - 1]) cube([16, 3, lidT + 2]);
    // пазы под защёлки
    for (s = [-1, 1]) translate([2.5, s * (W / 2 + gap), bumpZ]) rotate([0, 90, 0]) cylinder(r = 0.6, h = L - 5, $fn = 16);
  }
}

if (part == "body") body();
if (part == "lid") translate([0, 0, ceil_z + lidT]) mirror([0, 0, 1]) lid();   // печать верхом на стол
if (part == "plate") {
  body();
  translate([0, W + 10, ceil_z + lidT]) mirror([0, 0, 1]) lid();
}
if (part == "assembly") { body(); color("orange", 0.6) lid(); }
