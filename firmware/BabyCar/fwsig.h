// Подпись прошивки и защита от дурака при обновлении (машинка v1.2.24+, дисплей v1.3.22+).
// В каждой прошивке есть своя подпись: "BCFW|car|v1.2.N|" или "BCFW|disp|v1.3.N|".
// При заливке ищем подпись в потоке, до Update.end():
//   нет подписи — старая или чужая прошивка, не пишем;
//   подпись другого устройства — не пишем;
//   номер N не больше текущего — не пишем (только повышать).
// Признаки, которые ищем, записаны со сдвигом +1 на букву и раскодируются в ОЗУ —
// иначе прошивка «нашла» бы чужую подпись в самой себе.
#pragma once
struct FwSig {                       // просто найти строку
  char pat[24]; uint8_t i = 0; bool found = false;
  explicit FwSig(const char* shifted) {
    size_t k = 0;
    for (; shifted[k] && k < sizeof(pat) - 1; k++) pat[k] = shifted[k] - 1;
    pat[k] = 0;
  }
  void reset() { i = 0; found = false; }
  void feed(const uint8_t* b, size_t n) {
    for (size_t k = 0; k < n && !found; k++) {
      if (b[k] == (uint8_t)pat[i]) { if (!pat[++i]) found = true; }
      else i = (b[k] == (uint8_t)pat[0]) ? 1 : 0;
    }
  }
};
struct FwTag {                       // найти подпись и взять версию после неё (до '|')
  FwSig s; char ver[16] = ""; uint8_t vl = 0; bool done = false;
  explicit FwTag(const char* shifted) : s(shifted) {}
  void reset() { s.reset(); ver[0] = 0; vl = 0; done = false; }
  bool found() const { return done; }
  void feed(const uint8_t* b, size_t n) {
    size_t k = 0;
    while (k < n && !done) {
      if (!s.found) {                // ищем начало, по байту — чтобы знать, где оно кончилось
        s.feed(b + k, 1); k++;
        continue;
      }
      uint8_t c = b[k++];
      if (c == '|' || vl >= sizeof(ver) - 1) { ver[vl] = 0; done = vl > 0; if (!done) s.reset(); continue; }
      if (c < 32 || c > 126) { s.reset(); vl = 0; continue; }
      ver[vl++] = (char)c;
    }
  }
};
// номер сборки N из "v1.2.N" / "v0.9.N" / "v1.3.N" — линии 0.9 и 1.2 машинки одинаковые по N
inline int fwBuild(const char* v) { int a = 0, b = 0, c = -1; if (*v == 'v') v++; if (sscanf(v, "%d.%d.%d", &a, &b, &c) != 3) return -1; return c; }
// ищем со сдвигом +1: "Bluepad32", "BabyCar Display", "BCFW|car|", "BCFW|disp|"
#define SIG_CAR  "Cmvfqbe43"
#define SIG_DISP "CbczDbs!Ejtqmbz"
#define TAG_CAR  "CDGX}dbs}"
#define TAG_DISP "CDGX}ejtq}"
// Можно ли заливать? nullptr — можно, иначе текст ошибки (в buf).
// wantCar — заливаем в машинку (иначе в дисплей); cur — версия, что стоит сейчас ("" — неизвестна).
inline const char* fwWhyNot(bool wantCar, FwSig& sc, FwSig& sd, FwTag& tc, FwTag& td, const char* cur, char* buf, size_t n) {
  FwTag& mine = wantCar ? tc : td;
  FwTag& other = wantCar ? td : tc;
  bool otherOld = wantCar ? (!tc.found() && sd.found) : (!td.found() && sc.found);
  const char* me = wantCar ? "машинки" : "дисплея";
  const char* him = wantCar ? "ДИСПЛЕЯ" : "МАШИНКИ";
  if (other.found() || otherOld) { snprintf(buf, n, "ОШИБКА: это прошивка %s, а не %s. Ничего не записал.", him, me); return buf; }
  if (!mine.found()) {
    bool oldMine = wantCar ? sc.found : sd.found;
    snprintf(buf, n, oldMine ? "ОШИБКА: старая прошивка %s (без подписи). Ставить можно только новее. Ничего не записал."
                             : "ОШИБКА: это не прошивка %s. Ничего не записал.", me);
    return buf;
  }
  int nNew = fwBuild(mine.ver), nCur = cur && *cur ? fwBuild(cur) : -1;
  if (nNew < 0) { snprintf(buf, n, "ОШИБКА: непонятная версия в файле (%s). Ничего не записал.", mine.ver); return buf; }
  if (nCur >= 0 && nNew == nCur) { snprintf(buf, n, "ОШИБКА: %s уже стоит. Ничего не записал.", mine.ver); return buf; }
  if (nCur >= 0 && nNew < nCur) { snprintf(buf, n, "ОШИБКА: %s старее, чем стоит (%s). Откатывать нельзя. Ничего не записал.", mine.ver, cur); return buf; }
  return nullptr;
}
