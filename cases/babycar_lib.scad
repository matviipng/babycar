// BabyCar — общие детали корпусов. Все размеры в мм.
// Печать: PETG или ASA (PLA в машинке на солнце поведёт), стенки 3-4 периметра, заполнение 25-30%.

$fn = 40;

w    = 2.4;    // стенка
f    = 2.4;    // дно
col  = 9;      // угловые колонны под винты крышки
colO = 2;      // насколько колонна заходит в стенку
selfM3  = 2.6; // отверстие под саморез M3 в пластик
clearM3 = 3.4; // сквозное под M3
lidT = 2.4;    // толщина крышки

// ---------- коробка ----------
// внутренние размеры ix × iy × iz; начало координат — внешний угол дна
function outer(ix, iy) = [ix + 2*w, iy + 2*w];

function colCenters(ox, oy) = [
  [-(col/2 - colO), -(col/2 - colO)], [ox + col/2 - colO, -(col/2 - colO)],
  [-(col/2 - colO), oy + col/2 - colO], [ox + col/2 - colO, oy + col/2 - colO]];

module shell(ix, iy, iz) {
  o = outer(ix, iy);
  difference() {
    union() {
      cube([o[0], o[1], iz + f]);
      for (c = colCenters(o[0], o[1])) translate([c[0] - col/2, c[1] - col/2, 0]) cube([col, col, iz + f]);
    }
    translate([w, w, f]) cube([ix, iy, iz + 1]);
    for (c = colCenters(o[0], o[1])) translate([c[0], c[1], iz + f - 14]) cylinder(d = selfM3, h = 15);
  }
}

// ---------- уши для крепления к кузову ----------
// side: -1 — вдоль стенки y=0, +1 — вдоль стенки y=oy. xs — где продолговатые отверстия, zt — где прорези под стяжки
module flange(ox, oy, side, xs, zt, fw = 13, ft = 3) {
  y0 = side < 0 ? -fw : oy;
  difference() {
    translate([-(col - colO), y0, 0]) cube([ox + 2*(col - colO), fw, ft]);
    for (x = xs) hull() for (d = [-4, 4]) translate([x + d, y0 + fw/2 + side*1.5, -1]) cylinder(d = 4.6, h = ft + 2);
    for (x = zt) translate([x - 2.6, y0 + fw/2 + side*1.5 - 1.3, -1]) cube([5.2, 2.6, ft + 2]);
  }
}

// ---------- U-вырез под провода + язычок крышки ----------
// Вырез открыт сверху: модуль с уже надетыми проводами просто опускается, провода ложатся в вырез.
// Снаружи стенки — «воротник» глубиной collarD, чтобы провода зажимались на длине ~10 мм.
// Язычок крышки входит в вырез и прижимает провода; на кончик — вспененный скотч ~1 мм.
// Рисуется для стенки x=0 (выход наружу в −X); на другие стенки — через on_wall().
collarD = 8;
foam = 1.0;     // зазор под вспененный скотч на кончиках упоров и язычков

module slot_collar(Wo, ztop) {
  translate([-collarD, -(Wo/2 + 4), 0]) cube([collarD + 0.01, Wo + 8, ztop]);
}
module slot_cut(Wo, z0, ztop) {
  translate([-collarD - 1, -Wo/2, z0]) cube([collarD + w + 2, Wo, ztop - z0 + 1]);
}
// язычок в координатах крышки (крышка лежит ровной стороной на столе, язычок растёт вверх)
// zb — высота дна выреза над дном коробки, gap — сколько оставить проводам (без скотча)
module slot_tongue(Wo, zb, ztop, gap) {
  translate([-collarD, -(Wo/2 + 4), 0]) cube([collarD + w, Wo + 8, lidT]);              // крышка над воротником
  translate([-collarD + 0.3, -(Wo/2 - 0.3), lidT - 0.01]) cube([collarD + w - 0.3, Wo - 0.6, ztop - zb - gap - foam + 0.01]);
}
// упор крышки: прижимает плату/модуль на высоте zs (от дна коробки)
module press_post(x, y, zs, ztop, d = 5, hole = 0) {
  translate([x, y, lidT - 0.01]) difference() {
    cylinder(d = d, h = ztop - zs - foam + 0.01);
    if (hole > 0) translate([0, 0, -1]) cylinder(d = hole, h = 100);
  }
}

