// Заставки при запуске: дорожки света из web/intro-preview.html -> intro.h (одинаковый в машинке и дисплее).
// node tools/mkintro.js
const fs = require('fs'), path = require('path'), root = path.join(__dirname, '..');
const html = fs.readFileSync(path.join(root, 'web/intro-preview.html'), 'utf8');
const a = html.indexOf('const sm='), b = html.indexOf('const $=i=>');
const {V, E} = new Function(html.slice(a, b) + ';return {V,E};')();
const NAMES = ['Глазки', 'Сердце', 'Стартёр', '3-2-1, поехали', 'Волна', 'По очереди'];
let o = `// Сгенерировано tools/mkintro.js из web/intro-preview.html — руками не править.
// Заставки при запуске: яркость 4 ролей света по времени. Один файл для машинки (свет) и дисплея (картинка).
#pragma once
#include <stdint.h>
struct IntroKey { uint16_t t; uint8_t v; };      // t — сотые секунды, v — яркость 0..100
const int INTRO_N = ${V.length}, INTRO_OLD = 5;                // 5 — прежняя проверка света «по очереди»
const uint32_t INTRO_OLD_T0 = 1600;              // в ней свет начинается с этой мс (старый дисплей рисовал контур до команды)
const uint32_t INTRO_WAVE_E = ${Math.round(E * 1000)};              // «Волна»: когда заливает всю машинку, мс
`;
V.forEach((v, i) => v.L.forEach((T, r) => {
  const K = [];
  for (const [t, x] of T) { const k = [Math.round(t * 100), Math.round(x * 100)], p = K[K.length - 1]; if (p && k[0] < p[0]) throw `${v.n} роль ${r}: время назад`; if (!p || p[0] != k[0] || p[1] != k[1]) K.push(k); }
  if (K[0][1] || K[K.length - 1][1]) throw `${v.n} роль ${r}: не с нуля / не до нуля`;
  o += `const IntroKey IN_${i}_${r}[] = {${K.map(k => `{${k}}`).join(',')}};\n`;
}));
o += `struct IntroTrack { const IntroKey* k; uint8_t n; };
#define IN_T(i, r) {IN_##i##_##r, sizeof(IN_##i##_##r) / sizeof(IntroKey)}
const IntroTrack INTRO_TR[INTRO_N][4] = {
${V.map((v, i) => `  {IN_T(${i}, 0), IN_T(${i}, 1), IN_T(${i}, 2), IN_T(${i}, 3)},   // ${NAMES[i]}`).join('\n')}
};
const uint16_t INTRO_MS[INTRO_N] = {${V.map(v => Math.round(v.d * 1000)).join(', ')}};
const char* const INTRO_NAME[INTRO_N] = {${NAMES.map(n => `"${n}"`).join(', ')}};
inline float introLevel(int n, int r, uint32_t ms) {   // 0..1 — яркость роли r заставки n в момент ms
  const IntroTrack& T = INTRO_TR[n][r];
  float t = ms / 10.0f;
  if (t <= T.k[0].t) return T.k[0].v / 100.0f;
  for (int i = 1; i < T.n; i++)
    if (t < T.k[i].t) {
      const IntroKey &a = T.k[i - 1], &b = T.k[i];
      float x = (t - a.t) / (float)(b.t - a.t);
      return (a.v + (b.v - a.v) * x * x * (3 - 2 * x)) / 100.0f;
    }
  return T.k[T.n - 1].v / 100.0f;
}
`;
for (const d of ['firmware/BabyCar', 'firmware/BabyCarDisplay']) fs.writeFileSync(path.join(root, d, 'intro.h'), o);
console.log('intro.h готов,', V.map((v, i) => NAMES[i] + ' ' + v.d.toFixed(1) + ' с').join(', '));
