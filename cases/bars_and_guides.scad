// Один стол: 2 задние планки + 2 направляющие на спинку
use <harness_mounts.scad>
use <strap_guide.scad>
for (i = [0, 1]) translate([0, i * 18, 0]) bar();
translate([0, -44, 0]) for (i = [0, 1]) translate([0, i * 24, 0]) guide();