// ---------- (старый вариант) полка с планкой на винтах — больше не используется ----------
ledgeL = 11;
module clamp_ledge(W, z0) {
  difference() {
    intersection() {
      hull() {
        translate([-ledgeL, -W/2, z0 - 5]) cube([ledgeL, W, 5]);
        translate([-0.01, -W/2, max(0, z0 - 5 - ledgeL)]) cube([0.01 + w, W, 5 + ledgeL]);
      }
      translate([-50, -W/2 - 1, 0]) cube([60, W + 2, 500]);
    }
    for (s = [-1, 1]) translate([-ledgeL/2, s*(W/2 - 4.5), z0 - 12]) cylinder(d = selfM3, h = 13);
  }
}
module clamp_hole(Wo, Ho, z0) { translate([-ledgeL - 1, -Wo/2, z0]) cube([ledgeL + w + 2, Wo, Ho]); }

// Планка: печатать как нарисована, рёбрами вверх, потом перевернуть на провода
module clamp_bar(W) {
  difference() {
    union() {
      translate([0, -W/2, 0]) cube([ledgeL, W, 5]);
      for (x = [3, 8]) translate([x, -W/2 + 9, 5]) rotate([-90, 0, 0]) cylinder(d = 2, h = W - 18, $fn = 4);
    }
    for (s = [-1, 1]) translate([ledgeL/2, s*(W/2 - 4.5), -1]) cylinder(d = clearM3, h = 10);
  }
}

// установка зажима на одну из стенок коробки (ox, oy — внешние размеры)
// wall: "-x", "+x", "-y", "+y"; pos — координата центра вдоль стенки
module on_wall(wall, pos, ox, oy) {
  if (wall == "-x") translate([0, pos, 0]) children();
  if (wall == "+x") translate([ox, pos, 0]) mirror([1, 0, 0]) children();
  if (wall == "-y") translate([pos, 0, 0]) rotate([0, 0, 90]) children();
  if (wall == "+y") translate([pos, oy, 0]) rotate([0, 0, -90]) children();
}

// ---------- крышка ----------
// Нарисована в координатах коробки, ровной стороной вниз. Для печати (part="lid")
// отражается по X, чтобы после переворота лево↔право совпасть с коробкой.
module lid(ix, iy, extra_cuts = false) {
  o = outer(ix, iy);
  cc = colCenters(o[0], o[1]);
  difference() {
    union() {
      hull() for (c = cc) translate([c[0], c[1], 0]) cylinder(r = col/2, h = lidT);
      // бортик внутрь коробки, чтобы крышка не ёрзала
      difference() {
        translate([w + 0.4, w + 0.4, lidT - 0.01]) cube([ix - 0.8, iy - 0.8, 3]);
        translate([w + 2, w + 2, lidT - 1]) cube([ix - 4, iy - 4, 5]);
      }
      children();
    }
    for (c = cc) {
      translate([c[0], c[1], -1]) cylinder(d = clearM3, h = lidT + 2);
      translate([c[0], c[1], -0.01]) cylinder(d1 = 6.4, d2 = clearM3, h = 1.6);   // потай под головку
    }
  }
}

// вентиляционные прорези: n штук длиной len, шириной wd, с шагом pitch вдоль X
module slots_x(n, len, wd, pitch, h) {
  for (i = [0 : n - 1]) translate([i * pitch, 0, 0]) hull() for (y = [0, len]) translate([0, y, 0]) cylinder(d = wd, h = h);
}
