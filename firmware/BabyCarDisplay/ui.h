// ================== ЭКРАН «ПРИБОРКА» (v1.3) ==================
// Кадр целиком в память не влезает (нет PSRAM), поэтому рисуем полосами: спрайт 320×N,
// весь экран заново для каждой полосы (что не попадает в полосу — пропускается), полосу — на экран.
#include "fonts_ru.h"
#include "lang.h"

// ---------- перевод (v1.3.29) ----------
// В коде всё по-русски; tr() находит перевод по словарю tools/i18n/strings.txt. Нет перевода — остаётся по-русски.
int langNow() { return ds.lang > 3 ? 2 : ds.lang; }     // 0 русский, 1 украинский, 2 английский, 3 испанский; не выбран — английский
bool trMatch(const char* k, const char* s, const char** cs, int* cl, int n) {   // шаблон с {}; куски — в cs/cl
  while (*k && !(k[0] == '{' && k[1] == '}')) { if (*k++ != *s++) return false; }
  if (!*k) return !*s;
  if (n >= 4) return false;
  for (const char* e = s;; e++) {
    cs[0] = s; cl[0] = e - s;
    if (trMatch(k + 2, e, cs + 1, cl + 1, n + 1)) return true;
    if (!*e) return false;
  }
}
const char* tr(const char* s) {
  int L = langNow();
  if (!L || !s) return s;
  bool cyr = false;
  uint32_t h = 2166136261u;
  for (const char* p = s; *p; p++) { uint8_t c = *p; if (c == 0xD0 || c == 0xD1) cyr = true; h = (h ^ c) * 16777619u; }
  if (!cyr) return s;
  int a = 0, b = sizeof(LANG_E) / sizeof(LANG_E[0]) - 1;
  while (a <= b) { int m = (a + b) / 2; if (LANG_E[m].h == h) return LANG_E[m].t[L - 1]; if (LANG_E[m].h < h) a = m + 1; else b = m - 1; }
  static char buf[3][200]; static uint8_t bi = 0;
  for (const LangP& P : LANG_P) {
    const char* cs[5]; int cl[5] = {0};
    if (!trMatch(P.k, s, cs, cl, 0)) continue;
    char* o = buf[bi = (bi + 1) % 3]; size_t n = 0; int k = 0;
    for (const char* t = P.t[L - 1]; *t && n < sizeof(buf[0]) - 1;) {
      if (t[0] == '{' && t[1] == '}') { for (int i = 0; i < cl[k] && n < sizeof(buf[0]) - 1; i++) o[n++] = cs[k][i]; k++; t += 2; }
      else o[n++] = *t++;
    }
    o[n] = 0;
    return o;
  }
  return s;
}

const uint32_t U_BG = 0x0B1018u, U_BG2 = 0x070A0Fu, U_PAN = 0x121A25u, U_PAN2 = 0x1A2433u, U_LINE = 0x1D2734u, U_LINE2 = 0x2C3B4Fu,
               U_CY = 0x00C8FFu, U_ICE = 0xBFF6FFu, U_DIM = 0x5D7088u, U_TXT = 0xDFE9F5u, U_TX2 = 0x8FA3B8u, U_GRN = 0x2EE59Du,
               U_AMB = 0xFFA31Au, U_RED = 0xFF3B3Bu, U_ORG = 0xFF5A36u, U_YEL = 0xFFD23Fu, U_PNK = 0xFF4FD8u, U_BLU = 0x4C9DFFu,
               U_OFF = 0x1E2936u;

lgfx::PointerWrapper fwS, fwM, fwL, fwN, fwX, fwB;
lgfx::VLWfont vfS, vfM, vfL, vfN, vfX, vfB;
const lgfx::IFont* FT_S = &vfS;   // 12, узкий — подписи
const lgfx::IFont* FM = &vfM;   // 15 — текст
const lgfx::IFont* FL = &vfL;   // 19 — заголовки, кнопки
const lgfx::IFont* FN = &vfN;   // 26, цифры
const lgfx::IFont* FX = &vfX;   // 40, цифры
const lgfx::IFont* FB = &vfB;   // 34 — имя и заставки: заглавные, цифры
void fontsInit() {
  fwS.set(FONT_S, sizeof(FONT_S)); vfS.loadFont(&fwS);
  fwM.set(FONT_M, sizeof(FONT_M)); vfM.loadFont(&fwM);
  fwL.set(FONT_L, sizeof(FONT_L)); vfL.loadFont(&fwL);
  fwN.set(FONT_N, sizeof(FONT_N)); vfN.loadFont(&fwN);
  fwX.set(FONT_XL, sizeof(FONT_XL)); vfX.loadFont(&fwX);
  fwB.set(FONT_B, sizeof(FONT_B)); vfB.loadFont(&fwB);
}

struct H {
  uint32_t h = 2166136261u;
  H& operator<<(int32_t v) { h = (h ^ (uint32_t)v) * 16777619u; return *this; }
  H& str(const char* s) { while (*s) *this << *s++; return *this; }
};
uint32_t mix(uint32_t a, uint32_t b, float t) {
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  int r = ((a >> 16) & 255) + (int)((((int)(b >> 16) & 255) - (int)((a >> 16) & 255)) * t);
  int g = ((a >> 8) & 255) + (int)((((int)(b >> 8) & 255) - (int)((a >> 8) & 255)) * t);
  int bl = (a & 255) + (int)((((int)b & 255) - (int)(a & 255)) * t);
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)bl;
}

// ---------- холст-полоса ----------
struct Cv {
  LGFX_Sprite* s = nullptr;
  int oy = 0, bh = 0;
  bool first = true;
  bool vis(int y, int h) const { return y + h > oy && y < oy + bh; }
  void fill(int x, int y, int w, int h, uint32_t c) { if (vis(y, h)) s->fillRect(x, y - oy, w, h, c); }
  void rr(int x, int y, int w, int h, int r, uint32_t c) { if (vis(y, h)) s->fillSmoothRoundRect(x, y - oy, w, h, r, c); }
  void panel(int x, int y, int w, int h, int r, uint32_t f, uint32_t b) { if (!vis(y, h)) return; rr(x, y, w, h, r, b); rr(x + 1, y + 1, w - 2, h - 2, r > 1 ? r - 1 : 0, f); }
  void circle(int x, int y, int r, uint32_t c) { if (vis(y - r, 2 * r + 1)) s->fillSmoothCircle(x, y - oy, r, c); }
  void ring(int x, int y, int r, uint32_t c) { if (vis(y - r, 2 * r + 1)) s->drawCircle(x, y - oy, r, c); }
  void arc(int x, int y, int r0, int r1, float a0, float a1, uint32_t c) { if (vis(y - r1, 2 * r1 + 1)) s->fillArc(x, y - oy, r0, r1, a0, a1, c); }
  void line(int x0, int y0, int x1, int y1, uint32_t c) { if (vis(min(y0, y1), abs(y1 - y0) + 1)) s->drawLine(x0, y0 - oy, x1, y1 - oy, c); }
  void wl(int x0, int y0, int x1, int y1, float r, uint32_t c) { int k = (int)r + 2; if (vis(min(y0, y1) - k, abs(y1 - y0) + 2 * k)) s->drawWideLine(x0, y0 - oy, x1, y1 - oy, r, c); }
  void wedge(int x0, int y0, int x1, int y1, float r0, float r1, uint32_t c) { int k = (int)max(r0, r1) + 2; if (vis(min(y0, y1) - k, abs(y1 - y0) + 2 * k)) s->drawWedgeLine(x0, y0 - oy, x1, y1 - oy, r0, r1, c); }
  void tri(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t c) {
    int a = min(y0, min(y1, y2)), b = max(y0, max(y1, y2));
    if (vis(a, b - a + 1)) s->fillTriangle(x0, y0 - oy, x1, y1 - oy, x2, y2 - oy, c);
  }
  void hl(int x, int y, int w, uint32_t c) { if (y >= oy && y < oy + bh) s->drawFastHLine(x, y - oy, w, c); }
  void vl(int x, int y, int h, uint32_t c) { if (vis(y, h)) s->drawFastVLine(x, y - oy, h, c); }
  void bg(uint32_t c1 = 0x0E151Fu, uint32_t c2 = U_BG2) { for (int y = oy; y < oy + bh; y++) s->drawFastHLine(0, y - oy, 320, mix(c1, c2, y / 240.0f)); }
  int text(const char* t, int x, int y, const lgfx::IFont* f, uint32_t c, lgfx::textdatum_t d = TD_ML) {
    t = tr(t);
    s->setFont(f);
    int h = s->fontHeight();
    if (!vis(y - h / 2 - 2, h + 4)) return 0;
    s->setTextColor(c);
    s->setTextDatum(d);
    return s->drawString(t, x, y - oy);
  }
  int raw(const char* t, int x, int y, const lgfx::IFont* f, uint32_t c, lgfx::textdatum_t d = TD_ML) {
    s->setFont(f); int h = s->fontHeight();
    if (vis(y - h / 2 - 2, h + 4)) { s->setTextColor(c); s->setTextDatum(d); s->drawString(t, x, y - oy); }
    return s->textWidth(t);
  }
  int rawWidth(const char* t, const lgfx::IFont* f) { s->setFont(f); return s->textWidth(t); }
  int tw(const char* t, const lgfx::IFont* f) { t = tr(t); s->setFont(f); return s->textWidth(t); }
  // текст с разрядкой (имя). Не влезает в maxw — разрядка меньше.
  static int chLen(const char* t) { uint8_t c = *t; return c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4; }
  int rawW(const char* t, const lgfx::IFont* f, int& n) {
    s->setFont(f);
    int w = 0; n = 0;
    for (const char* p = t; *p; n++) { int L = chLen(p); char b[5] = {0}; strncpy(b, p, L); w += s->textWidth(b); p += strlen(b); }
    return w;
  }
  void spaced(const char* t, int cx, int y, const lgfx::IFont* f, uint32_t c, int sp, int maxw = 300) {
    int n, w = rawW(t, f, n);
    if (n > 1 && w + sp * (n - 1) > maxw) sp = max(1, (maxw - w) / (n - 1));
    int x = cx - (w + sp * (n - 1)) / 2;
    for (const char* p = t; *p;) { int L = chLen(p); char b[5] = {0}; strncpy(b, p, L); text(b, x, y, f, c, TD_ML); x += s->textWidth(b) + sp; p += strlen(b); }
  }
} cv;

// ---------- зоны касания ----------
enum { ZK_TAP, ZK_HOLD, ZK_SLIDE };
enum Act : uint8_t {
  A_NOP, A_BACK, A_GO, A_STOP, A_POWER, A_MCLOSE, A_OFF, A_RESTART, A_START, A_LZONE, A_LT, A_TOG, A_SLIDE,
  A_MTAB, A_PAIR, A_LOGCLR, A_UPDT, A_UPDGO, A_TCAL, A_WPICK, A_WDIR, A_WNONE, A_WAGAIN, A_WPREV, A_WSAVE,
  A_WSEL, A_WTEST, A_WANS, A_WREDO, A_WSTART, A_WSAVE2,
  A_LANS, A_LAGAIN, A_LSAVE, A_BRAKE, A_CHGOFF, A_WIFI, A_UPOFFER, A_DEMO, A_WIFI15, A_UPDONE, A_INTRO, A_INSKIP, A_NETCHK, A_UPALL, A_UPLATER, A_LANG,
  A_SETNEXT, A_SETBACK, A_SETLANG, A_SETWAKE, A_SETAGAIN, A_FACTORY, A_CTL,
  A_KEY, A_KDEL, A_KLAY, A_KOK, A_KBNAME, A_NET, A_NETSCAN, A_NETPAGE, A_NETS, A_HOW, A_KBAP, A_STAB
};
struct Zone { int16_t x, y, w, h; uint8_t id, kind; int16_t arg, lo, hi, step, tw; uint16_t ms; };
const int NZ = 64;
Zone zones[NZ];
int nz = 0;
int pressId = -1, pressArg = 0;
float holdP = 0;
void zone(int x, int y, int w, int h, uint8_t id, int arg = 0, uint8_t kind = ZK_TAP, uint16_t ms = 1500) {
  if (!cv.first || nz >= NZ) return;
  Zone& z = zones[nz++];
  z.x = x; z.y = y; z.w = w; z.h = h; z.id = id; z.kind = kind; z.arg = arg; z.lo = z.hi = z.step = z.tw = 0; z.ms = ms;
}
bool pressed(int id, int arg = 0) { return pressId == id && pressArg == arg; }
int uiHitIdx(int x, int y) {
  for (int i = nz - 1; i >= 0; i--) { const Zone& z = zones[i]; if (x >= z.x && x < z.x + z.w && y >= z.y && y < z.y + z.h) return i; }
  return -1;
}
int uiHit(int x, int y) { int i = uiHitIdx(x, y); return i < 0 ? -1 : zones[i].id; }

// ---------- экраны ----------
enum Scr { S_BOOT, S_HOME, S_LIGHTS, S_DELAYS, S_SET, S_DRIVE, S_MODES, S_STEER, S_PAD, S_DISP, S_SERVICE,
           S_CALHUB, S_WCAL, S_LCAL, S_UPDATE, S_LOCK, S_CHARGE, S_INTRO, S_WIFI, S_LANG, S_SETUP, S_ABOUT, S_KEYB, S_NETS, S_CAL };
Scr scr = S_BOOT;
int page = 0;                       // для USB-консоли (старое)
Scr stk[8]; int nst = 0;
uint32_t scrT0 = 0;
bool menuOpen = false;
char toastMsg[96] = "";
uint32_t toastUntil = 0;
extern char sdCarVer[16];
bool demoMode = false;              // v1.3.14: ДЕМО с замка — смотреть настройки и журнал без машинки
uint32_t chgDoneAt = 0;             // зарядку сняли — 2.5 с показываем «СНЯЛИ»
extern uint32_t wifiKeepUntil;
// «мм:сс» до выключения Wi-Fi или «выкл»
void wifiLeft(char* w, size_t n) {
  if (!wifiOn || !wifiKeepUntil) { strlcpy(w, "выкл", n); return; }
  int32_t ms = (int32_t)(wifiKeepUntil - millis());
  unsigned long s = ms > 0 ? (ms + 999) / 1000 : 0;
  snprintf(w, n, "%lu:%02lu", s / 60, s % 60);
}
bool updOffer(); bool updAsk(); bool carNewer(); bool dispNewer(); bool carOnNet(); bool dispOnNet();
const char* carNewVer(); const char* dispNewVer();
extern char sdDispVer[16];
void toast(const char* m, uint32_t ms = 2200) { strlcpy(toastMsg, tr(m), sizeof(toastMsg)); toastUntil = millis() + ms; }

// ---------- значения: настройки машинки (0..NK-1) и экрана ----------
enum { DK_BRIGHT = 100, DK_SCROFF, DK_SLEEP, DK_VOL, DK_KMH, DK_WIFI, DK_CLICK, DK_WIFIOFF, DK_APAUTO, DK_UPAUTO, DK_NIGHT };
int getV(int k) {
  if (k < NK) return car.cfg[k];
  switch (k) {
    case DK_BRIGHT: return ds.bright;  case DK_SCROFF: return ds.scrOff; case DK_SLEEP: return ds.sleepMin;
    case DK_VOL: return ds.vol;        case DK_KMH: return ds.kmh10;     case DK_WIFI: return wifiOn;
    case DK_CLICK: return ds.click;
    case DK_WIFIOFF: return ds.wifiOffMin;
    case DK_APAUTO: return ds.apAuto;
    case DK_UPAUTO: return ds.upAuto;
    case DK_NIGHT: return ds.night;
  }
  return 0;
}
bool dsDirty = false;
void setV(int k, int v, bool send) {
  if (k < NK) {
    car.cfg[k] = v; car.cfgAt[k] = millis();
    if (send) { linkSet(CFG_KEYS[k], v); car.want[k] = v; }
    return;
  }
  switch (k) {
    case DK_BRIGHT: ds.bright = v; break;
    case DK_SCROFF: ds.scrOff = v; break;
    case DK_SLEEP: ds.sleepMin = v; break;
    case DK_VOL: ds.vol = v; break;
    case DK_KMH: ds.kmh10 = v; break;
    case DK_WIFI: if (send) wifiApply(v); break;   // v1.3.12: вкл при каждом запуске, выкл — до сна
    case DK_CLICK: ds.click = v; break;
    case DK_WIFIOFF: ds.wifiOffMin = constrain(v, 5, 60); break;
    case DK_APAUTO: ds.apAuto = v; break;
    case DK_UPAUTO: ds.upAuto = v; break;
    case DK_NIGHT: ds.night = constrain(v, 0, 24); break;
  }
  dsDirty = true;
  if (send) { saveDs(); dsDirty = false; }
}
void fmtv(char* b, size_t n, int k, int v, int div, const char* unit) {
  if (k == DK_SCROFF) { const char* L[5] = {"30 с", "1 мин", "5 мин", "10 мин", "никогда"}; strlcpy(b, L[constrain(v, 0, 4)], n); return; }
  if (k == DK_VOL) { const char* L[4] = {"выкл", "тихо", "средне", "громко"}; strlcpy(b, L[constrain(v, 0, 3)], n); return; }
  if (k == DK_NIGHT) { if (v) snprintf(b, n, "%02d:00", v % 24); else strlcpy(b, "выкл", n); return; }
  if (k == DK_BRIGHT) { snprintf(b, n, "%d%%", (v + 1) * 25); return; }
  if (v == 0 && (k == DK_SLEEP || k == K_AUT)) { strlcpy(b, "никогда", n); return; }
  if (v == 0 && k == K_HZM) { strlcpy(b, "выкл", n); return; }
  if (v < 0) { strlcpy(b, "--", n); return; }
  if (div == 10) snprintf(b, n, "%d.%d%s", v / 10, v % 10, tr(unit));
  else snprintf(b, n, "%d%s", v, tr(unit));
}

// ---------- детали ----------
void hdr(const char* t, const char* extra = nullptr) {
  cv.fill(0, 0, 320, 26, U_BG2);
  cv.hl(0, 26, 320, U_LINE);
  cv.panel(4, 3, 26, 20, 6, pressed(A_BACK) ? U_LINE2 : U_PAN, U_LINE2);
  cv.wl(19, 8, 14, 13, 1.1f, U_CY); cv.wl(14, 13, 19, 18, 1.1f, U_CY);
  cv.text(t, 38, 13, FM, U_TXT);
  if (extra) cv.text(extra, 314, 13, FT_S, U_DIM, TD_MR);
  zone(0, 0, 90, 28, A_BACK);
}
void btn(int x, int y, int w, int h, const char* label, uint8_t id, int arg = 0, uint32_t acc = 0, bool on = false, const lgfx::IFont* f = nullptr) {
  bool pr = pressed(id, arg);
  cv.panel(x, y, w, h, 8, pr ? U_LINE2 : (on ? mix(U_PAN, acc, 0.18f) : U_PAN), on ? acc : U_LINE2);
  if (!f) f = FM;
  if (f == FL && cv.tw(label, f) > w - 8) f = FM;             // перевод длиннее — шрифт поменьше
  if (f == FM && cv.tw(label, f) > w - 6) f = FT_S;
  cv.text(label, x + w / 2, y + h / 2, f, on ? acc : U_TXT, TD_MC);
  zone(x, y, w, h, id, arg);
}
void holdBtn(int x, int y, int w, int h, const char* label, uint8_t id, uint32_t acc, uint16_t ms = 1500, int arg = 0) {
  bool pr = pressed(id, arg);
  cv.panel(x, y, w, h, 9, U_PAN, acc);
  if (pr && holdP > 0) { int fw = max(10, (int)((w - 4) * holdP)); cv.rr(x + 2, y + 2, fw, h - 4, 7, mix(U_PAN, acc, 0.45f)); }
  const lgfx::IFont* f = h >= 36 ? FL : FM;
  if (f == FL && cv.tw(label, f) > w - 8) f = FM;
  if (f == FM && cv.tw(label, f) > w - 6) f = FT_S;
  cv.text(label, x + w / 2, y + h / 2, f, pr ? U_TXT : acc, TD_MC);
  zone(x, y, w, h, id, arg, ZK_HOLD, ms);
}
void tog(int x, int y, bool on) {
  cv.rr(x, y, 40, 22, 11, on ? mix(U_PAN, U_CY, 0.5f) : U_LINE);
  cv.circle(on ? x + 29 : x + 11, y + 11, 8, on ? U_ICE : U_DIM);
}
void togRow(int y, int key, const char* label, int x = 8, int w = 304) {
  cv.text(label, x, y + 13, cv.tw(label, FM) > w - 48 ? FT_S : FM, U_TX2);
  tog(x + w - 40, y + 2, getV(key) > 0);
  zone(x, y, w, 26, A_TOG, key);
}
void slRow(int y, int key, const char* label, int lo, int hi, int step, int div, const char* unit, int x = 8, int w = 304, int labW = 128) {
  int v = getV(key);
  cv.text(label, x, y + 13, cv.tw(label, FM) > labW - 8 ? FT_S : FM, U_TX2);   // длинное — мельче
  char b[16]; fmtv(b, sizeof(b), key, v, div, unit);
  cv.text(b, x + w, y + 13, FM, U_TXT, TD_MR);
  int tx = x + labW, tw = w - labW - 62;
  float f = v < lo ? 0 : (float)(v - lo) / max(1, hi - lo);
  f = constrain(f, 0.0f, 1.0f);
  int kx = tx + (int)(tw * f);
  bool pr = pressed(A_SLIDE, key);
  cv.rr(tx, y + 11, tw, 4, 2, U_LINE);
  if (kx > tx) cv.rr(tx, y + 11, kx - tx + 2, 4, 2, U_CY);
  cv.circle(kx, y + 13, pr ? 9 : 7, pr ? U_CY : mix(U_CY, U_BG, 0.55f));
  cv.circle(kx, y + 13, pr ? 6 : 5, U_ICE);
  if (cv.first && nz < NZ) {
    zone(x, y, w, 26, A_SLIDE, key, ZK_SLIDE);
    Zone& z = zones[nz - 1]; z.lo = lo; z.hi = hi; z.step = step; z.tw = max(40, tw);
  }
}
void help(int y, const char* t, int x = 8) { cv.text(t, x, y, FT_S, U_DIM); }

// ---------- значки ----------
void icDrl(int x, int y, uint32_t c) {
  cv.arc(x - 3, y, 0, 7, 90, 270, c);
  for (int i = -1; i <= 1; i++) cv.wl(x + 1, y + i * 5, x + 9, y + i * 5, 1.0f, c);
}
void icHigh(int x, int y, uint32_t c) {
  cv.arc(x + 3, y, 0, 7, 270, 450, c);
  for (int i = -1; i <= 1; i++) cv.wl(x - 9, y + i * 5, x - 1, y + i * 5, 1.0f, c);
}
void icHaz(int x, int y, uint32_t c) {
  cv.tri(x, y - 10, x - 11, y + 8, x + 11, y + 8, c);
  cv.tri(x, y - 5, x - 7, y + 6, x + 7, y + 6, U_BG);
  cv.tri(x, y - 1, x - 3, y + 4, x + 3, y + 4, c);
}
void icBrk(int x, int y, uint32_t c) {
  cv.ring(x, y, 7, c); cv.ring(x, y, 6, c);
  cv.vl(x, y - 4, 5, c); cv.vl(x + 1, y - 4, 5, c); cv.fill(x, y + 3, 2, 2, c);
  cv.arc(x, y, 9, 11, 130, 230, c); cv.arc(x, y, 9, 11, 310, 410, c);
}
void icWifi(int x, int y, uint32_t c) {
  cv.arc(x, y + 6, 11, 13, 225, 315, c); cv.arc(x, y + 6, 6, 8, 225, 315, c); cv.circle(x, y + 6, 2, c);
}
void icPad(int x, int y, uint32_t c) {
  cv.rr(x - 11, y - 6, 22, 11, 5, c); cv.circle(x - 7, y + 4, 4, c); cv.circle(x + 7, y + 4, 4, c);
  cv.rr(x - 8, y - 3, 16, 5, 2, U_BG);
}
void icCar(int x, int y, uint32_t c) {   // v1.3.40: связь с машинкой
  cv.rr(x - 6, y - 8, 12, 7, 2, c); cv.rr(x - 11, y - 3, 22, 8, 2, c);
  cv.circle(x - 6, y + 5, 3, c); cv.circle(x + 6, y + 5, 3, c);
  cv.circle(x - 6, y + 5, 1, U_BG); cv.circle(x + 6, y + 5, 1, U_BG);
}
void icClimb(int x, int y, uint32_t c) { cv.tri(x - 11, y + 8, x + 11, y - 4, x + 11, y + 8, c); cv.wl(x - 6, y + 2, x - 6, y - 8, 1.0f, c); cv.tri(x - 10, y - 5, x - 2, y - 5, x - 6, y - 10, c); }
void icDesc(int x, int y, uint32_t c) { cv.tri(x - 11, y - 4, x - 11, y + 8, x + 11, y + 8, c); cv.wl(x + 6, y - 9, x + 6, y + 1, 1.0f, c); cv.tri(x + 2, y - 1, x + 10, y - 1, x + 6, y + 4, c); }
void icSup(int x, int y, uint32_t c) { cv.tri(x + 2, y - 11, x - 7, y + 2, x + 1, y + 2, c); cv.tri(x - 2, y + 11, x + 7, y - 2, x - 1, y - 2, c); }
void icAuto(int x, int y, uint32_t c) { cv.ring(x, y, 9, c); cv.ring(x, y, 8, c); cv.text("A", x, y, FT_S, c, TD_MC); }
void icGear(int x, int y, uint32_t c) {
  for (int i = 0; i < 8; i++) { float a = i * PI / 4; cv.wl(x + cosf(a) * 6, y + sinf(a) * 6, x + cosf(a) * 10, y + sinf(a) * 10, 2.0f, c); }
  cv.circle(x, y, 7, c); cv.circle(x, y, 3, U_BG2);
}
void icPower(int x, int y, uint32_t c) { cv.arc(x, y, 7, 9, 300, 600, c); cv.wl(x, y - 11, x, y - 2, 1.2f, c); }

// ---------- состояние для экранов ----------
float uiSpd = 0, uiBat = 0, tripKm = 0;
uint32_t hazSeen = 0;
bool hazActive() { return carOnline() && ((car.lt & 2) || car.rl[1] > 0 || millis() - hazSeen < 1300); }
bool blinkOn() { return (millis() / 450) % 2 == 0; }
int padBars() { return car.pad == 1 && car.pb >= 0 ? constrain((car.pb + 19) / 20, 0, 5) : 0; }

// ===================== ГЛАВНЫЙ =====================
void dial(int cx, int cy, int r, float f, float red, bool redLow, const char* lab, const char* val, const char* unit, int maxLab, bool bat) {
  if (!cv.vis(cy - r, 2 * r + 1)) return;
  cv.circle(cx, cy, r, U_LINE2);
  cv.circle(cx, cy, r - 2, 0x0A0F16u);
  cv.arc(cx, cy, r - 10, r - 6, 135, 405, U_LINE);
  f = constrain(f, 0.0f, 1.0f);
  float a1 = 135 + 270 * f;
  for (float a = 135; a < a1 - 0.1f; a += 9) {
    float t = (a - 135) / 270;
    uint32_t c = bat ? (f <= 0.2f ? U_RED : f <= 0.4f ? U_AMB : mix(U_CY, U_GRN, t)) : (t < 0.6f ? U_CY : mix(U_CY, U_ORG, (t - 0.6f) / 0.4f));
    cv.arc(cx, cy, r - 11, r - 5, a, min(a + 9.5f, a1), c);
  }
  for (int i = 0; i <= 20; i++) {
    float a = (135 + i * 13.5f) * PI / 180, ca = cosf(a), sa = sinf(a);
    bool big = i % 2 == 0;
    bool rz = redLow ? i / 20.0f < red : i / 20.0f >= red;
    int r0 = r - 14, r1 = big ? r - 20 : r - 17;
    cv.wl(cx + ca * r0, cy + sa * r0, cx + ca * r1, cy + sa * r1, big ? 0.9f : 0.5f, rz ? U_ORG : 0x4A5B70u);
    if (i % 4 == 0) {
      char b[6]; snprintf(b, sizeof(b), "%d", i * maxLab / 20);
      cv.text(b, cx + ca * (r - 29), cy + sa * (r - 29), FT_S, U_DIM, TD_MC);
    }
  }
  cv.text(lab, cx, cy - 13, FT_S, U_DIM, TD_MC);
  float a = a1 * PI / 180, ca = cosf(a), sa = sinf(a);
  cv.wedge(cx - ca * 8, cy - sa * 8, cx + ca * (r - 13), cy + sa * (r - 13), 2.6f, 0.7f, mix(U_ORG, U_BG, 0.55f));
  cv.wedge(cx - ca * 8, cy - sa * 8, cx + ca * (r - 13), cy + sa * (r - 13), 1.8f, 0.5f, U_ORG);
  cv.circle(cx, cy, 6, U_CY); cv.circle(cx, cy, 4, U_PAN2);
  cv.text(val, cx, cy + 23, FN, U_TXT, TD_MC);
  cv.text(unit, cx, cy + 44, FT_S, U_DIM, TD_MC);
}

void miniCar(int x, int y) {   // 44×70, нос вверху
  bool on = carOnline();
  float d = on ? car.rl[0] / 100.0f : 0, t = on ? car.rl[2] / 100.0f : 0, hi = on ? car.rl[3] / 100.0f : 0;
  if (hi > 0) { cv.tri(x + 13, y + 2, x + 2, y - 16, x + 22, y - 16, mix(U_BG, U_ICE, 0.18f + 0.2f * hi)); cv.tri(x + 31, y + 2, x + 22, y - 16, x + 42, y - 16, mix(U_BG, U_ICE, 0.18f + 0.2f * hi)); }
  cv.panel(x, y, 44, 70, 11, 0x141C28u, on ? U_CY : U_LINE2);
  cv.rr(x + 7, y + 17, 30, 15, 4, 0x0A0E14u);
  cv.rr(x + 9, y + 47, 26, 10, 3, 0x0A0E14u);
  uint32_t dc = mix(U_OFF, U_ICE, d > 0 ? 0.35f + 0.65f * d : 0);
  cv.rr(x + 6, y + 3, 11, 4, 2, dc); cv.rr(x + 27, y + 3, 11, 4, 2, dc);
  uint32_t tc = mix(0x2A1416u, 0xFF2A3Du, t > 0 ? 0.3f + 0.7f * t : 0);
  cv.rr(x + 6, y + 63, 11, 4, 2, tc); cv.rr(x + 27, y + 63, 11, 4, 2, tc);
  if (hazActive() && blinkOn()) { cv.circle(x + 3, y + 8, 3, U_AMB); cv.circle(x + 41, y + 8, 3, U_AMB); cv.circle(x + 3, y + 62, 3, U_AMB); cv.circle(x + 41, y + 62, 3, U_AMB); }
}

void modeChip() {
  bool on = carOnline();
  char t[48]; uint32_t c; int ic = 0;   // 1 стоп 2 старт 3 подъём 4 спуск 5 super 6 авто
  if (!on) { strlcpy(t, tr("НЕТ СВЯЗИ"), sizeof(t)); c = U_DIM; }
  else if (car.upd) { strlcpy(t, tr("ОБНОВЛЕНИЕ"), sizeof(t)); c = U_AMB; }
  else if (car.e) { strlcpy(t, tr(car.brk ? "СТОП · тормоз" : "СТОП"), sizeof(t)); c = U_RED; ic = 1; }
  else if (car.sup) { strlcpy(t, tr("SUPER"), sizeof(t)); c = U_PNK; ic = 5; }
  else if (car.a) { strlcpy(t, tr("АВТОПИЛОТ"), sizeof(t)); c = U_CY; ic = 6; }
  else if (car.h == 2) { strlcpy(t, tr("ПОДЪЁМ"), sizeof(t)); c = U_YEL; ic = 3; }
  else if (car.h == 1) { strlcpy(t, tr("СПУСК"), sizeof(t)); c = U_GRN; ic = 4; }
  else { strlcpy(t, tr("СТАРТ"), sizeof(t)); c = U_GRN; ic = 2; }
  if (on && car.ht > 0 && (car.h || car.a)) { char b[12]; snprintf(b, sizeof(b), tr("  %d с"), car.ht); strlcat(t, b, sizeof(t)); }
  int w = cv.tw(t, FM) + (ic ? 22 : 0) + 18;
  int x = 160 - w / 2;
  bool pr = pressed(A_STOP);
  cv.panel(x, 2, w, 20, 10, pr ? U_LINE2 : mix(U_BG2, c, 0.12f), mix(U_BG2, c, 0.6f));
  int tx = x + 9;
  if (ic) {
    int ix = tx + 6, iy = 12;
    if (ic == 1) cv.fill(ix - 4, iy - 4, 9, 9, c);
    else if (ic == 2) cv.circle(ix, iy, 4, c);
    else if (ic == 3) cv.tri(ix - 5, iy + 4, ix + 5, iy + 4, ix, iy - 5, c);
    else if (ic == 4) cv.tri(ix - 5, iy - 4, ix + 5, iy - 4, ix, iy + 5, c);
    else if (ic == 5) { cv.tri(ix + 1, iy - 7, ix - 4, iy + 1, ix + 1, iy + 1, c); cv.tri(ix - 1, iy + 7, ix + 4, iy - 1, ix - 1, iy - 1, c); }
    else cv.ring(ix, iy, 5, c);
    tx += 22;
  }
  cv.text(t, tx, 12, FM, c);
  if (on && !car.e) zone(x - 10, 0, w + 20, 26, A_STOP);   // тап по режиму на ходу — СТОП
}

void powerSheet() {
  zone(0, 0, 320, 86, A_MCLOSE);
  zone(0, 86, 320, 154, A_NOP);
  cv.fill(0, 86, 320, 154, 0x0D131Cu);
  cv.hl(0, 86, 320, U_LINE2);
  cv.text("Зажми кнопку, пока не заполнится", 160, 100, FT_S, U_DIM, TD_MC);
  holdBtn(12, 112, 296, 44, "Выключить машинку", A_OFF, U_RED);
  holdBtn(12, 162, 296, 34, "Перезапустить", A_RESTART, U_CY);
  btn(12, 202, 296, 32, "Отмена", A_MCLOSE);
}

void updSheet() {                  // v1.3.27: скачали новое — спросить
  zone(0, 0, 320, 240, A_NOP);
  cv.panel(10, 40, 300, 176, 14, 0x0D131Cu, U_GRN);
  cv.text("ЕСТЬ ОБНОВЛЕНИЕ", 160, 64, FL, U_GRN, TD_MC);
  char b[64];
  int y = 92;
  if (carNewer()) { snprintf(b, sizeof(b), tr("Машинка: %s → %s"), car.ver, carNewVer()); cv.text(b, 160, y, FM, U_TXT, TD_MC); y += 20; }
  if (dispNewer()) { snprintf(b, sizeof(b), tr("Дисплей: %s → %s"), DVERSION, dispNewVer()); cv.text(b, 160, y, FM, U_TXT, TD_MC); y += 20; }
  cv.text(carOnNet() || dispOnNet() ? "Скачаю и поставлю, это пара минут." : "Займёт около минуты. Машинку не трогай.", 160, y + 2, FT_S, U_DIM, TD_MC);
  btn(22, 154, 108, 50, "Потом", A_UPLATER, 0, 0, false, FL);
  btn(140, 154, 158, 50, "ОБНОВИТЬ", A_UPALL, 0, U_GRN, true, FL);
}
void drawHome() {
  cv.bg();
  bool on = carOnline();
  cv.text(ownName, 8, 12, FT_S, U_DIM);
  modeChip();
  char v[12], u[24];
  snprintf(v, sizeof(v), "%.1f", uiSpd);
  dial(68, 88, 60, uiSpd / 10.0f, 0.8f, false, "СКОРОСТЬ", v, "км/ч", 10, false);
  int pct = shownPct();
  if (pct >= 0) snprintf(v, sizeof(v), "%d", (int)roundf(uiBat)); else strcpy(v, "--");
  float sv = shownV();
  if (sv > 1) snprintf(u, sizeof(u), tr("%% · %.1f В"), sv); else strcpy(u, "%");
  if (charging()) strcpy(u, "заряжается");
  dial(252, 88, 60, pct >= 0 ? uiBat / 100.0f : 0, 0.2f, true, "АКБ", v, u, 100, true);
  miniCar(138, 32);
  int pb = padBars();
  for (int i = 0; i < 5; i++) {
    int h = 5 + i * 2;
    uint32_t c = i < pb ? (pb <= 1 ? U_ORG : U_CY) : U_LINE;
    cv.rr(141 + i * 8, 123 - h, 6, h, 1, c);
  }
  cv.text(getV(K_CTL) == 1 ? "ТЕЛЕФОН" : on && car.pad == 1 ? "ГЕЙМПАД" : "нет геймпада", 160, 132, FT_S, U_DIM, TD_MC);
  // контрольные лампы
  int y = 162;
  bool drl = on && car.rl[0] > 0, hi = on && car.rl[3] > 0, brk = on && (car.rl[2] > 0 && car.rl[2] >= car.cfg[K_LBR] && car.cfg[K_LBR] > 0);
  icCar(55, y, on ? U_GRN : U_OFF);
  icDrl(85, y, drl ? U_GRN : U_OFF);
  icHaz(115, y, hazActive() && blinkOn() ? U_AMB : U_OFF);
  icHigh(145, y, hi ? U_BLU : U_OFF);
  icBrk(175, y, brk ? U_RED : U_OFF);
  icWifi(205, y - 2, wifiOn ? U_CY : U_OFF);
  icPad(235, y, on && car.pad == 1 ? U_ICE : U_OFF);
  if (on && car.h == 1) icDesc(265, y, U_GRN);
  else if (on && car.sup) icSup(265, y, U_PNK);
  else if (on && car.a) icAuto(265, y, U_CY);
  else icClimb(265, y, on && car.h == 2 ? U_YEL : U_OFF);
  char b[64];
  if (!on) strlcpy(b, demoMode ? "ДЕМО · машинки нет" : "машинка не на связи", sizeof(b));
  else snprintf(b, sizeof(b), tr("поездка %.1f км · %lu мин"), tripKm, (unsigned long)(car.up / 60));
  if (netRun) { if (netPct < 0) strlcpy(b, "ищу обновления…", sizeof(b)); else snprintf(b, sizeof(b), tr("качаю обновление · %d%%"), (int)netPct); }
  if (updOffer()) {
    strlcpy(b, "Есть обновление. Спрошу в СТОПе", sizeof(b));
    btn(20, 172, 280, 24, b, A_UPOFFER, 0, blinkOn() ? U_GRN : U_CY, blinkOn(), FT_S);
  } else cv.text(b, 160, 184, FT_S, on ? U_DIM : U_AMB, TD_MC);
  // низ
  cv.fill(0, 198, 320, 42, U_BG2);
  cv.hl(0, 198, 320, U_LINE);
  bool p1 = pressed(A_GO, S_SET), p2 = pressed(A_POWER), p3 = pressed(A_GO, S_WIFI);
  if (p1) cv.fill(0, 199, 128, 41, U_PAN);
  if (p3) cv.fill(129, 199, 97, 41, U_PAN);
  if (p2) cv.fill(227, 199, 93, 41, U_PAN);
  icGear(17, 219, U_CY);
  cv.text("Настройки", 33, 219, cv.tw("Настройки", FM) > 92 ? FT_S : FM, U_TXT);
  cv.vl(128, 204, 30, U_LINE);
  icWifi(150, 216, wifiOn || netRun ? U_GRN : U_DIM);              // v1.3.33: Wi-Fi — прямо с главного
  cv.text("Wi-Fi", 170, 219, FM, wifiOn || netRun ? U_GRN : U_TXT);
  cv.vl(226, 204, 30, U_LINE);
  icPower(252, 220, U_ORG);
  cv.text("Выкл", 268, 219, FL, U_ORG);
  zone(0, 198, 128, 42, A_GO, S_SET);
  zone(128, 198, 98, 42, A_GO, S_WIFI);
  zone(226, 198, 94, 42, A_POWER);
  if (menuOpen) powerSheet();
}

// ===================== СВЕТ =====================
struct LZ { const char* name; int key; const char* desc; };
const LZ LZS[6] = {{"Стоп", K_LBR, "сзади, когда стоим / тормоз"}, {"Габарит", K_LTL, "сзади, когда едем"},
                   {"С дальним", K_LTH, "габарит, когда горит дальний"}, {"ДХО", K_LDR, "ленты спереди"},
                   {"Дальний", K_LHI, "2 лампы спереди"}, {"Поворотники", K_LHZ, "все 4 оранжевых"}};
int lzSel = 0;

void carTop(int sel, float drl, float tail, float hi, bool haz) {   // вид сверху, нос справа
  if (hi > 0) { uint32_t bc = mix(U_BG, U_ICE, 0.12f + 0.25f * hi); cv.tri(244, 70, 318, 46, 318, 94, bc); cv.tri(244, 80, 318, 58, 318, 102, bc); }
  for (int i = 0; i < 4; i++) cv.rr(i % 2 ? 183 : 94, i < 2 ? 33 : 106, 28, 11, 3, 0x000000u);
  cv.panel(68, 40, 176, 70, 17, 0x161E2Bu, 0x33445Au);
  cv.rr(164, 50, 32, 50, 6, 0x0B1018u);
  cv.rr(90, 52, 23, 46, 5, 0x0B1018u);
  uint32_t dc = mix(U_OFF, U_ICE, drl > 0 ? 0.3f + 0.7f * drl : 0);
  cv.rr(238, 46, 6, 17, 2, dc); cv.rr(238, 87, 6, 17, 2, dc);
  uint32_t hc = mix(U_OFF, 0xE8F4FFu, hi > 0 ? 0.3f + 0.7f * hi : 0);
  cv.circle(238, 70, 4, hc); cv.circle(238, 80, 4, hc);
  uint32_t tc = mix(0x2A1416u, 0xFF2A3Du, tail > 0 ? 0.25f + 0.75f * tail : 0);
  cv.rr(76, 50, 5, 19, 2, tc); cv.rr(76, 81, 5, 19, 2, tc);
  uint32_t zc = haz ? U_AMB : 0x3A2A10u;
  cv.circle(233, 41, 5, zc); cv.circle(233, 109, 5, zc); cv.circle(74, 41, 5, zc); cv.circle(74, 109, 5, zc);
}

void drawLights() {
  cv.bg();
  hdr("СВЕТ", "тапни по фаре");
  bool on = carOnline();
  const LZ& z = LZS[lzSel];
  // что горит: по машинке, а выбранное — с яркостью ползунка
  float drl = on ? car.rl[0] / 100.0f : 0, tail = on ? car.rl[2] / 100.0f : 0, hi = on ? car.rl[3] / 100.0f : 0;
  bool haz = hazActive() && blinkOn();
  float lv = max(0, getV(z.key)) / 100.0f;
  if (lzSel <= 2) tail = lv;
  if (lzSel == 3) drl = lv;
  if (lzSel == 4) hi = lv;
  if (lzSel == 5) haz = blinkOn() && lv > 0;
  carTop(lzSel, drl, tail, hi, haz);
  for (int i = 0; i < 6; i++) {
    bool L = i < 3, s = i == lzSel;
    int yy = 44 + (i % 3) * 30;
    char b[8]; int v = getV(LZS[i].key); if (v >= 0) snprintf(b, sizeof(b), "%d%%", v); else strcpy(b, "--");
    cv.text(LZS[i].name, L ? 62 : 254, yy, FT_S, s ? U_CY : U_TX2, L ? TD_MR : TD_ML);
    cv.text(b, L ? 62 : 254, yy + 13, FM, s ? U_CY : U_TXT, L ? TD_MR : TD_ML);
    zone(L ? 0 : 248, yy - 8, 70, 28, A_LZONE, i);
  }
  zone(64, 44, 34, 62, A_LZONE, 0);
  zone(222, 40, 26, 24, A_LZONE, 3); zone(222, 86, 26, 24, A_LZONE, 3); zone(222, 64, 26, 22, A_LZONE, 4);
  zone(90, 28, 34, 16, A_LZONE, 5); zone(180, 28, 34, 16, A_LZONE, 5); zone(90, 104, 34, 16, A_LZONE, 5); zone(180, 104, 34, 16, A_LZONE, 5);
  cv.panel(6, 130, 308, 64, 10, U_PAN, U_LINE);
  cv.text(z.name, 16, 144, FM, U_CY);
  cv.text(z.desc, 304, 144, FT_S, U_DIM, TD_MR);
  slRow(160, z.key, "Яркость", 0, 100, 5, 1, "%", 16, 288, 72);
  // низ: ДХО / Аварийка / Дальний / Задержки
  cv.fill(0, 198, 320, 42, U_BG2);
  cv.hl(0, 198, 320, U_LINE);
  const char* N[4] = {"ДХО", "Аварийка", "Дальний", "Задержки"};
  const int T[4] = {0, 1, 3, -1};
  const uint32_t C[4] = {U_GRN, U_AMB, U_BLU, U_CY};
  for (int i = 0; i < 4; i++) {
    bool act = i == 0 ? (car.lt & 1) : i == 1 ? (car.lt & 2) : i == 2 ? (car.lt & 8) : false;
    bool pr = i < 3 ? pressed(A_LT, T[i]) : pressed(A_GO, S_DELAYS);
    if (pr) cv.fill(i * 80, 199, 80, 41, U_PAN);
    if (act) { cv.fill(i * 80 + 14, 199, 52, 3, C[i]); }
    if (i) cv.vl(i * 80, 206, 26, U_LINE);
    cv.text(N[i], i * 80 + 40, 220, FM, act ? C[i] : (i == 3 ? U_CY : U_TXT), TD_MC);
    if (i < 3) zone(i * 80, 198, 80, 42, A_LT, T[i]); else zone(240, 198, 80, 42, A_GO, S_DELAYS);
  }
}

void drawDelays() {
  cv.bg();
  hdr("СВЕТ · ЗАДЕРЖКИ");
  cv.panel(6, 32, 308, 74, 10, U_PAN, U_LINE);
  auto X = [](float t) { return 20 + (int)(t * 23.3f); };
  float on = getV(K_LBN) / 10.0f, off = getV(K_LBO) / 10.0f;
  int yl = 86, yh = 58;
  int x1 = X(2 + on), x2 = X(min(12.0f, 8 + off));
  cv.vl(X(2), 40, 56, U_LINE2); cv.vl(X(8), 40, 56, U_LINE2);
  cv.text("встал", X(2) + 3, 44, FT_S, U_DIM); cv.text("тронулся", X(8) + 3, 44, FT_S, U_DIM);
  cv.wl(20, yl, x1, yl, 1.4f, 0x7A1A22u); cv.wl(x1, yl, x1, yh, 1.4f, 0xFF2A3Du);
  cv.wl(x1, yh, x2, yh, 1.6f, 0xFF2A3Du); cv.wl(x2, yh, x2, yl, 1.4f, 0xFF2A3Du); cv.wl(x2, yl, 300, yl, 1.4f, 0x7A1A22u);
  cv.wl(20, 98, X(2), 98, 1.2f, U_GRN); cv.wl(X(2), 98, X(8), 98, 1.0f, U_LINE2); cv.wl(X(8), 98, 300, 98, 1.2f, U_GRN);
  float ta = (millis() % 6000) / 500.0f;
  cv.vl(X(ta), 50, 52, U_CY);
  cv.text("стоп", 22, 66, FT_S, U_DIM);
  slRow(112, K_LBN, "Стоп ярче через", 0, 50, 1, 10, " с");
  slRow(138, K_LBO, "Стоп тусклее через", 0, 50, 1, 10, " с");
  slRow(164, K_HZM, "Аварийка сама", 0, 15, 1, 1, " мин");
  help(200, "Стоп горит только с ДХО. L1 и обратный курок — сразу.");
  help(216, "Аварийка сама: стоим без касаний N минут (0 — выкл).");
}

// ===================== НАСТРОЙКИ =====================
void tileIcon(int i, int x, int y, uint32_t c) {
  switch (i) {
    case 0: for (int r = 0; r < 3; r++) for (int k = 0; k < 4; k++) if ((r + k) % 2 == 0) cv.fill(x - 10 + k * 5, y - 8 + r * 5, 5, 5, c);
            cv.vl(x - 11, y - 9, 22, c); break;                                         // флаг
    case 1: cv.tri(x - 12, y + 9, x - 2, y - 9, x + 8, y + 9, c); cv.tri(x - 2, y + 9, x + 6, y - 3, x + 13, y + 9, mix(c, U_BG, 0.4f)); break;   // горы
    case 2: cv.ring(x, y, 10, c); cv.ring(x, y, 9, c); cv.circle(x, y, 3, c); cv.wl(x - 9, y, x + 9, y, 1.2f, c); cv.wl(x, y, x, y + 9, 1.2f, c); break;   // руль
    case 3: icPad(x, y, c); break;
    case 4: cv.wl(x - 8, y + 8, x + 4, y - 4, 2.2f, c); cv.ring(x + 6, y - 6, 5, c); cv.ring(x + 6, y - 6, 4, c); break;   // ключ
    case 5: cv.circle(x, y, 5, c); for (int k = 0; k < 8; k++) { float a = k * PI / 4; cv.wl(x + cosf(a) * 8, y + sinf(a) * 8, x + cosf(a) * 11, y + sinf(a) * 11, 1.0f, c); } break;   // солнце
    case 6: cv.circle(x, y - 3, 7, c); cv.fill(x - 4, y + 4, 9, 6, c); cv.hl(x - 4, y + 7, 9, U_PAN); break;   // лампа
    case 7: cv.wl(x - 12, y, x - 5, y, 1.2f, c); cv.wl(x - 5, y, x - 2, y - 8, 1.2f, c); cv.wl(x - 2, y - 8, x + 2, y + 8, 1.2f, c); cv.wl(x + 2, y + 8, x + 5, y, 1.2f, c); cv.wl(x + 5, y, x + 12, y, 1.2f, c); break;   // пульс
  }
}
void drawSettings() {
  cv.bg();
  hdr("НАСТРОЙКИ");
  const char* T[8] = {"Езда", "Режимы", "Руль", "Геймпад", "Калибровка", "Экран", "Свет", "Сервис"};
  const Scr G[8] = {S_DRIVE, S_MODES, S_STEER, S_PAD, S_CALHUB, S_DISP, S_LIGHTS, S_SERVICE};
  char a[8][2][40];
  snprintf(a[0][0], sizeof(a[0][0]), tr("макс %d%%"), getV(K_MAX)); snprintf(a[0][1], sizeof(a[0][0]), tr("разгон %d.%d с"), getV(K_ACC) / 10, getV(K_ACC) % 10);
  strlcpy(a[1][0], "подъём, спуск", sizeof(a[0][0])); strlcpy(a[1][1], "SUPER, авто", sizeof(a[0][0]));
  snprintf(a[2][0], sizeof(a[0][0]), tr("сила %d%%"), getV(K_STR)); snprintf(a[2][1], sizeof(a[0][0]), tr("помощь %d%%"), getV(K_AST));
  if (car.pad == 1 && car.pb >= 0) snprintf(a[3][0], sizeof(a[0][0]), tr("заряд %d%%"), car.pb); else strlcpy(a[3][0], car.pad == 1 ? "подключён" : "нет", sizeof(a[0][0]));
  strlcpy(a[3][1], "кнопки", sizeof(a[0][0]));
  strlcpy(a[4][0], "колёса, руль", sizeof(a[0][0])); strlcpy(a[4][1], "свет", sizeof(a[0][0]));
  snprintf(a[5][0], sizeof(a[0][0]), "Wi-Fi %s", tr(wifiOn ? "вкл" : "выкл"));
  if (ds.sleepMin) snprintf(a[5][1], sizeof(a[0][0]), tr("сон %d мин"), ds.sleepMin); else strlcpy(a[5][1], "без сна", sizeof(a[0][0]));
  strlcpy(a[6][0], "яркость", sizeof(a[0][0])); strlcpy(a[6][1], "задержки", sizeof(a[0][0]));
  strlcpy(a[7][0], "журнал", sizeof(a[0][0])); strlcpy(a[7][1], "обновление", sizeof(a[0][0]));
  for (int i = 0; i < 8; i++) {
    int x = 6 + (i % 4) * 78, y = 32 + (i / 4) * 104;
    bool pr = pressed(A_GO, G[i]);
    cv.panel(x, y, 74, 100, 10, pr ? U_PAN2 : U_PAN, pr ? U_CY : U_LINE);
    tileIcon(i, x + 20, y + 22, U_CY);
    cv.wl(x + 62, y + 10, x + 66, y + 14, 0.8f, U_DIM); cv.wl(x + 66, y + 14, x + 62, y + 18, 0.8f, U_DIM);
    cv.text(T[i], x + 5, y + 52, cv.tw(T[i], FM) > 66 ? FT_S : FM, U_TXT);
    cv.text(a[i][0], x + 5, y + 72, FT_S, U_DIM);
    cv.text(a[i][1], x + 5, y + 86, FT_S, U_DIM);
    zone(x, y, 74, 100, A_GO, G[i]);
  }
}

void drawDrive() {
  cv.bg();
  hdr("ЕЗДА");
  slRow(30, K_MAX, "Макс. скорость", 10, 100, 5, 1, "%");
  slRow(56, K_REV, "Назад", 30, 100, 5, 1, "%");
  slRow(82, K_ACC, "Разгон", 10, 60, 1, 10, " с");
  slRow(108, K_CST, "Остановка", 5, 50, 1, 10, " с");
  slRow(134, K_KCK, "Старт моторов", 0, 40, 1, 1, "%");
  // график: газ до упора, держим, отпустили
  cv.panel(6, 164, 308, 72, 10, U_PAN, U_LINE);
  float mx = max(10, getV(K_MAX)) / 100.0f, acc = max(10, getV(K_ACC)) / 10.0f, cst = max(5, getV(K_CST)) / 10.0f, kk = max(0, getV(K_KCK)) / 100.0f;
  float T = acc + 1.0f + cst;
  int gx = 16, gw = 288, gy = 228, gh = 40;
  auto curve = [&](float t) -> float {
    if (t < acc) { float v = t / acc * mx; return v < 0.003f ? 0 : kk + (1 - kk) * v; }
    if (t < acc + 1) return mx;
    float r = mx * (1 - (t - acc - 1) / cst); return r <= 0 ? 0 : (r < 0.003f ? 0 : kk + (1 - kk) * r);
  };
  int px = gx, py = gy;
  for (int i = 1; i <= 48; i++) {
    float t = T * i / 48; int x = gx + gw * i / 48, y = gy - (int)(gh * curve(t));
    cv.wl(px, py, x, y, 1.3f, U_CY); px = x; py = y;
  }
  float ta = fmodf(millis() / 1000.0f, T + 1.0f); if (ta > T) ta = T;
  cv.circle(gx + (int)(gw * ta / T), gy - (int)(gh * curve(ta)), 4, U_ORG);
  char b[64]; snprintf(b, sizeof(b), tr("газ до упора: %.1f км/ч за %.1f с · стоп за %.1f с"), mx * fullKmh(), acc, cst);
  cv.text(b, 16, 176, FT_S, U_DIM);
}

int mTab = 0;
void drawModes() {
  cv.bg();
  hdr("РЕЖИМЫ");
  const char* N[4] = {"Подъём", "Спуск", "SUPER", "Авто"};
  const uint32_t C[4] = {U_YEL, U_GRN, U_PNK, U_CY};
  for (int i = 0; i < 4; i++) {
    int x = 6 + i * 78; bool a = i == mTab;
    cv.panel(x, 30, 74, 26, 8, a ? mix(U_PAN, C[i], 0.15f) : U_PAN, a ? C[i] : U_LINE);
    cv.text(N[i], x + 37, 43, FM, a ? C[i] : U_TX2, TD_MC);
    zone(x, 28, 74, 30, A_MTAB, i);
  }
  int y = 74;
  switch (mTab) {
    case 0:
      help(66, "↑ на геймпаде. Больше силы в горку, мягкий разгон.");
      slRow(y, K_CLP, "Мощность", 30, 100, 5, 1, "%"); slRow(y + 23, K_CLA, "Разгон", 10, 100, 5, 10, " с");
      slRow(y + 46, K_CLT, "Сам выкл через", 10, 250, 10, 1, " с");
      slRow(y + 69, K_HHC, "Держать на месте", 0, 50, 5, 1, "%"); slRow(y + 92, K_HHT, "Держать до", 5, 120, 5, 1, " с");
      togRow(y + 115, K_CLH, "Мигать аварийкой");
      help(y + 150, "Держать: отпустил газ — стоит. Ползёт — прибавь.");
      break;
    case 1:
      help(66, "↓ на геймпаде. Медленно вниз, отпустил газ — тормозит.");
      slRow(y, K_DSP, "Скорость", 20, 100, 5, 1, "%"); slRow(y + 23, K_DSA, "Разгон", 10, 120, 5, 10, " с");
      slRow(y + 46, K_DSS, "Остановка", 5, 30, 1, 10, " с"); slRow(y + 69, K_DSB, "Назад разгон", 5, 40, 5, 10, " с");
      slRow(y + 92, K_DST, "Сам выкл через", 10, 250, 10, 1, " с"); slRow(y + 115, K_HHD, "Держать на месте", 0, 50, 5, 1, "%");
      togRow(y + 138, K_DSH, "Мигать аварийкой");
      break;
    case 2:
      help(66, "Держи ↑ 5 секунд. Полная сила, руль сразу на полную.");
      slRow(y, K_SUP, "Мощность", 50, 100, 5, 1, "%"); slRow(y + 26, K_SUA, "Разгон", 10, 60, 5, 10, " с");
      slRow(y + 52, K_SUS, "Помощь в повороте", 0, 50, 5, 1, "%");
      help(y + 90, "Только для папы! Выключается тем же ↑ 5 с или СТОПом.");
      break;
    case 3:
      help(66, "△ на геймпаде. Едет сам, курок — только вперёд или назад.");
      slRow(y, K_CRU, "Скорость", 10, 60, 5, 1, "%"); slRow(y + 26, K_AUT, "Сам выкл через", 0, 15, 1, 1, " мин");
      break;
  }
}

int sTab = 1;   // v1.3.41: вкладка руля: 0 общие, 1 обычный, 2 подъём, 3 спуск, 4 SUPER, 5 авто
void drawSteer() {
  cv.bg();
  hdr("РУЛЬ");
  const char* N[6] = {"Общие", "Обычный", "Подъём", "Спуск", "SUPER", "Авто"};
  const uint32_t C[6] = {U_TX2, U_CY, U_YEL, U_GRN, U_PNK, U_CY};
  for (int i = 0; i < 6; i++) {
    int x = 4 + i * 52; bool on = i == sTab;
    cv.panel(x, 30, 50, 26, 8, on ? mix(U_PAN, C[i], 0.15f) : U_PAN, on ? C[i] : U_LINE);
    cv.text(N[i], x + 25, 43, FT_S, on ? C[i] : U_TX2, TD_MC);
    zone(x, 28, 50, 30, A_STAB, i);
  }
  int y = 66;
  if (sTab == 0) {
    slRow(y, K_SST, "Сила на месте", 30, 100, 5, 1, "%");
    slRow(y + 26, K_SMN, "Малый наклон", 0, 80, 5, 1, "%");
    slRow(y + 52, K_SDZ, "Мёртвая зона", 5, 30, 1, 1, "%");
    slRow(y + 78, K_SHT, "Защита через", 10, 60, 1, 10, " с");
    slRow(y + 104, K_SHP, "Сила в упоре", 20, 80, 5, 1, "%");
    help(y + 138, "На месте: машина стоит, руль тяжелее.");
    help(y + 152, "Малый наклон: сила, когда стик чуть-чуть.");
  } else {
    static const uint8_t KS[5][3] = {{K_STR, K_SRK, K_AST}, {K_C_ST, K_C_RK, K_C_AS}, {K_D_ST, K_D_RK, K_D_AS},
                                     {K_U_ST, K_U_RK, K_SUS}, {K_A_ST, K_A_RK, K_A_AS}};
    const uint8_t* k = KS[sTab - 1];
    slRow(y, k[0], "Сила", 30, 100, 5, 1, "%");
    slRow(y + 26, k[1], "Резкость", 0, 10, 1, 1, "/10");
    slRow(y + 52, k[2], "Помощь в повороте", 0, 50, 5, 1, "%");
    help(y + 90, "Резкость: 0 — плавно (1 с), 10 — сразу.");
    help(y + 104, "Помощь: внутреннее колесо слабее.");
    if (sTab == 4) help(y + 118, "В SUPER руль на полную при любом наклоне.");
  }
}

void drawPad() {
  cv.bg();
  hdr("ГЕЙМПАД");
  bool c = car.pad == 1;
  cv.panel(6, 32, 150, 52, 10, U_PAN, U_LINE);
  icPad(28, 52, c ? U_ICE : U_DIM);
  cv.text(c ? "подключён" : car.pad == 2 ? "жду новый" : "не подключён", 46, 48, FM, c ? U_GRN : U_AMB);
  char b[24];
  if (c && car.pb >= 0) snprintf(b, sizeof(b), tr("заряд %d%%"), car.pb); else strcpy(b, "заряд --");
  cv.text(b, 46, 68, FT_S, U_DIM);
  int pb = padBars();
  for (int i = 0; i < 5; i++) cv.rr(110 + i * 8, 76 - 5 - i * 2, 6, 5 + i * 2, 1, i < pb ? U_CY : U_LINE);
  holdBtn(162, 32, 152, 52, "Привязать новый", A_PAIR, U_CY);
  const char* L[10] = {"Options — СТОП / СТАРТ", "✕ — отпустить тормоз", "↑ — подъём · 5 с — SUPER", "↓ — спуск",
                       "△ — автопилот", "→ — ДХО", "← — аварийка · 1 с — выкл", "R1 — моргнуть дальним",
                       "L1 — резкий тормоз", "L2 — тормоз / назад"};
  for (int i = 0; i < 10; i++) cv.text(L[i], i < 5 ? 8 : 160, 100 + (i % 5) * 22, FT_S, i % 2 ? U_TX2 : U_TXT);
  togRow(210, K_CTL, "Управлять с телефона, без геймпада");
}

void drawDisp() {
  cv.bg();
  hdr("ЭКРАН, ЗВУК, WI-FI");
  btn(8, 31, 304, 38, "Wi-Fi и обновления", A_GO, S_WIFI, U_CY, true, FM);
  slRow(76, DK_BRIGHT, "Яркость", 0, 3, 1, 1, "");
  slRow(100, DK_SCROFF, "Экран гаснет", 0, 4, 1, 1, "");
  slRow(124, DK_SLEEP, "Сон машинки", 0, 60, 5, 1, " мин");
  slRow(148, DK_VOL, "Громкость", 0, 3, 1, 1, "");
  togRow(172, DK_CLICK, "Щелчки");
  slRow(196, DK_KMH, "100% газа =", 10, 200, 5, 10, " км/ч");
  btn(8, 219, 73, 21, "Имя", A_KBNAME, 0, U_CY, true, FT_S);
  btn(85, 219, 73, 21, "Язык", A_GO, S_LANG, U_CY, true, FT_S);
  btn(162, 219, 73, 21, "Заставка", A_GO, S_INTRO, 0, false, FT_S);
  btn(239, 219, 73, 21, "Касания", A_TCAL, 0, 0, false, FT_S);
}
// v1.3.29: язык экрана и сайта
const char* const LANG_NAME[4] = {"Русский", "Українська", "English", "Español"};
void flag(int l, int x, int y, int w, int h);
void drawLang() {
  cv.bg();
  hdr(ds.lang > 3 ? "Language" : "Язык");
  for (int i = 0; i < 4; i++) {
    int x = 8 + (i % 2) * 154, y = 40 + (i / 2) * 88; bool pr = pressed(A_LANG, i);
    cv.panel(x, y, 150, 82, 10, pr ? U_LINE2 : U_PAN, ds.lang == i ? U_CY : U_LINE2);
    flag(i, x + 39, y + 8, 72, 46);
    cv.raw(LANG_NAME[i], x + 75, y + 69, FM, U_TXT, TD_MC);
    zone(x, y, 150, 82, A_LANG, i);
  }
  cv.text("Язык · Мова · Language · Idioma", 160, 222, FT_S, U_DIM, TD_MC);
}
const char* homeStr() { const char* H[5] = {"ещё не проверен", "работает ✓", "пароль не подошёл", "сеть не найдена", "не подключился"}; return homeTestAt || (netRun && netJob == 2) ? "проверяю…" : H[min<int>(homeSt, 4)]; }
uint32_t homeCol() { return homeTestAt || (netRun && netJob == 2) || !homeSt ? U_AMB : homeSt == 1 ? U_GRN : U_RED; }
// v1.3.28: раздача и обновления
void drawWifi() {
  cv.bg();
  hdr("WI-FI И ОБНОВЛЕНИЯ");
  char b[96], w[24];
  if (netRun) strlcpy(b, "Wi-Fi BabyCar · после проверки", sizeof(b));
  else { wifiLeft(w, sizeof(w)); snprintf(b, sizeof(b), wifiOn ? "Wi-Fi BabyCar · %s" : tr("Wi-Fi BabyCar сейчас"), w); }
  togRow(27, DK_WIFI, b);
  togRow(51, DK_APAUTO, "Включать сам при запуске");
  slRow(75, DK_WIFIOFF, "Сколько раздавать", 5, 60, 5, 1, " мин", 8, 304, 150);
  cv.hl(8, 102, 304, U_LINE);
  togRow(104, DK_UPAUTO, "Искать обновления при запуске");
  slRow(128, DK_NIGHT, "И ночью, тихо", 0, 24, 1, 1, "", 8, 304, 150);
  if (homeSsid[0]) {
    snprintf(b, sizeof(b), tr("Дом: %s"), homeSsid); cv.text(b, 8, 165, FT_S, U_TX2);
    cv.text(homeStr(), 228, 165, FT_S, homeCol(), TD_MR);
  } else cv.text("Домашний Wi-Fi не выбран", 8, 165, FT_S, U_AMB);
  btn(236, 156, 76, 19, homeSsid[0] ? "Изменить" : "Выбрать", A_NETS, 0, U_CY, true, FT_S);
  snprintf(b, sizeof(b), tr("Сеть машинки: %s · %s"), apName, apPass);
  cv.text(b, 8, 186, FT_S, U_TX2);
  btn(236, 177, 76, 19, "Изменить", A_KBAP, 0, U_CY, true, FT_S);
  if (netRun && netPct >= 0) { snprintf(b, sizeof(b), tr("Качаю · %d%%"), (int)netPct); btn(8, 201, 148, 36, b, A_NETCHK, 0, U_CY, true); }
  else btn(8, 201, 148, 36, netRun || netPend ? "Проверяю…" : "Проверить", A_NETCHK, 0, U_CY, netRun || netPend);
  bool nw = carNewer() || dispNewer();
  btn(164, 201, 148, 36, nw ? "Установить" : "Обновление", nw ? A_UPALL : A_GO, nw ? 0 : S_UPDATE, U_GRN, nw);
}
// v1.3.26: выбор заставки — тап выбирает и сразу показывает (машинка стоит — и светом тоже)
void drawIntroPick() {
  cv.bg();
  hdr("ЗАСТАВКА ПРИ ЗАПУСКЕ");
  for (int i = 0; i < INTRO_N; i++) btn(8 + (i % 2) * 154, 36 + (i / 2) * 56, 150, 48, INTRO_NAME[i], A_INTRO, i, U_CY, ds.intro == i, FM);
  cv.text("Тапни — выберу и покажу", 160, 214, FM, U_TX2, TD_MC);
  cv.text(carOnline() && car.e ? "свет на машинке тоже заиграет" : "свет на машинке — только когда она в СТОПе", 160, 230, FT_S, U_DIM, TD_MC);
}

// ---------- сервис: журнал машинки ----------
char logLines[8][72]; int logN = 0; uint32_t logAt = 0;
RTC_DATA_ATTR char logCache[3600] = "";   // v1.3.12: последний журнал машинки (переживает сон дисплея)
bool logCached = false;                    // показан сохранённый, а не свежий
void logStore(const String& b) { if (b.length() > 2 && b.length() < sizeof(logCache)) strlcpy(logCache, b.c_str(), sizeof(logCache)); }
void sdLogCar(const String& j);
bool logRefresh() {
  int code; String body;
  if (!carOnline() || !linkCall("/log", code, body, 600) || code != 200) return false;
  logStore(body); sdLogCar(body); return true;
}
void loadLog() {
  int code; String body;
  logN = 0;
  logCached = false;
  if (carOnline() && linkCall("/log", code, body, 600) && code == 200) logStore(body);
  else if (logCache[0]) { body = logCache; logCached = true; }
  else return;
  int p = body.indexOf("\"ev\":[");
  while (p >= 0 && logN < 8) {
    int q = body.indexOf('"', p + 6); if (q < 0) break;
    int e = body.indexOf('"', q + 1); if (e < 0) break;
    int c1 = body.indexOf(',', e + 1);   // thr
    int vEnd = body.indexOf(']', e);
    String name = body.substring(q + 1, e);
    // v10 — предпоследнее число в записи
    String rec = body.substring(e + 1, vEnd);
    int last = rec.lastIndexOf(','), prev = rec.lastIndexOf(',', last - 1);
    int v10 = rec.substring(prev + 1, last).toInt();
    snprintf(logLines[logN++], sizeof(logLines[0]), tr("%s · %d.%d В"), tr(name.c_str()), v10 / 10, v10 % 10);
    (void)c1;
    p = vEnd;
  }
  logAt = millis();
}
void drawService() {
  cv.bg();
  hdr("СЕРВИС");
  char b[48];
  const char* K[5] = {"Машинка", "Дисплей", "Работает", "АКБ", "Сбоев"};
  char V[5][24];
  strlcpy(V[0], car.ver, 24); strlcpy(V[1], DVERSION, 24);
  snprintf(V[2], 24, tr("%lu мин"), (unsigned long)(car.up / 60));
  snprintf(V[3], 24, tr("%.2f В"), shownV());
  snprintf(V[4], 24, "%d", car.bad);
  for (int i = 0; i < 5; i++) { cv.text(K[i], 10, 42 + i * 22, FT_S, U_DIM); cv.text(V[i], 150, 42 + i * 22, FM, U_TXT, TD_MR); }
  cv.panel(160, 32, 154, 156, 10, U_PAN, U_LINE);
  cv.text(logCached ? "ЖУРНАЛ (сохранён)" : "ЖУРНАЛ", 170, 44, FT_S, U_CY);
  if (!logN) cv.text(carOnline() ? "пусто" : "нет связи", 170, 64, FT_S, U_DIM);
  for (int i = 0; i < logN; i++) cv.text(logLines[i], 170, 62 + i * 16, FT_S, i == 0 ? U_TXT : U_TX2);
  btn(8, 196, 98, 38, "Обновление", A_GO, S_UPDATE);
  btn(111, 196, 98, 38, "О проекте", A_GO, S_ABOUT);
  holdBtn(214, 196, 98, 38, "Очистить журнал", A_LOGCLR, U_ORG);
  (void)b;
}

// ===================== КАЛИБРОВКИ =====================
void drawCalHub() {
  cv.bg();
  hdr("КАЛИБРОВКА");
  bool p1 = pressed(A_GO, S_WCAL), p2 = pressed(A_GO, S_LCAL);
  cv.panel(6, 34, 150, 118, 12, p1 ? U_PAN2 : U_PAN, p1 ? U_CY : U_LINE);
  cv.panel(52, 46, 30, 60, 9, 0x141C28u, U_CY);
  for (int i = 0; i < 4; i++) cv.rr(i % 2 ? 84 : 42, i < 2 ? 52 : 86, 8, 16, 2, U_CY);
  cv.text("Колёса и руль", 14, 122, FM, U_TXT);
  cv.text("6 проводов по очереди", 14, 140, FT_S, U_DIM);
  zone(6, 34, 150, 118, A_GO, S_WCAL);
  cv.panel(164, 34, 150, 118, 12, p2 ? U_PAN2 : U_PAN, p2 ? U_CY : U_LINE);
  cv.circle(239, 70, 16, mix(U_PAN, U_YEL, blinkOn() ? 0.9f : 0.3f));
  cv.fill(231, 88, 17, 10, U_TX2);
  cv.text("Свет", 172, 122, FM, U_TXT);
  cv.text("4 выхода, что мигает", 172, 140, FT_S, U_DIM);
  zone(164, 34, 150, 118, A_GO, S_LCAL);
  cv.panel(6, 160, 308, 74, 10, mix(U_PAN, U_AMB, 0.08f), mix(U_LINE, U_AMB, 0.5f));
  cv.text("Подними машинку: колёса не должны", 16, 176, FM, U_AMB);
  cv.text("касаться пола. Машинка встанет в СТОП.", 16, 196, FM, U_AMB);
  cv.text("Провода можно перепутать как угодно — запомнит.", 16, 218, FT_S, U_DIM);
}

const char* WIRES[6] = {"D26", "D25", "D33", "D32", "D14", "D27"};
const char* WANS[7] = {"руль вправо", "руль влево", "левое вперёд", "левое назад", "правое вперёд", "правое назад", "ничего"};
int wcStep = 0, wcPick = -1; int8_t wcAns[6]; uint32_t wcSpinAt = 0;
void wcSpin() { char b[20]; snprintf(b, sizeof(b), "/mspin?k=%d", wcStep); linkReq(0, b); wcSpinAt = millis(); wcPick = -1; }
void wcNext(int ans) { wcAns[wcStep] = ans; wcStep++; wcPick = -1; if (wcStep < 6) wcSpin(); }

// Режимы экрана калибровки: 0 — что записано (тапнул колесо/руль → проверить, поменять, сохранить),
// 1 — предупреждение перед первой калибровкой, 2 — мастер по 6 проводам.
int wcMode = 0, wcSel = -1;
int8_t wcMap[6] = {0, 1, 2, 3, 4, 5};   // роль → провод: левое вперёд/назад, правое вперёд/назад, руль вправо/влево
bool wcChanged = false;
const char* WPART[3] = {"Левое колесо", "Правое колесо", "Руль"};
const int AOR[6] = {2, 3, 4, 5, 0, 1};  // роль → ответ для /msave

void wcLoad() {   // что сейчас записано в машинке; калибровки не было — предупреждение и мастер
  int code; String body;
  bool cal = false, got = false;
  if (linkCall("/mstate", code, body, 900) && code == 200) {
    int q = body.indexOf("\"w\":[");
    if (q >= 0) {
      q += 5; got = true;
      for (int i = 0; i < 6; i++) { wcMap[i] = body.substring(q).toInt(); q = body.indexOf(',', q) + 1; if (q <= 0 && i < 5) { got = false; break; } }
    }
    cal = body.indexOf("\"c\":1") >= 0;
  }
  if (!got) for (int i = 0; i < 6; i++) { int v = car.cfg[K_W0 + i]; wcMap[i] = v >= 0 && v < 6 ? v : i; }
  bool ident = true;
  for (int i = 0; i < 6; i++) if (wcMap[i] != i) ident = false;
  if (body.indexOf("\"c\":") < 0) cal = !ident;          // старая прошивка машинки без признака
  wcChanged = false; wcSel = -1;
  wcMode = cal ? 0 : 1;
}
void callToast(const char* path);
void wheel(int x, int y, int w, int h, int st);
void wcTest(int role) { char b[24]; snprintf(b, sizeof(b), "/mspin?r=1&k=%d", wcMap[role]); linkReq(0, b); wcSpinAt = millis(); }
void wcSaveMap() {
  int a[6] = {6, 6, 6, 6, 6, 6};
  for (int r = 0; r < 6; r++) if (wcMap[r] >= 0 && wcMap[r] < 6) a[wcMap[r]] = AOR[r];
  char b[48]; snprintf(b, sizeof(b), "/msave?a=%d,%d,%d,%d,%d,%d", a[0], a[1], a[2], a[3], a[4], a[5]);
  callToast(b);
  wcChanged = false;
}

void drawWcalView() {
  cv.bg();
  hdr("КОЛЁСА И РУЛЬ", wcChanged ? "не сохранено" : "записано");
  cv.text("ПЕРЕД", 65, 46, FT_S, U_DIM, TD_MC);
  cv.panel(34, 56, 62, 156, 20, 0x141C28u, U_LINE2);
  wheel(14, 70, 18, 40, wcSel == 2); wheel(98, 70, 18, 40, wcSel == 2);
  wheel(14, 158, 18, 40, wcSel == 0); wheel(98, 158, 18, 40, wcSel == 1);
  cv.text("руль", 65, 90, FT_S, wcSel == 2 ? U_CY : U_DIM, TD_MC);
  cv.text("Л", 23, 206, FT_S, U_DIM, TD_MC); cv.text("П", 107, 206, FT_S, U_DIM, TD_MC);
  zone(4, 152, 44, 56, A_WSEL, 0); zone(84, 152, 44, 56, A_WSEL, 1); zone(4, 60, 124, 60, A_WSEL, 2);
  bool spin = millis() - wcSpinAt < 1600;
  char b[48];
  if (wcSel < 0) {
    cv.text("Тапни колесо", 134, 50, FL, U_TXT);
    cv.text("или руль на схеме", 134, 72, FM, U_TX2);
    for (int i = 0; i < 3; i++) {
      bool st = i == 2;
      snprintf(b, sizeof(b), "%s: %s %s · %s %s", tr(i == 0 ? "Левое" : i == 1 ? "Правое" : "Руль"),
               tr(st ? "вправо" : "вперёд"), WIRES[wcMap[2 * i]], tr(st ? "влево" : "назад"), WIRES[wcMap[2 * i + 1]]);
      cv.text(b, 134, 102 + i * 20, FT_S, U_DIM);
    }
  } else {
    bool st = wcSel == 2;
    cv.text(WPART[wcSel], 134, 50, FL, U_TXT);
    snprintf(b, sizeof(b), "%s %s · %s %s", tr(st ? "вправо" : "вперёд"), WIRES[wcMap[2 * wcSel]], tr(st ? "влево" : "назад"), WIRES[wcMap[2 * wcSel + 1]]);
    cv.text(b, 134, 70, FT_S, spin ? U_AMB : U_DIM);
    btn(134, 82, 178, 36, spin ? "Крутится…" : "▶ Проверить", A_WTEST, 0, U_CY, spin, FM);
    cv.text(st ? "Куда повернул руль?" : "Куда поехало колесо?", 134, 128, FM, U_TXT);
    btn(134, 140, 86, 34, st ? "Вправо" : "Вперёд", A_WANS, 0, U_GRN, false, FM);
    btn(226, 140, 86, 34, st ? "Влево" : "Назад", A_WANS, 1, U_ORG, false, FM);
  }
  btn(134, 182, 86, 30, "Заново всё", A_WREDO, 0, U_DIM, false, FT_S);
  if (wcChanged) holdBtn(226, 178, 86, 36, "Сохранить", A_WSAVE2, U_GRN);
  else cv.text("сохранено", 269, 197, FT_S, U_GRN, TD_MC);
}

void drawWcalWarn() {
  cv.bg();
  hdr("КОЛЁСА И РУЛЬ");
  cv.panel(6, 34, 308, 112, 10, mix(U_PAN, U_AMB, 0.08f), mix(U_LINE, U_AMB, 0.5f));
  cv.text("Подними машинку!", 18, 52, FL, U_AMB);
  cv.text("Колёса не должны касаться пола.", 18, 78, FM, U_TXT);
  cv.text("Каждый из 6 проводов покрутится 1.5 с,", 18, 100, FT_S, U_TX2);
  cv.text("тапнешь на схеме, что крутилось и куда.", 18, 118, FT_S, U_TX2);
  cv.text("Машинка встанет в СТОП.", 18, 136, FT_S, U_DIM);
  btn(8, 160, 146, 50, "Назад", A_BACK);
  btn(162, 160, 150, 50, "Начать", A_WSTART, 0, U_GRN, true, FL);
}

void wheel(int x, int y, int w, int h, int st) {   // st 0 обычное, 1 выбрано
  cv.panel(x, y, w, h, 4, st ? mix(U_PAN, U_CY, 0.5f) : U_PAN2, st ? U_CY : U_LINE2);
  for (int i = 1; i < 5; i++) cv.hl(x + 3, y + i * h / 5, w - 6, st ? U_ICE : U_LINE);
}
void drawWcal() {
  if (wcMode == 0) { drawWcalView(); return; }
  if (wcMode == 1) { drawWcalWarn(); return; }
  cv.bg();
  char ex[24];
  if (wcStep < 6) snprintf(ex, sizeof(ex), tr("провод %d из 6"), wcStep + 1); else strcpy(ex, "готово");
  hdr("КОЛЁСА И РУЛЬ", ex);
  for (int i = 0; i < 6; i++) cv.rr(8 + i * 51, 31, 47, 4, 2, i < wcStep ? U_GRN : i == wcStep ? U_CY : U_LINE);
  // схема, нос вверху
  cv.text("ПЕРЕД", 65, 46, FT_S, U_DIM, TD_MC);
  cv.panel(34, 56, 62, 156, 20, 0x141C28u, U_LINE2);
  bool S = wcPick == 2;
  wheel(14, 70, 18, 40, S); wheel(98, 70, 18, 40, S);
  wheel(14, 158, 18, 40, wcPick == 0); wheel(98, 158, 18, 40, wcPick == 1);
  cv.text("руль", 65, 90, FT_S, U_DIM, TD_MC);
  cv.text("Л", 23, 206, FT_S, U_DIM, TD_MC); cv.text("П", 107, 206, FT_S, U_DIM, TD_MC);
  if (wcStep < 6) {
    zone(4, 152, 44, 56, A_WPICK, 0); zone(84, 152, 44, 56, A_WPICK, 1); zone(4, 60, 124, 60, A_WPICK, 2);
    bool spin = millis() - wcSpinAt < 1600;
    char b[40]; snprintf(b, sizeof(b), "%s %s", WIRES[wcStep], tr(spin ? "крутится…" : "— крутился 1.5 с"));
    cv.circle(140, 48, 4, spin ? (blinkOn() ? U_AMB : U_ORG) : U_DIM);
    cv.text(b, 150, 48, FM, spin ? U_AMB : U_TX2);
    const char* q = wcPick < 0 ? "Что крутилось?" : wcPick == 2 ? "Руль — куда?" : wcPick == 0 ? "Левое — куда?" : "Правое — куда?";
    cv.text(q, 134, 74, FL, U_TXT);
    if (wcPick < 0) cv.text("тапни колесо на схеме", 134, 96, FT_S, U_DIM);
    else {
      bool st = wcPick == 2;
      btn(134, 90, 86, 44, st ? "Влево" : "Вперёд", A_WDIR, 0, U_CY, true, FL);
      btn(226, 90, 86, 44, st ? "Вправо" : "Назад", A_WDIR, 1, U_CY, true, FL);
    }
    btn(134, 144, 178, 30, "Ничего не крутилось", A_WNONE, 0, U_DIM);
    btn(134, 182, 86, 30, "Ещё раз", A_WAGAIN);
    btn(226, 182, 86, 30, "‹ Назад", A_WPREV);
  } else {
    for (int i = 0; i < 6; i++) {
      char b[40]; snprintf(b, sizeof(b), "%s → %s", WIRES[i], WANS[wcAns[i] < 0 ? 6 : wcAns[i]]);
      cv.text(b, 134, 46 + i * 22, FM, wcAns[i] >= 0 && wcAns[i] < 6 ? U_GRN : U_DIM);
    }
    btn(134, 182, 70, 24, "Заново", A_WPREV, 1, 0, false, FT_S);
    holdBtn(210, 176, 102, 36, "Сохранить", A_WSAVE, U_GRN);
    float t = millis() / 300.0f;
    for (int i = 0; i < 4; i++) cv.hl(16, 160 + ((int)(t * 4) + i * 10) % 40, 14, U_GRN);
  }
}

const char* LPINS[4] = {"D23", "D19", "D21", "D22"};
const char* LANS[5] = {"ДХО спереди", "Поворотники", "Габарит сзади", "Дальний", "Ничего"};
int lcStep = 0; int8_t lcRes[4]; uint32_t lcAt = 0;
void lcBlink() { char b[20]; snprintf(b, sizeof(b), "/lblink?k=%d", lcStep); linkReq(0, b); lcAt = millis(); }
void drawLcal() {
  cv.bg();
  char ex[24];
  if (lcStep < 4) snprintf(ex, sizeof(ex), tr("выход %d из 4"), lcStep + 1); else strcpy(ex, "готово");
  hdr("КАЛИБРОВКА СВЕТА", ex);
  for (int i = 0; i < 4; i++) cv.rr(8 + i * 77, 31, 73, 4, 2, i < lcStep ? U_GRN : i == lcStep ? U_CY : U_LINE);
  if (lcStep < 4) {
    bool bl = millis() - lcAt < 4000;
    char b[48]; snprintf(b, sizeof(b), tr("Мигает выход %d (%s)"), lcStep + 1, LPINS[lcStep]);
    cv.circle(18, 52, 6, bl && blinkOn() ? U_YEL : U_OFF);
    cv.text(b, 32, 52, FL, U_TXT);
    cv.text("Что мигает на машинке?", 32, 72, FT_S, U_DIM);
    for (int i = 0; i < 6; i++) {
      int x = 8 + (i % 2) * 156, y = 86 + (i / 2) * 50;
      if (i < 5) btn(x, y, 148, 42, LANS[i], A_LANS, i, i < 4 ? U_CY : U_DIM, i < 4);
      else btn(x, y, 148, 42, "Мигнуть ещё", A_LAGAIN);
    }
  } else {
    for (int i = 0; i < 4; i++) {
      char b[48]; snprintf(b, sizeof(b), tr("Выход %d (%s) → %s"), i + 1, LPINS[i], tr(LANS[lcRes[i] < 0 ? 4 : lcRes[i]]));
      cv.text(b, 12, 52 + i * 24, FM, lcRes[i] >= 0 && lcRes[i] < 4 ? U_GRN : U_DIM);
    }
    btn(8, 186, 100, 40, "Заново", A_LAGAIN, 1);
    holdBtn(116, 186, 196, 40, "Сохранить", A_LSAVE, U_GRN);
  }
}

// ===================== ОБНОВЛЕНИЕ (SD-карта) =====================
int updTarget = 0;                 // 0 — машинка, 1 — экран
enum UpState { UP_IDLE, UP_RUN, UP_OK, UP_FAIL };
UpState upState = UP_IDLE;
char upMsg[160] = "";
char sdInfo[64] = "";
bool sdFile = false;
uint32_t sdSize = 0;
SPIClass sdSPI(VSPI);
bool sdReady = false;
const char* updFile() { return updTarget == 0 ? "/babycar.bin" : "/display.bin"; }
// v1.3.12: прошивку машинки можно закинуть с телефона, когда машинки нет на связи, — лежит на карте,
// при включении машинки дисплей предлагает обновить. Новый файл заменяет старый.
char sdDispVer[16] = "";           // v1.3.27: версия прошивки дисплея на карте (скачана из интернета)
char sdCarVer[16] = "";            // версия прошивки машинки на карте ("" — нет)
bool sdVerRead = false;            // уже читали /babycar.ver после пробуждения
bool updSkip = false;              // «не сейчас» — до следующего пробуждения
bool sdOpen() {
  if (netRun) return false;        // картой занята загрузка из интернета
  if (!sdReady) { sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS); sdReady = SD.begin(SD_CS, sdSPI, 10000000); }
  return sdReady;
}
void sdClose() { if (!netRun && sdReady && scr != S_UPDATE && upState != UP_RUN) { SD.end(); sdReady = false; } }
// версия машинки внутри файла: строка "v1.2.N" с нулём на конце (VERSION прошивки с дисплеем)
bool scanCarVer(const char* path, char* out, size_t n) {
  File f = SD.open(path);
  if (!f) return false;
  static uint8_t b[4096 + 16];
  size_t keep = 0; bool found = false;
  while (!found && f.available()) {
    size_t tot = keep + f.read(b + keep, 4096);
    for (size_t i = 0; i + 6 < tot && !found; i++) {
      if (b[i] != 'v' || b[i + 1] != '1' || b[i + 2] != '.' || b[i + 3] != '2' || b[i + 4] != '.' || !isdigit(b[i + 5])) continue;
      size_t j = i + 5;
      while (j < tot && isdigit(b[j]) && j - i < 10) j++;
      if (j < tot && b[j] == 0) { size_t L = min(j - i, n - 1); memcpy(out, b + i, L); out[L] = 0; found = true; }
    }
    keep = min(tot, (size_t)16); memmove(b, b + tot - keep, keep);
  }
  f.close();
  return found;
}
void sdReadVer() {
  if (netRun) return;
  sdCarVer[0] = sdDispVer[0] = 0; sdVerRead = true;
  if (!sdOpen()) return;
  File f = SD.open("/babycar.ver");
  if (f) { String v = f.readStringUntil('\n'); v.trim(); strlcpy(sdCarVer, v.c_str(), sizeof(sdCarVer)); f.close(); }
  if (!SD.exists("/babycar.bin")) sdCarVer[0] = 0;
  f = SD.open("/display.ver");
  if (f) { String v = f.readStringUntil('\n'); v.trim(); strlcpy(sdDispVer, v.c_str(), sizeof(sdDispVer)); f.close(); }
  if (!SD.exists("/display.bin")) sdDispVer[0] = 0;
  sdClose();
}
const char* carVerKnown() { return (car.ver[0] && car.ver[0] != '?') ? car.ver : ""; }
// "v1.2.23" новее "v1.2.22"?
long verNum(const char* v) { int a = 0, b = 0, c = 0; if (*v == 'v') v++; sscanf(v, "%d.%d.%d", &a, &b, &c); return a * 1000000L + b * 1000L + c; }
bool sdNewer() { return sdCarVer[0] && car.ver[0] && verNum(sdCarVer) > verNum(car.ver); }
bool dispOnSd() { return sdDispVer[0] && verNum(sdDispVer) > verNum(DVERSION); }
bool carOnSd() { return carVerKnown()[0] && sdNewer(); }
bool dispOnNet() { return !dispOnSd() && onDisp[0] && verNum(onDisp) > verNum(DVERSION); }                        // v1.3.31: карты нет, новое — в интернете
bool carOnNet() { return !carOnSd() && onCar[0] && carVerKnown()[0] && verNum(onCar) > verNum(car.ver); }
bool dispNewer() { return dispOnSd() || dispOnNet(); }
bool carNewer() { return carOnSd() || carOnNet(); }
const char* carNewVer() { return carOnSd() ? sdCarVer : onCar; }
const char* dispNewVer() { return dispOnSd() ? sdDispVer : onDisp; }
bool updOffer() { return carOnline() && (carNewer() || dispNewer()) && !updSkip && !netRun; }
bool updAsk() { return updOffer() && car.e && car.thr == 0 && !car.upd; }      // окно «Обновить?» — только в СТОПе
bool updChain = false;             // «Обновить» в окне: после машинки — дисплей
// v1.3.32: машинка была заглушена — разбудить, обновить и заглушить обратно; была включена — просто перезапустится сама
bool updSlept = false, webWoke = false;    // будили мы с экрана / страница обновления в телефоне
void updRestart(uint32_t ms) {             // дисплей перезапускается с новой прошивкой: после запуска не забыть заглушить
  if (updSlept || webWoke) { prefs.begin("disp", false); prefs.putUChar("upoff", 1); prefs.end(); }
  delay(ms); ESP.restart();
}
void checkSd() {
  sdFile = false; sdSize = 0;
  if (!sdOpen()) { strlcpy(sdInfo, netRun ? "качаю из интернета…" : "нет карты памяти", sizeof(sdInfo)); return; }
  File f = SD.open(updFile());
  if (!f) { snprintf(sdInfo, sizeof(sdInfo), tr("на карте нет %s"), updFile() + 1); return; }
  sdSize = f.size(); f.close();
  sdFile = sdSize > 100000;
  if (updTarget == 0 && sdCarVer[0]) snprintf(sdInfo, sizeof(sdInfo), tr("На карте: %s%s"), sdCarVer, sdNewer() ? tr(" — новее") : "");
  else if (netMsg[0] && !sdFile) snprintf(sdInfo, sizeof(sdInfo), tr("Прошлая проверка: %s"), tr(netMsg));
  else snprintf(sdInfo, sizeof(sdInfo), tr("SD: %s  %u КБ"), updFile() + 1, (unsigned)(sdSize / 1024));
}
void uiRender();
void drawUpdateScreen() { if (screenOn) uiRender(); }
void drawUpdateProgress() {
  static uint32_t last = 0;
  if (millis() - last < 150 && upPct < 100) return;
  last = millis();
  if (scr == S_UPDATE && screenOn) uiRender();
}
void updFailMsg() {                 // v1.3.37: не вышло — почему, словами (раньше причина уходила только в USB)
  Serial.println(carUpd.err);
  if (carUpd.err.length()) snprintf(upMsg, sizeof(upMsg), "%s", tr(carUpd.err.c_str()));
  else strlcpy(upMsg, "Не вышло — в машинке старая версия", sizeof(upMsg));
}
void runSdUpdate() {
  if (!sdReady || !sdFile) return;
  File f = SD.open(updFile());
  if (!f) { upState = UP_FAIL; strcpy(upMsg, "Не открыть файл"); return; }
  upState = UP_RUN; upPct = 0;
  static uint8_t buf[2048];
  if (updTarget == 0) {
    strcpy(upMsg, "Проверяю файл…"); drawUpdateScreen();
    f.close(); fwSniffFile(updFile());
    if (fwCheckCar()) { upState = UP_FAIL; strlcpy(upMsg, fwErr, sizeof(upMsg)); return; }
    f = SD.open(updFile());
    if (!f) { upState = UP_FAIL; strcpy(upMsg, "Не открыть файл"); return; }
    strcpy(upMsg, "Заливаю в машинку…"); drawUpdateScreen();
    bool ok = carUpd.begin(0, "");     // v1.3.37: как с телефона (с размером и md5 с карты не шло)
    while (ok && f.available()) { size_t n = f.read(buf, sizeof(buf)); ok = carUpd.write(buf, n); }
    if (ok) ok = carUpd.finish();
    f.close();
    if (ok) { upState = UP_OK; strcpy(upMsg, "Готово! Машинка перезапускается"); updSkip = true; }
    else { upState = UP_FAIL; updFailMsg(); }
  } else {
    // v1.3.22: сначала проверить, что на карте прошивка дисплея, а не машинки
    strcpy(upMsg, "Проверяю файл…"); drawUpdateScreen();
    fwReset();
    while (f.available()) { size_t n = f.read(buf, sizeof(buf)); fwFeed(buf, n); }
    f.seek(0);
    if (fwCheckDisp()) { f.close(); upState = UP_FAIL; strlcpy(upMsg, fwErr, sizeof(upMsg)); return; }
    strcpy(upMsg, "Записываю…"); drawUpdateScreen();
    bool ok = Update.begin(f.size());
    uint32_t done = 0;
    while (ok && f.available()) {
      size_t n = f.read(buf, sizeof(buf));
      ok = Update.write(buf, n) == n;
      done += n; upPct = done * 100ULL / f.size();
      drawUpdateProgress();
    }
    f.close();
    if (ok && Update.end(true)) { upState = UP_OK; strcpy(upMsg, "Готово! Перезапуск…"); drawUpdateScreen(); updRestart(1500); }
    Update.abort();
    upState = UP_FAIL; snprintf(upMsg, sizeof(upMsg), tr("Ошибка: %s"), Update.errorString());
  }
}
void drawUpdate() {
  cv.bg();
  hdr("ОБНОВЛЕНИЕ");
  btn(8, 32, 148, 30, "Машинка", A_UPDT, 0, U_CY, updTarget == 0);
  btn(164, 32, 148, 30, "Дисплей", A_UPDT, 1, U_CY, updTarget == 1);
  char b[64];
  btn(196, 66, 116, 34, netRun || netPend ? "Проверяю…" : "Проверить", A_NETCHK, 0, U_CY, netRun || netPend);   // v1.3.27: в интернете
  snprintf(b, sizeof(b), tr("Сейчас: %s"), updTarget == 0 ? car.ver : DVERSION);
  cv.text(b, 10, 76, FM, U_TXT);
  if (updTarget == 0 ? carOnNet() : dispOnNet()) { snprintf(b, sizeof(b), tr("В интернете: %s"), updTarget == 0 ? onCar : onDisp); cv.text(b, 10, 96, FT_S, U_GRN); }
  else cv.text(sdInfo, 10, 96, FT_S, netRun ? U_AMB : sdFile ? (updTarget == 0 && sdNewer() ? U_GRN : U_TX2) : U_AMB);
  { char w[96]; snprintf(w, sizeof(w), tr("телефон: %s · %s · 192.168.4.1"), apName, apPass); cv.text(w, 10, 112, FT_S, U_DIM); }
  if (updTarget == 0) cv.text(carOnline() ? (car.e ? "Машинка в СТОПе — можно" : "Сначала СТОП") : charging() ? "Машинка на зарядке" : "Машинка спит: разбужу, обновлю и заглушу", 10, 128, FT_S,
                              (carOnline() ? car.e : !charging()) ? U_GRN : U_AMB);
  cv.rr(10, 142, 300, 10, 5, U_LINE);
  int p = upState == UP_OK ? 100 : (upPct < 0 ? 0 : upPct);
  if (upState != UP_IDLE && p > 0) cv.rr(10, 142, max(10, 300 * p / 100), 10, 5, upState == UP_FAIL ? U_RED : U_CY);
  if (cv.tw(upMsg, FM) <= 300) cv.text(upMsg, 10, 168, FM, upState == UP_FAIL ? U_RED : upState == UP_OK ? U_GRN : U_TXT);
  else {                                   // длинное (ошибка проверки) — в две строки мелко
    char m[200]; const char* src = tr(upMsg); const char* pre = tr("ОШИБКА: ");
    if (!strncmp(src, pre, strlen(pre))) src += strlen(pre);
    strlcpy(m, src, sizeof(m));
    char* cut = strstr(m, tr(" Ничего не записал")); if (cut) *cut = 0;
    char l1[160]; l1[0] = 0; const char* rest = m;
    for (const char* p = m; *p; p++)        // самое длинное начало до пробела, что влезает
      if (*p == ' ') { char t[160]; size_t L = min((size_t)(p - m), sizeof(t) - 1); memcpy(t, m, L); t[L] = 0;
                       if (cv.tw(t, FT_S) > 300) break; strlcpy(l1, t, sizeof(l1)); rest = p + 1; }
    if (!l1[0]) rest = m;
    uint16_t c = upState == UP_FAIL ? U_RED : U_TXT;
    if (l1[0]) cv.text(l1, 10, 160, FT_S, c);
    cv.text(rest, 10, l1[0] ? 176 : 168, FT_S, c);
  }
  // v1.3.21: обновилось — только «Готово»; на машинке уже эта версия — «Уже стоит», а не снова «Обновить»
  bool same = updTarget == 0 && sdCarVer[0] && car.ver[0] && car.ver[0] != '?' && !sdNewer();
  if (upState == UP_OK) btn(8, 194, 304, 40, "Готово", A_UPDONE, 0, U_GRN, true, FL);
  else if (upState != UP_RUN) {
    bool onl = updTarget == 0 ? carOnNet() : dispOnNet();
    bool free_ = carOnline() ? car.e : updTarget == 1 || !charging();       // не едет; спящую разбудим сами (не на зарядке)
    bool can = free_ && (onl || (sdFile && !same) || (updTarget == 0 && !carOnline() && onCar[0]));
    btn(8, 194, 100, 40, "Назад", A_BACK);
    btn(116, 194, 196, 40, same ? "Уже стоит" : can ? "Обновить" : "Нельзя", A_UPDGO, 0, can ? U_GRN : U_DIM, can);
  } else cv.text("Не выключай!", 160, 212, FL, U_AMB, TD_MC);
}

// ===================== ЗАПУСК, ЗАМОК =====================
const int BODY[][2] = {{62, 104}, {68, 80}, {106, 75}, {128, 50}, {200, 50}, {222, 75}, {256, 82}, {258, 106}, {236, 106}};
const int BODY2[][2] = {{202, 106}, {122, 106}};
const int BODY3[][2] = {{88, 106}, {62, 104}};
bool ltestSent = false;
uint32_t ltWait0 = 0;              // заставка ждёт машинку, чтобы проверка света шла вместе с картинкой
uint32_t stopAskAt = 0;            // нажали СТОП на экране — ждём, что машинка правда в СТОПе
// Крутилка «жду машинку» в правом верхнем углу, пока цикл стоит в ожидании ответа
void waitSpin(uint32_t t0) {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (!screenOn || blSleeping || now - t0 < 250 || now - last < 60) return;
  last = now;
  int a = (now * 2 / 5) % 360;
  lcd.fillCircle(302, 18, 14, lcd.color565(0x0B, 0x0D, 0x12));
  lcd.fillArc(302, 18, 8, 12, a, a + 260, lcd.color565(0x38, 0xE1, 0xC0));
}
uint32_t wakeUntil = 0;
void outline(float f, uint32_t c, uint32_t glow) {   // контур машинки, нарисованный на долю f
  float L = 0, seg[24]; int ns = 0;
  int P[24][2]; int np = 0;
  for (auto& p : BODY) { P[np][0] = p[0]; P[np][1] = p[1]; np++; }
  // арка, низ, арка, хвост — точками
  for (int i = 1; i <= 6; i++) { float a = PI * i / 6; P[np][0] = 219 + cosf(a) * 17; P[np][1] = 106 - sinf(a) * 17; np++; }
  P[np][0] = 122; P[np][1] = 106; np++;
  for (int i = 1; i <= 6; i++) { float a = PI * i / 6; P[np][0] = 105 + cosf(a) * 17; P[np][1] = 106 - sinf(a) * 17; np++; }
  (void)BODY2; (void)BODY3;
  for (int i = 1; i < np; i++) { seg[ns] = hypotf(P[i][0] - P[i - 1][0], P[i][1] - P[i - 1][1]); L += seg[ns++]; }
  float want = L * constrain(f, 0.0f, 1.0f), got = 0;
  for (int i = 1; i < np && got < want; i++) {
    float k = min(1.0f, (want - got) / seg[i - 1]);
    int x = P[i - 1][0] + (P[i][0] - P[i - 1][0]) * k, y = P[i - 1][1] + (P[i][1] - P[i - 1][1]) * k;
    if (glow) cv.wl(P[i - 1][0], P[i - 1][1], x, y, 2.6f, glow);
    cv.wl(P[i - 1][0], P[i - 1][1], x, y, 1.0f, c);
    got += seg[i - 1];
  }
  if (f >= 1) { if (glow) cv.wl(88, 106, 62, 104, 2.6f, glow); cv.wl(88, 106, 62, 104, 1.0f, c); }
}
void carSide(float t, uint32_t c, uint32_t glow) {   // t: 0..1 рисование
  outline(t / 0.9f, c, glow);
  float w = constrain((t - 0.2f) / 0.8f, 0.0f, 1.0f);
  if (w > 0) { cv.arc(105, 108, 13, 15, 0, 360 * w, c); cv.arc(219, 108, 13, 15, 0, 360 * w, c); }
  float g = constrain((t - 0.5f) / 0.5f, 0.0f, 1.0f);
  if (g > 0) {
    uint32_t gc = mix(U_BG, c, g);
    cv.wl(136, 56, 162, 56, 0.8f, gc); cv.wl(162, 56, 162, 75, 0.8f, gc); cv.wl(162, 75, 118, 75, 0.8f, gc); cv.wl(118, 75, 136, 56, 0.8f, gc);
    cv.wl(170, 56, 196, 56, 0.8f, gc); cv.wl(196, 56, 212, 75, 0.8f, gc); cv.wl(212, 75, 170, 75, 0.8f, gc); cv.wl(170, 75, 170, 56, 0.8f, gc);
  }
}
// ===================== ЗАСТАВКИ ПРИ ЗАПУСКЕ (v1.3.26) =====================
// Свет по времени — intro.h (тот же файл в машинке), картинки — здесь. Прототип: web/intro-preview.html
bool introPrev = false;             // показ из настроек или с сайта: машинку не будим, потом — обратно
Scr introRet = S_INTRO;
uint32_t bootWait = 0;              // дисплей перезапустился сам: до этого времени ждём, не работает ли машинка
bool offAsked = false;              // машинку заглушил человек — можно усыплять, даже если держит тормоз
float ltEase(float x) { x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
float seg(float t, float a, float b) { return ltEase((t - a) / (b - a)); }                    // 0 → 1 за a..b
float bell(float t, float a, float b, float c, float d) { return min(seg(t, a, b), 1 - seg(t, c, d)); }   // загорелось и погасло
float keyf(const float (*k)[2], int n, float t) {
  if (t <= k[0][0]) return k[0][1];
  for (int i = 1; i < n; i++) if (t < k[i][0]) return k[i - 1][1] + (k[i][1] - k[i - 1][1]) * seg(t, k[i - 1][0], k[i][0]);
  return k[n - 1][1];
}
#define KEYF(k, t) keyf(k, sizeof(k) / sizeof(k[0]), t)
void inName(int y, float a, bool big = true) { 
  if (a <= 0.02f) return;
  int n; if (big && cv.rawW(ownName, FB, n) + 3 * (n - 1) > 300) big = false;      // длинное — шрифтом поменьше
  cv.spaced(ownName, 160, y, big ? FB : FL, mix(U_BG2, U_ICE, a), big ? 13 : 12);
}

void carSideLamps(float f, const float* l) {   // огни машинки сбоку
  if (f < 1) return;
  if (l[3] > 0) cv.tri(260, 88, 320, 64, 320, 114, mix(U_BG, U_ICE, 0.35f * l[3]));
  cv.rr(253, 84, 7, 8, 2, mix(U_OFF, U_ICE, l[0]));
  cv.circle(250, 96, 3, mix(U_OFF, U_AMB, l[1])); cv.circle(66, 96, 3, mix(U_OFF, U_AMB, l[1]));
  cv.rr(59, 84, 6, 9, 1, mix(U_OFF, 0xFF2A3Du, l[2]));
  cv.circle(259, 98, 3, mix(U_OFF, 0xE8F4FFu, l[3]));
}
void inEyes(float t) {              // Глазки
  static const float O[][2] = {{.6f, .04f}, {1.5f, .42f}, {1.9f, .42f}, {2.6f, .04f}, {3.2f, .04f}, {4, 1}, {4.5f, 1}, {4.65f, .04f}, {4.85f, 1}, {5.3f, 1}, {5.45f, .04f}, {5.65f, 1}};
  static const float W[][2] = {{4.3f, 0}, {4.9f, -1}, {5.3f, -1}, {5.7f, 1}, {6.1f, 1}, {6.4f, 0}};
  float o = KEYF(O, t), look = KEYF(W, t), joy = seg(t, 6.3f, 6.8f);
  int y = 102 - (int)(joy * 12);
  for (int k = 0; k < 2; k++) {
    int x = k ? 222 : 98;
    if (joy < 0.5f) {
      int h = max(5, (int)(78 * o));
      cv.rr(x - 36, y - h / 2, 72, h, min(36, h / 2), U_ICE);
      if (o > 0.3f && cv.vis(y - h / 2, h)) {
        cv.s->setClipRect(x - 34, y - h / 2 - cv.oy, 68, h);
        cv.circle(x + (int)(look * 12), y + 4, 21, 0x0B2A44u);
        cv.circle(x + (int)(look * 12) + 8, y - 5, 7, 0xFFFFFFu);
        cv.s->clearClipRect();
      }
    } else {                        // радуется: глаза дугой
      float g = (joy - 0.5f) * 2;
      cv.arc(x, y + 20, 30, 40, 270 - 70 * g, 270 + 70 * g, U_ICE);
    }
    if (joy > 0) cv.circle(k ? 262 : 58, y + 40, 13, mix(U_BG, 0xFF7D8Cu, joy * 0.8f));
  }
  if (t > 3.9f) {
    float a = seg(t, 3.9f, 4.3f), w = 28 + 34 * joy;
    cv.arc(160, y + 38 - (int)(6 * joy), 12 + (int)(8 * joy), 17 + (int)(9 * joy), 90 - w, 90 + w, mix(U_BG, U_ICE, a));
  }
  if (t < 3.4f) {                   // сопит (и пока будим машинку)
    float z = (millis() % 60000) / 1000.0f * 0.45f, q = ltestSent ? 1 - seg(t, 2.9f, 3.4f) : 1;
    for (int i = 0; i < 3; i++) { float k = fmodf(z + i / 3.0f, 1.0f); cv.text("z", 236 + (int)(k * 44), 64 - (int)(k * 42), k > 0.5f ? FL : FM, mix(U_BG, U_TX2, sinf(k * PI) * q), TD_MC); }
  }
  inName(206, seg(t, 6.8f, 7.5f));
}
void inHeart(float t, const float* l) {   // Сердце
  float b = max(l[0], l[2]), pre = 1 - seg(t, 5.0f, 5.5f);
  if (pre > 0.02f) {
    float s = 1 + b * 0.22f;
    uint32_t c = mix(U_BG, 0xFF3B46u, pre * (0.35f + 0.65f * b));
    int r = 22 * s, dx = 19 * s, y = 70 - (int)(6 * (s - 1));
    cv.circle(160 - dx, y, r, c); cv.circle(160 + dx, y, r, c);
    cv.tri(160 - dx - (int)(r * 0.80f), y + (int)(r * 0.60f), 160 + dx + (int)(r * 0.80f), y + (int)(r * 0.60f), 160, y + (int)(60 * s), c);
    cv.tri(160 - dx, y - 2, 160 + dx, y - 2, 160, y + (int)(40 * s), c);
    // пульс
    int x1 = min(320, (int)(t * 64)), px = 0, py = 178;
    uint32_t lc = mix(U_BG, 0xFF3B46u, pre);
    for (int x = 4; x <= x1; x += 4) {
      float v = 0;
      for (float k : {0.6f, 2.1f, 3.6f}) {
        float d = x / 64.0f - k;
        if (d > 0 && d < 0.64f) v += sinf(d * PI / 0.16f) * (d < 0.16f ? -30 : d < 0.32f ? 15 : d < 0.48f ? -10 : 5);
      }
      int y2 = 178 + (int)v;
      cv.wl(px, py, x, y2, 1.4f, lc);
      px = x; py = y2;
    }
    cv.circle(px, py, 5, mix(U_BG, 0xFFFFFFu, pre));
  }
  if (t > 5) { carSide((t - 5) / 1.5f, U_CY, mix(U_BG, U_CY, 0.28f)); carSideLamps((t - 5) / 1.5f, l); }
  inName(172, seg(t, 6.4f, 7.3f));
}
void inCrank(float t) {             // Стартёр
  static const float N[][2] = {{.9f, 0}, {1.1f, .1f}, {1.3f, .04f}, {1.5f, .12f}, {1.7f, .04f}, {1.9f, .13f}, {2.1f, .05f}, {2.35f, .14f}, {2.6f, .06f},
                               {3, .62f}, {3.6f, .2f}, {4.1f, .95f}, {4.7f, .2f}, {5.3f, .97f}, {5.9f, .97f}, {7, .14f}};
  float v = KEYF(N, t);
  int cx = 160 + (t > 0.9f && t < 2.6f ? (int)(2 * sinf(t * 60)) : 0), cy = 112;
  const int r = 94;
  cv.arc(cx, cy, r - 12, r, 144, 396, U_LINE);
  if (v > 0.005f) cv.arc(cx, cy, r - 12, r, 144, 144 + 252 * v, v > 0.8f ? U_RED : U_CY);
  for (int i = 0; i <= 8; i++) {
    float a = (144 + 31.5f * i) * PI / 180, ca = cosf(a), sa = sinf(a);
    cv.wl(cx + ca * 70, cy + sa * 70, cx + ca * 77, cy + sa * 77, 1.1f, i > 6 ? U_RED : U_DIM);
    char b[4]; snprintf(b, sizeof(b), "%d", i);
    cv.text(b, cx + ca * 58, cy + sa * 58, FT_S, U_DIM, TD_MC);
  }
  float a = (144 + 252 * v) * PI / 180;
  cv.wedge(cx, cy, cx + cosf(a) * 72, cy + sinf(a) * 72, 3.5f, 1.2f, 0xFFFFFFu);
  cv.circle(cx, cy, 9, U_ICE);
  if (t < 2.7f) cv.text(t < 0.9f ? "зажигание" : "кручу…", 160, 206, FL, U_TX2, TD_MC);
  else if (t < 5.5f) cv.text("ЗАВЕЛАСЬ!", 160, 206, FB, mix(U_BG2, U_AMB, bell(t, 2.8f, 3.0f, 5.2f, 5.5f)), TD_MC);
  inName(208, seg(t, 5.6f, 6.3f));
}
void inCount(float t) {             // 3-2-1, поехали
  int i = t < 0.8f ? -1 : t < 2 ? 0 : t < 3.2f ? 1 : t < 4.35f ? 2 : 3;
  if (i < 0) cv.text("приготовились", 160, 120, FL, U_TX2, TD_MC);
  if (i >= 0 && i < 3) {
    const float T0[3] = {0.8f, 2.0f, 3.2f};
    const uint32_t C[3] = {U_RED, U_AMB, U_GRN};
    float k = t - T0[i], z = 1.35f - 0.35f * seg(k, 0, 0.25f);
    uint32_t c = mix(U_BG, C[i], min(seg(k, 0, 0.12f), 1 - seg(k, 1.0f, 1.15f)));
    cv.arc(160, 120, 84, 93, 0, 360, U_LINE);
    cv.arc(160, 120, 84, 93, 270, 270 + 360 * min(1.0f, k / 1.15f), C[i]);
    auto L = [&](float x0, float y0, float x1, float y1) { cv.wl(160 + x0 * z, 120 + y0 * z, 160 + x1 * z, 120 + y1 * z, 7 * z, c); };
    auto A = [&](float x, float y, float r, float a0, float a1) { cv.arc(160 + x * z, 120 + y * z, (r - 7) * z, (r + 7) * z, a0, a1, c); };
    if (i == 0) { A(0, -19, 19, 200, 450); A(0, 19, 19, 270, 520); }
    if (i == 1) { A(0, -18, 20, 195, 400); L(15, -5, -19, 36); L(-19, 37, 21, 37); }
    if (i == 2) { L(5, -37, 5, 37); L(5, -37, -13, -23); }
  }
  if (t > 4.8f) {
    float k = t - 4.8f, f = (1 - seg(k, 2.0f, 3.4f)) * 0.75f;
    const uint32_t C[3] = {U_CY, U_AMB, U_ICE};
    if (f > 0.02f) for (int j = 0; j < 22; j++) {
      float a = j * 2.4f, R = 20 + fmodf(k * 150 + j * 31, 190), ca = cosf(a), sa = sinf(a);
      cv.wl(160 + ca * R, 104 + sa * R, 160 + ca * (R + 16), 104 + sa * (R + 16), 1.6f, mix(U_BG, C[j % 3], f));
    }
    cv.rr(64, 82, 192, 44, 10, U_BG2);
    cv.text("ПОЕХАЛИ!", 160, 104, FB, mix(U_BG2, 0xFFFFFFu, seg(k, 0, 0.25f)), TD_MC);
    inName(184, seg(t, 5.5f, 6.2f));
  }
}
void inWave(float t, const float* l) {   // Волна: машинка сверху, нос вправо
  const uint32_t C[3] = {U_ICE, U_AMB, 0xFF2A3Du};
  for (int k = 0; k < 3; k++) if (l[k] > 0.03f) for (int i = 0; i < 4; i++) cv.circle(238 - 78 * k, 96, 68 - i * 11, mix(U_BG, C[k], l[k] * (0.07f + 0.09f * i)));
  if (l[3] > 0.02f) for (int y : {74, 118}) cv.tri(240, y, 320, y - 26, 320, y + 26, mix(U_BG, U_ICE, 0.38f * l[3]));
  for (int x : {104, 200}) for (int y : {50, 128}) cv.rr(x, y, 28, 14, 5, U_LINE2);
  cv.rr(80, 58, 160, 76, 18, 0x24407Eu); cv.rr(84, 62, 152, 68, 15, 0x3558ADu);
  cv.rr(116, 66, 60, 60, 9, 0x152A58u); cv.rr(180, 66, 12, 60, 4, 0x0B1426u);
  for (int k = 0; k < 2; k++) {
    int y = k ? 114 : 66, ya = k ? 131 : 61;
    cv.rr(233, y, 6, 12, 3, mix(U_OFF, 0xFFFFFFu, max(l[0], l[3])));
    cv.rr(81, y, 6, 12, 3, mix(U_OFF, 0xFF2A3Du, l[2]));
    cv.circle(222, ya, 4, mix(U_OFF, U_AMB, l[1])); cv.circle(98, ya, 4, mix(U_OFF, U_AMB, l[1]));
  }
  float e = INTRO_WAVE_E / 1000.0f;
  inName(202, seg(t, e + 0.7f, e + 1.5f));
}
void inOld(float t, const float* l) {   // По очереди (прежняя)
  carSide(t / 1.6f, U_CY, mix(U_BG, U_CY, 0.28f));
  carSideLamps(t / 1.6f, l);
  const char* N[5] = {"проверка света: ДХО", "проверка света: поворотники", "проверка света: габарит", "проверка света: дальний", "всё вместе"};
  float k = t - 1.6f;
  inName(160, seg(t, 3.0f, 3.9f), false);
  cv.text(k < 0 ? "запуск…" : k < 5.4f ? N[k < 2.8f ? (int)(k / 0.7f) : 4] : "готово", 160, 196, FT_S, U_DIM, TD_MC);
}
void drawBoot() {
  static uint32_t ms = 0;
  if (cv.first) ms = ltestSent ? millis() - scrT0 : 0;      // одно время на все полосы кадра
  int n = ds.intro;
  ms = min<uint32_t>(ms, INTRO_MS[n]);
  float t = ms / 1000.0f, l[4];
  for (int r = 0; r < 4; r++) l[r] = introLevel(n, r, ms);
  cv.bg(0x0A1118u, 0x04060Au);
  switch (n) {
    case 0: inEyes(t); break;
    case 1: inHeart(t, l); break;
    case 2: inCrank(t); break;
    case 3: inCount(t); break;
    case 4: inWave(t, l); break;
    default: inOld(t, l); break;
  }
  if (!ltestSent && !introPrev) cv.text("бужу машинку…", 160, 230, FT_S, U_TX2, TD_MC);
  else cv.text(ms < 2500 ? "тапни — пропустить" : "BabyCar · " AUTHOR, 160, 232, FT_S, U_DIM, TD_MC);
  if (ltestSent) zone(0, 0, 320, 240, A_INSKIP);
}
void drawLock() {
  cv.bg(0x080C12u, 0x030407u);
  cv.spaced(ownName, 160, 24, FM, U_DIM, 8);
  carSide(1.0f, 0x16314Au, 0);
  int cx = 160, cy = 160, r = 44;
  bool pr = pressed(A_START);
  cv.circle(cx, cy, r + 4, U_LINE);
  cv.circle(cx, cy, r, pr ? U_PAN2 : U_PAN);
  float br = 0.5f + 0.5f * sinf(millis() / 600.0f);
  cv.arc(cx, cy, r + 1, r + 4, 0, 360, mix(U_LINE, U_CY, pr ? 0.4f : 0.15f + 0.25f * br));
  if (pr && holdP > 0) cv.arc(cx, cy, r + 1, r + 5, 270, 270 + 360 * holdP, U_CY);
  icPower(cx, cy - 14, pr ? U_ICE : U_CY);
  cv.text("ENGINE", cx, cy + 8, FT_S, U_DIM, TD_MC);
  cv.text("START", cx, cy + 24, FL, pr ? U_ICE : U_CY, TD_MC);
  zone(cx - r - 8, cy - r - 8, 2 * r + 16, 2 * r + 16, A_START, 0, ZK_HOLD, 2000);
  long left = (30000L - (long)(millis() - lastUse)) / 1000;
  char b[96]; snprintf(b, sizeof(b), tr("держи 2 секунды · экран погаснет через %ld с"), max(0L, left));
  if (bootWait) strcpy(b, "смотрю, работает ли машинка…");
  cv.text(b, 160, 228, FT_S, U_DIM, TD_MC);
  btn(246, 140, 68, 40, "ДЕМО", A_DEMO, 0, U_TX2, false, FM);   // v1.3.14: настройки и журнал без машинки
  // Wi-Fi: кнопка «вкл на 15 мин», под ней — сколько осталось (дисплей это время не спит)
  char w[24];
  wifiLeft(w, sizeof(w));
  btn(6, 140, 68, 40, wifiOn ? "Выкл" : "Wi-Fi", A_WIFI15, 0, U_CY, wifiOn, FM);
  cv.text(w, 40, 192, FM, wifiOn ? U_CY : U_DIM, TD_MC);
}

// ===================== ЗАРЯДКА =====================
// Машинка в это время выключена (питание только у дисплея), всё — по своему делителю на IO35.
void drawCharge() {
  cv.bg(0x08100Eu, 0x030605u);
  uint32_t now = millis();
  bool full = chgFull;
  if (chgDoneAt) {                                       // сняли: крупно и понятно
    float k = min(1.0f, (now - chgDoneAt) / 400.0f);
    cv.circle(160, 96, (int)(20 + 30 * k), mix(U_BG, U_GRN, 0.25f));
    cv.circle(160, 96, (int)(14 + 26 * k), U_GRN);
    cv.tri(140, 96, 152, 108, 156, 102, U_BG); cv.tri(152, 108, 184, 80, 178, 76, U_BG);   // галочка
    cv.tri(144, 92, 156, 104, 150, 110, U_BG); cv.tri(156, 104, 178, 76, 184, 82, U_BG);
    cv.text("ЗАРЯДКУ СНЯЛИ", 160, 168, FL, U_GRN, TD_MC);
    char d[24]; snprintf(d, sizeof(d), tr("%.2f В"), dV);
    cv.text(d, 160, 196, FM, U_TX2, TD_MC);
    return;
  }
  uint32_t acc = full ? U_GRN : U_CY;
  cv.text(full ? "АКБ ЗАРЯЖЕН" : "ЗАРЯЖАЕТСЯ", 160, 22, FL, acc, TD_MC);
  // батарейка
  int bx = 70, by = 46, bw = 170, bh = 84;
  cv.panel(bx, by, bw, bh, 12, 0x0C1418u, mix(U_LINE2, acc, 0.6f));
  cv.rr(bx + bw, by + 26, 12, 32, 4, mix(U_LINE2, acc, 0.6f));
  int iw = bw - 12, ix = bx + 6, iy = by + 6, ih = bh - 12;
  float from = chgFromPct >= 0 ? chgFromPct / 100.0f : 0.2f;
  float lvl;
  if (full) lvl = 1;
  else { float t = fmodf(now / 2600.0f, 1.0f); lvl = from + (1 - from) * t; }   // заливка бежит от «было» до полной
  for (int i = 0; i < 10; i++) {
    float a = (i + 1) / 10.0f;
    int x = ix + i * iw / 10;
    uint32_t c = a <= lvl + 0.001f ? mix(acc, U_ICE, full ? 0 : 0.25f * (a > from)) : 0x10191Fu;
    if (a <= from && !full) c = mix(acc, U_BG, 0.35f);
    cv.rr(x + 2, iy, iw / 10 - 4, ih, 4, c);
  }
  if (!full) {   // молния
    int cx = bx + bw / 2, cy = by + bh / 2;
    cv.tri(cx + 6, cy - 26, cx - 14, cy + 4, cx + 1, cy + 4, U_BG2); cv.tri(cx - 6, cy + 26, cx + 14, cy - 4, cx - 1, cy - 4, U_BG2);
    cv.tri(cx + 4, cy - 22, cx - 11, cy + 2, cx + 1, cy + 2, U_YEL); cv.tri(cx - 4, cy + 22, cx + 11, cy - 2, cx - 1, cy - 2, U_YEL);
  }
  char b[128];
  snprintf(b, sizeof(b), "%.2f", dV);
  cv.text(b, 110, 154, FN, U_TXT, TD_MR);
  cv.text("В", 116, 158, FM, U_DIM);
  uint32_t m = chgSince ? (now - chgSince) / 60000 : 0;
  if (m >= 60) snprintf(b, sizeof(b), tr("идёт %lu ч %02lu мин"), (unsigned long)(m / 60), (unsigned long)(m % 60));
  else snprintf(b, sizeof(b), tr("идёт %lu мин"), (unsigned long)m);
  cv.text(b, 312, 156, FM, U_TX2, TD_MR);
  btn(4, 172, 312, 36, "СНЯЛ ЗАРЯДКУ", A_CHGOFF, 0, U_GRN, true, FL);   // v1.3.24: вместо смахивания
  { char w[24], l[40]; wifiLeft(w, sizeof(w)); if (wifiOn) snprintf(l, sizeof(l), tr("Выкл · %s"), w); else strlcpy(l, "Wi-Fi", sizeof(l));
    btn(4, 212, 100, 26, l, A_WIFI15, 0, U_CY, wifiOn, FT_S); }
  btn(110, 212, 100, 26, "Журнал", A_GO, S_SERVICE, 0, false, FT_S);
  btn(216, 212, 100, 26, "Обновление", A_GO, S_UPDATE, 0, false, FT_S);
}

// ===================== КАЛИБРОВКА КАСАНИЙ =====================
int calStep = 0;
bool calWaitUp = false;
uint32_t calUpAt = 0;
int calRaw[3][2];
const int CAL_PTS[3][2] = {{30, 30}, {290, 30}, {30, 210}};
void calDraw() {
  lcd.fillScreen(U_BG);
  lcd.setFont(FM); lcd.setTextDatum(TD_MC); lcd.setTextColor(U_TXT);
  lcd.drawString(calWaitUp ? "Убери палец с экрана" : "Ткни в крестик (лучше стилусом)", 160, 120);
  if (calWaitUp) return;
  char b[8]; snprintf(b, sizeof(b), "%d / 3", calStep + 1);
  lcd.setTextColor(U_DIM); lcd.drawString(b, 160, 145);
  int x = CAL_PTS[calStep][0], y = CAL_PTS[calStep][1];
  lcd.drawFastHLine(x - 12, y, 25, U_CY); lcd.drawFastVLine(x, y - 12, 25, U_CY); lcd.drawCircle(x, y, 6, U_CY);
}
void enterScreen(Scr s);
void calTick() {
  static bool wasDown = false;
  static long sx = 0, sy = 0; static int cnt = 0;
  int rx, ry;
  bool t = tpRaw(rx, ry);
  if (calWaitUp) {                                  // палец ещё на экране с прошлого нажатия — ждём 0.4 с без касаний
    if (t) calUpAt = millis();
    else if (millis() - calUpAt > 800) { calWaitUp = false; calDraw(); }
    wasDown = false; sx = sy = cnt = 0;
    return;
  }
  if (t) { sx += rx; sy += ry; cnt++; wasDown = true; return; }
  if (!wasDown) return;
  wasDown = false;
  if (cnt < 4) { sx = sy = cnt = 0; return; }
  calRaw[calStep][0] = sx / cnt; calRaw[calStep][1] = sy / cnt;
  sx = sy = cnt = 0;
  PLAY(SND_CLICK);
  if (++calStep < 3) { calWaitUp = true; calUpAt = millis(); calDraw(); return; }
  int dxX = abs(calRaw[1][0] - calRaw[0][0]), dxY = abs(calRaw[1][1] - calRaw[0][1]);
  cal.swap = dxY > dxX;
  int a0 = cal.swap ? calRaw[0][1] : calRaw[0][0], a1 = cal.swap ? calRaw[1][1] : calRaw[1][0];
  int b0 = cal.swap ? calRaw[0][0] : calRaw[0][1], b2 = cal.swap ? calRaw[2][0] : calRaw[2][1];
  if (a1 == a0 || b2 == b0) { calStep = 0; calDraw(); return; }
  cal.ax = (290.0f - 30) / (a1 - a0); cal.bx = 30 - cal.ax * a0;
  cal.ay = (210.0f - 30) / (b2 - b0); cal.by = 30 - cal.ay * b0;
  cal.rot = ds.rot180; cal.valid = 1;
  saveCal();
  enterScreen(S_HOME);
  toast("Касания откалиброваны");
}
void startCal() { scr = S_CAL; calStep = 0; calWaitUp = true; calUpAt = millis(); calDraw(); }

void enterScreen(Scr s);
void go(Scr s); void back();
extern uint8_t setupDid;
// ===================== КЛАВИАТУРА НА ЭКРАНЕ (v1.3.30) =====================
// Имя ребёнка и пароль домашнего Wi-Fi. Раскладка — ряды через \n; клавиша = ряд*16 + место.
enum { KB_NAME = 1, KB_PASS, KB_SSID, KB_APPASS };   // имя, пароль домашней сети, имя и пароль своей сети
int kbFor = KB_NAME, kbLay = 0;
char kbBuf[66] = "", kbNet[33] = "";
int kbLang(int i) { int L = langNow(); return i == 0 ? L : i <= L ? i - 1 : i; }   // буквы: первым — язык экрана, потом остальные
const char* kbRows() {
  if (kbFor == KB_NAME) {
    const char* L[4] = {"ЙЦУКЕНГШЩЗХЪ\nФЫВАПРОЛДЖЭЁ\nЯЧСМИТЬБЮ-", "ЙЦУКЕНГШЩЗХЇ\nФІВАПРОЛДЖЄҐ\nЯЧСМИТЬБЮ-", "QWERTYUIOP\nASDFGHJKL\nZXCVBNM-", "QWERTYUIOP\nASDFGHJKLÑ\nZXCVBNM-"};
    return kbLay < 4 ? L[kbLang(kbLay)] : "1234567890\nÁÉÍÓÚÜÑ-";
  }
  const char* P[4] = {"qwertyuiop\nasdfghjkl\nzxcvbnm._-", "QWERTYUIOP\nASDFGHJKL\nZXCVBNM._-", "1234567890\n@#$%&*-+()\n!\"':;/?.,_", "~`|^={}[]\n<>\\.,?!'\n_-+*/@#"};
  return P[kbLay & 3];
}
int kbLays() { return kbFor == KB_NAME ? 5 : 4; }
const char* kbLayName(int i) {                // что написано на кнопке «следующая раскладка»
  if (kbFor != KB_NAME) { const char* N[4] = {"abc", "ABC", "123", "#+="}; return N[i & 3]; }
  const char* N[4] = {"РУС", "УКР", "ENG", "ESP"};
  return i < 4 ? N[kbLang(i)] : "123";
}
bool kbChar(int arg, char* out) {             // буква по номеру клавиши
  const char* p = kbRows(); int r = arg >> 4, c = arg & 15;
  while (r && *p) if (*p++ == '\n') r--;
  for (; *p && *p != '\n'; ) { int L = Cv::chLen(p); if (!c--) { memcpy(out, p, L); out[L] = 0; return true; } p += L; }
  return false;
}
int kbCount() { int n = 0; for (const char* p = kbBuf; *p; p += Cv::chLen(p)) n++; return n; }
void kbOpen(int what) {
  kbFor = what; kbLay = 0;
  strlcpy(kbBuf, what == KB_SSID ? apName : what == KB_NAME && strcmp(ownName, "BABY CAR") ? ownName : "", sizeof(kbBuf));
  go(S_KEYB);
}
void kbOk() {
  if (kbFor == KB_NAME) {
    char t[sizeof(ownName)];
    if (!nameClean(kbBuf, t, sizeof(t))) { toast("Впиши хотя бы одну букву"); return; }
    strlcpy(ownName, t, sizeof(ownName)); ownSave("n", ownName); setupDid |= 4;
    back();
  } else if (kbFor == KB_SSID) {                // сначала имя сети, потом пароль
    if (!ssidClean(kbBuf, kbNet)) { toast("Впиши имя сети"); return; }
    kbFor = KB_APPASS; kbLay = 0; strlcpy(kbBuf, apPass, sizeof(kbBuf));
  } else if (kbFor == KB_APPASS) {
    if (!passClean(kbBuf)) { toast("Пароль: 8–32 знака без пробелов"); return; }
    apSave(kbNet, kbBuf); back(); toast("Сеть изменена. Подключи телефон заново", 4000); apRestart();
  } else {
    int n = strlen(kbBuf);
    if (n && n < 8) { toast("Пароль Wi-Fi — от 8 знаков"); return; }
    homeSave(kbNet, kbBuf);
    memset(kbBuf, 0, sizeof(kbBuf));
    toast("Запомнил. Проверяю, подключается ли…", 4000);
    back(); if (scr == S_NETS) back();
  }
}
void drawKeyb() {
  cv.bg();
  hdr(kbFor == KB_NAME ? "ИМЯ РЕБЁНКА" : kbFor == KB_SSID ? "ИМЯ СЕТИ МАШИНКИ" : "ПАРОЛЬ WI-FI", kbFor == KB_PASS || kbFor == KB_APPASS ? kbNet : nullptr);
  cv.panel(6, 32, 308, 34, 8, U_PAN, U_CY);
  const char* shown = kbBuf;                   // длинный пароль — показываем конец
  while (*shown && cv.rawWidth(shown, FL) > 284) shown += Cv::chLen(shown);
  int w = cv.raw(shown, 14, 49, FL, U_TXT);
  if (blinkOn()) cv.fill(16 + w, 39, 2, 20, U_CY);
  if (!kbBuf[0]) cv.text(kbFor == KB_NAME ? "до 10 букв" : kbFor == KB_PASS ? "нет пароля — просто «Готово»" : "латиница и цифры", 24, 49, FM, U_DIM);
  const char* p = kbRows(); int y = 72, row = 0;
  while (*p) {
    int n = 0; for (const char* q = p; *q && *q != '\n'; q += Cv::chLen(q)) n++;
    int kw = min(31, 316 / max(1, n)), x0 = (320 - kw * n) / 2;
    for (int i = 0; i < n; i++) {
      int L = Cv::chLen(p); char b[5] = {0}; memcpy(b, p, L); p += L;
      int arg = row * 16 + i; bool pr = pressed(A_KEY, arg);
      cv.rr(x0 + i * kw + 1, y + 1, kw - 2, 38, 5, pr ? U_CY : U_PAN2);
      cv.raw(b, x0 + i * kw + kw / 2, y + 20, FL, pr ? U_BG : U_TXT, TD_MC);
      zone(x0 + i * kw, y, kw, 40, A_KEY, arg);
    }
    if (*p == '\n') p++;
    y += 41; row++;
  }
  btn(4, 200, 58, 36, kbLayName((kbLay + 1) % kbLays()), A_KLAY, 0, U_AMB, true, FM);
  btn(66, 200, 92, 36, "пробел", A_KEY, 255);
  btn(162, 200, 54, 36, "⌫", A_KDEL, 0, U_ORG, true, FL);
  btn(220, 200, 96, 36, "Готово", A_KOK, 0, U_GRN, true, FL);
}
// ---------- домашние сети ----------
String netList[12]; int netN = -1;             // -1 — ищу
uint32_t netScanAt = 0; int netPage = 0;
void netsScan() {
  netN = -1; netPage = 0; netScanAt = millis();
  if (netRun) return;
  WiFi.mode(wifiOn ? WIFI_AP_STA : WIFI_STA);
  WiFi.scanDelete(); WiFi.scanNetworks(true);
}
void netsDone() { if (!netRun) { WiFi.scanDelete(); WiFi.mode(wifiOn ? WIFI_AP : WIFI_OFF); } }
void netsTick() {                              // список готов — запомнить имена (без повторов, без своей сети)
  if (scr != S_NETS || netN >= 0 || netRun) return;
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING && millis() - netScanAt < 15000) return;
  netN = 0;
  for (int i = 0; i < n && netN < 12; i++) {
    String q = WiFi.SSID(i); bool dup = !q.length() || q == apName;
    for (int k = 0; k < netN && !dup; k++) dup = netList[k] == q;
    if (!dup) netList[netN++] = q;
  }
  netsDone();
}
void drawNets() {
  cv.bg();
  hdr("ДОМАШНИЙ WI-FI");
  if (netRun) { cv.text("Подожди, качаю обновление…", 160, 110, FM, U_AMB, TD_MC); return; }
  if (netN < 0) { cv.text("Ищу сети…", 160, 100, FL, U_CY, TD_MC); int a = (millis() * 2 / 5) % 360; cv.arc(160, 146, 16, 21, a, a + 260, U_CY); return; }
  if (!netN) { cv.text("Сетей не нашёл", 160, 90, FL, U_AMB, TD_MC); cv.text("Нужен Wi-Fi 2.4 ГГц", 160, 116, FM, U_TX2, TD_MC); }
  for (int i = 0; i < 4 && netPage * 4 + i < netN; i++) {
    int k = netPage * 4 + i, y = 34 + i * 40; bool pr = pressed(A_NET, k);
    cv.panel(8, y, 304, 36, 8, pr ? U_LINE2 : U_PAN, netList[k] == homeSsid ? U_GRN : U_LINE2);
    icWifi(28, y + 16, U_CY);
    cv.raw(netList[k].c_str(), 48, y + 18, FM, U_TXT);
    if (netList[k] == homeSsid) cv.text(homeStr(), 304, y + 18, FT_S, homeCol(), TD_MR);
    zone(8, y, 304, 38, A_NET, k);
  }
  btn(8, 198, 150, 36, "Искать снова", A_NETSCAN);
  if (netN > 4) btn(162, 198, 150, 36, "Ещё сети", A_NETPAGE, 0, U_CY, true);
}
// ---------- флаги ----------
void flag(int l, int x, int y, int w, int h) {
  cv.rr(x - 2, y - 2, w + 4, h + 4, 5, U_LINE2);
  if (l == 0) { cv.fill(x, y, w, h / 3, 0xFFFFFFu); cv.fill(x, y + h / 3, w, h / 3, 0x1C57A7u); cv.fill(x, y + 2 * (h / 3), w, h - 2 * (h / 3), 0xD52B1Eu); }
  else if (l == 1) { cv.fill(x, y, w, h / 2, 0x0057B7u); cv.fill(x, y + h / 2, w, h - h / 2, 0xFFD700u); }
  else if (l == 2) {                           // США
    for (int i = 0; i < 13; i++) cv.fill(x, y + i * h / 13, w, (i + 1) * h / 13 - i * h / 13, i % 2 ? 0xFFFFFFu : 0xB22234u);
    cv.fill(x, y, w * 2 / 5, 7 * h / 13, 0x3C3B6Eu);
    for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) cv.fill(x + 4 + c * (w * 2 / 5 - 4) / 4, y + 4 + r * (7 * h / 13 - 4) / 3, 2, 2, 0xFFFFFFu);
  } else {                                     // Мексика
    int t = w / 3;
    cv.fill(x, y, t, h, 0x006847u); cv.fill(x + t, y, w - 2 * t, h, 0xFFFFFFu); cv.fill(x + w - t, y, t, h, 0xCE1126u);
    cv.circle(x + w / 2, y + h / 2, h / 6, 0x8C6A3Cu); cv.circle(x + w / 2, y + h / 2, h / 10, 0x4E7D3Au);
  }
}

// ===================== ПЕРВАЯ НАСТРОЙКА ПО ШАГАМ (v1.4.0) =====================
// Новый дисплей (или после сброса): язык (флаги) → где настраивать: здесь или в телефоне → имя → домашний Wi-Fi → чем управлять → колёса → свет → готово.
// Всё, кроме языка, можно пропустить. Шаг помнится (ds.setup): перезапустился — продолжит с того же места.
// Та же настройка есть на сайте: закончили там — закончилась и здесь.
enum { ST_LANG, ST_HOW, ST_NAME, ST_NET, ST_PAD, ST_WHEEL, ST_LIGHT, ST_END, ST_N };
uint8_t setupDid = 0;               // 1 — колёса откалиброваны, 2 — свет, 4 — имя
bool setupPhone = false;            // выбрали «на телефоне»: на экране — что делать, дальше ведёт сайт
void qr(const char* s, int x, int y, int w, int ver) {       // белое поле и код; рисуем только в своей полосе
  if (!cv.vis(y, w)) return;
  cv.rr(x, y, w, w, 6, 0xFFFFFFu);
  cv.s->qrcode(s, x + 4, y + 4 - cv.oy, w - 8, ver);
}
void qrWifi(char* o, size_t n) {    // код «подключись к сети»: знаки \ ; , : " в пароле — с косой чертой
  size_t k = 0;
  auto put = [&](const char* p, bool esc) { for (; *p && k + 4 < n; p++) { if (esc && strchr("\\;,:\"", *p)) o[k++] = '\\'; o[k++] = *p; } };
  put("WIFI:T:WPA;S:", false); put(apName, true); put(";P:", false); put(apPass, true); put(";;", false);
  o[k] = 0;
}
void setupEnter() {                 // что включить на этом шаге
  lastUse = millis();
  if (ds.setup == ST_HOW && setupPhone && !wifiOn) wifiFor(30UL * 60000UL);
  if (ds.setup >= ST_PAD && ds.setup <= ST_LIGHT && !carOnline()) wakeUntil = millis() + 8000;
}
void setupGo(int step) {
  setupPhone = false;
  ds.setup = step >= ST_N ? SETUP_DONE : max(0, step); saveDs();
  enterScreen(ds.setup == SETUP_DONE ? (carOnline() ? S_HOME : S_LOCK) : S_SETUP);
  if (ds.setup != SETUP_DONE) setupEnter();
}
bool setupCar(int y) {              // на этом шаге нужна машинка: на связи — true, иначе — что делать
  if (carOnline()) return true;
  cv.text(wakeUntil ? "бужу машинку…" : "Машинка не отвечает", 160, y, FL, wakeUntil ? U_CY : U_AMB, TD_MC);
  if (!wakeUntil) {
    cv.text("Проверь питание и провод к дисплею", 160, y + 26, FM, U_TX2, TD_MC);
    btn(90, y + 44, 140, 36, "Ещё раз", A_SETWAKE, 0, U_CY, true);
  }
  return false;
}
void drawSetup() {
  cv.bg();
  int st = min<int>(ds.setup, ST_END);
  char b[160];
  const char* T[ST_N] = {"Выбери язык", "Где настраивать?", "Имя ребёнка", "Домашний Wi-Fi", "Чем управлять", "Колёса и руль", "Свет", "Всё готово"};
  cv.text(T[st], 10, 14, FL, U_TXT);
  snprintf(b, sizeof(b), tr("шаг %d из %d"), st + 1, (int)ST_N);
  cv.text(b, 310, 14, FT_S, U_DIM, TD_MR);
  for (int i = 0; i < ST_N; i++) cv.rr(8 + i * 38, 30, 35, 4, 2, i < st ? U_GRN : i == st ? U_CY : U_LINE);
  bool did = false;                 // шаг сделан — «Дальше», иначе «Пропустить»
  switch (st) {
    case ST_LANG:
      for (int i = 0; i < 4; i++) {
        int x = 8 + (i % 2) * 154, y = 44 + (i / 2) * 90; bool pr = pressed(A_SETLANG, i);
        cv.panel(x, y, 150, 84, 10, pr ? U_LINE2 : U_PAN, ds.lang == i ? U_CY : U_LINE2);
        flag(i, x + 39, y + 8, 72, 46);
        cv.raw(LANG_NAME[i], x + 75, y + 70, FM, U_TXT, TD_MC);
        zone(x, y, 150, 84, A_SETLANG, i);
      }
      cv.text("BabyCar · " AUTHOR, 160, 231, FT_S, U_DIM, TD_MC);
      return;
    case ST_HOW: {
      if (!setupPhone) {
        btn(8, 48, 304, 66, "Продолжить на дисплее", A_HOW, 0, U_CY, true, FL);
        btn(8, 122, 304, 66, "Продолжить на телефоне", A_HOW, 1, U_CY, true, FL);
        btn(8, 198, 90, 36, "Назад", A_SETBACK);
        cv.text("Можно начать здесь, а закончить там", 208, 216, FT_S, U_DIM, TD_MC);
        return;
      }
      bool ph = wifiOn && WiFi.softAPgetStationNum() > 0;
      if (!wifiOn) btn(10, 84, 132, 60, "Включить Wi-Fi", A_WIFI15, 0, U_CY, true);
      else if (ph) qr("http://192.168.4.1", 10, 42, 148, 2);
      else { qrWifi(b, sizeof(b)); qr(b, 10, 42, 148, 4); }
      int x = 166;
      cv.text("1. Наведи камеру на код", x, 50, FT_S, ph ? U_GRN : U_TXT);
      cv.text("и подключись к Wi-Fi", x, 64, FT_S, ph ? U_GRN : U_TXT);
      snprintf(b, sizeof(b), tr("Сеть: %s"), apName); cv.text(b, x, 80, FT_S, U_DIM);
      snprintf(b, sizeof(b), tr("пароль: %s"), apPass); cv.text(b, x, 94, FT_S, U_DIM);
      cv.text("2. Код сменится — наведи", x, 116, FT_S, ph ? U_TXT : U_DIM);
      cv.text("ещё раз, откроется сайт", x, 130, FT_S, ph ? U_TXT : U_DIM);
      cv.text("или набери 192.168.4.1", x, 144, FT_S, U_DIM);
      cv.text("3. Дальше всё в телефоне", x, 166, FT_S, ph ? U_TXT : U_DIM);
      if (ph) cv.text("Телефон подключён ✓", x, 182, FT_S, U_GRN);
      btn(8, 198, 90, 36, "Назад", A_HOW, 2);
      btn(106, 198, 206, 36, "Продолжить здесь", A_HOW, 0, U_DIM, false, FM);
      return; }
    case ST_NAME:
      did = setupDid & 4;
      cv.text("Имя будет на экране при запуске", 160, 56, FT_S, U_TX2, TD_MC);
      cv.spaced(ownName, 160, 92, FL, did ? U_GRN : U_ICE, 10);
      btn(60, 122, 200, 54, did ? "Изменить" : "Ввести имя", A_KBNAME, 0, did ? 0 : U_CY, !did, FL);
      break;
    case ST_NET:
      did = homeSsid[0];
      cv.text("По нему машинка сама качает обновления", 160, 56, FT_S, U_TX2, TD_MC);
      if (did) { cv.raw(homeSsid, 160, 82, FL, U_TXT, TD_MC); cv.text(homeStr(), 160, 106, FM, homeCol(), TD_MC); } else cv.text("пока не выбран", 160, 90, FL, U_DIM, TD_MC);
      btn(60, 122, 200, 54, did ? "Изменить" : "Выбрать сеть", A_NETS, 0, did ? 0 : U_CY, !did, FL);
      break;
    case ST_PAD:
      if (!setupCar(90)) break;
      {
        bool ph = getV(K_CTL) == 1;
        did = ph || car.pad == 1;
        btn(8, 44, 150, 34, "Геймпад", A_CTL, 0, U_CY, !ph);
        btn(162, 44, 150, 34, "Телефон", A_CTL, 1, U_CY, ph);
        if (ph) {
          cv.text("Сайт → «Поехали с телефона»", 160, 104, FM, U_TXT, TD_MC);
          cv.text("Держи телефон боком: слева руль, справа газ.", 160, 128, FT_S, U_TX2, TD_MC);
          cv.text("Пропал Wi-Fi — машинка сама тормозит.", 160, 146, FT_S, U_TX2, TD_MC);
        } else if (car.pad == 1) { icPad(160, 106, U_GRN); cv.text("Геймпад подключён ✓", 160, 138, FL, U_GRN, TD_MC); }
        else if (car.pad == 2) {
          cv.text("Зажми на геймпаде", 160, 100, FM, U_TXT, TD_MC);
          cv.text("Create + PS", 160, 124, FL, U_CY, TD_MC);
          cv.text("и держи, пока он не замигает", 160, 148, FM, U_TX2, TD_MC);
        } else {
          cv.text("Нужен DualSense от PS5", 160, 96, FM, U_TX2, TD_MC);
          btn(60, 110, 200, 46, "Привязать", A_PAIR, 0, U_CY, true, FL);
        }
        cv.text("Потом можно: Настройки → Геймпад", 160, 178, FT_S, U_DIM, TD_MC);
      }
      break;
    case ST_WHEEL: case ST_LIGHT: {
      if (!setupCar(90)) break;
      bool w = st == ST_WHEEL;
      did = setupDid & (w ? 1 : 2);
      cv.text(w ? "Подними машинку!" : "Смотри на машинку", 160, 60, FL, w ? U_AMB : U_TXT, TD_MC);
      cv.text(w ? "Колёса не должны касаться пола." : "Лампы мигнут по очереди, ответишь — какая.", 160, 84, w ? FM : FT_S, U_TX2, TD_MC);
      btn(60, 104, 200, 54, did ? "Пройти ещё раз" : "Начать", A_GO, w ? S_WCAL : S_LCAL, did ? 0 : U_CY, !did, FL);
      cv.text(did ? "Сохранено ✓" : "Потом можно: Настройки → Калибровка", 160, 178, FT_S, did ? U_GRN : U_DIM, TD_MC);
      break; }
    default:
      cv.text("Не опускай машинку, сначала проверь:", 160, 54, FM, U_AMB, TD_MC);
      cv.text("1. Options на геймпаде останавливает колёса", 14, 82, FT_S, U_TXT);
      cv.text("2. Выключи геймпад на ходу — колёса встали", 14, 102, FT_S, U_TXT);
      cv.text("Ребёнка сажать только после этого.", 14, 122, FT_S, U_TXT);
      cv.text("Сделал " AUTHOR, 160, 152, FM, U_CY, TD_MC);
      cv.text(PROJECT, 160, 172, FT_S, U_DIM, TD_MC);
      did = true;
  }
  btn(8, 198, 90, 36, "Назад", A_SETBACK);
  btn(106, 198, 206, 36, st == ST_END ? "Поехали" : did ? "Дальше" : "Пропустить", A_SETNEXT, 0, did ? U_GRN : U_DIM, did, FL);
}

// ===================== О ПРОЕКТЕ, СБРОС =====================
void drawAbout() {
  cv.bg();
  hdr("О ПРОЕКТЕ");
  qr("https://" PROJECT, 8, 34, 128, 3);
  char b[64];
  cv.text("BabyCar", 148, 46, FL, U_TXT);
  cv.text("Сделал " AUTHOR, 148, 70, FM, U_CY);
  cv.text(PROJECT, 148, 90, FT_S, U_TX2);
  snprintf(b, sizeof(b), "%s %s", tr("Машинка"), car.ver); cv.text(b, 148, 109, FT_S, U_DIM);
  snprintf(b, sizeof(b), "%s %s", tr("Дисплей"), DVERSION); cv.text(b, 148, 123, FT_S, U_DIM);
  cv.text("Проект открытый, GPL-3.0", 148, 141, FT_S, U_DIM);
  cv.text("Автора не убирать", 148, 155, FT_S, U_DIM);
  btn(8, 170, 304, 28, "Пройти настройку заново", A_SETAGAIN, 0, U_CY, true);
  holdBtn(8, 204, 304, 32, "Сбросить всё, как новая (держи)", A_FACTORY, U_RED, 3000);
}
void factoryReset() {               // стереть всё личное и настройки: дисплей и машинка — как новые
  toast("Сбрасываю всё…", 8000); setScreen(true); uiRender();
  uint32_t t0 = millis(), lw = 0;
  while (!carOnline() && millis() - t0 < 6000) {
    if (millis() - lw >= 10 && !linkBusy) { lw = millis(); Link.print("WAKEWAKEWAKEWAKEWAKEWAKE\n"); }
    linkPoll(); waitSpin(t0); delay(2);
  }
  int c = 0; String r;
  bool ok = carOnline() && linkCall("/cfgreset?all=1", c, r, 1500) && c == 200;
  for (const char* n : {"disp", "own", "net", "trips"}) { prefs.begin(n, false); prefs.clear(); prefs.end(); }
  ownReset();
  logCache[0] = 0;
  toast(ok ? "Готово. Перезапуск…" : "Машинка не ответила: сброшен только дисплей", 4000); uiRender();
  delay(ok ? 1200 : 3500);
  ESP.restart();
}

// ===================== ЛОГИ НА КАРТЕ =====================
// Настройки на карте не живут (они в памяти дисплея и машинки). На карту — только журналы: /logs/car.csv и /logs/trips.csv.
void csvStamp(char* o, size_t n, time_t t) { if (t < 1700000000) { strlcpy(o, "-", n); return; } t += ds.tz == 9999 ? 0 : ds.tz * 60L; tm k; gmtime_r(&t, &k); strftime(o, n, "%Y-%m-%d %H:%M", &k); }
File csvOpen(const char* path, const char* head) {
  if (!SD.exists("/logs")) SD.mkdir("/logs");
  File f = SD.open(path, FILE_APPEND);
  if (f && f.size() > 2000000) {                              // 2 МБ — старое отложить, начать новый
    f.close(); String old = String(path) + ".old"; SD.remove(old); SD.rename(path, old); f = SD.open(path, FILE_APPEND);
  }
  if (f && f.size() == 0) { f.print("\xEF\xBB\xBF"); f.println(head); }
  return f;
}
void sdLogCar(const String& j) {     // новые события журнала машинки — дописать (в ответе машинки новые первыми)
  static uint64_t last = 0; static bool known = false;
  if (netRun || upState == UP_RUN || scr == S_UPDATE) return;
  int p = j.indexOf("\"ev\":[");
  if (p < 0) return;
  struct E { uint32_t b, u; int a, e; };
  static E ev[40]; int n = 0;
  p += 6;
  while (n < 40 && (p = j.indexOf('[', p)) >= 0) {
    int e = j.indexOf(']', p); if (e < 0) break;
    unsigned long b = 0, u = 0; if (sscanf(j.c_str() + p + 1, "%lu,%lu", &b, &u) == 2) ev[n++] = {(uint32_t)b, (uint32_t)u, p + 1, e};
    p = e + 1;
  }
  if (!n) return;
  auto key = [](const E& x) { return ((uint64_t)x.b << 32) | x.u; };
  if (known && key(ev[0]) == last) return;                     // ничего нового — карту не трогаем
  if (!sdOpen()) return;
  if (!known) { File f = SD.open("/logs/last.txt"); if (f) { String s = f.readStringUntil('\n'); last = strtoull(s.c_str(), nullptr, 10); f.close(); } known = true; }
  if (key(ev[0]) < last) last = 0;                             // журнал машинки начался заново (сброс)
  if (key(ev[0]) > last) {
    File f = csvOpen("/logs/car.csv", "time;start;sec;type;event;throttle;hill;gamepad;count;drivers_x10V;battery_x10V;min_x10V");
    if (f) {
      char t[24]; csvStamp(t, sizeof(t), time(nullptr));
      for (int i = n - 1; i >= 0; i--) {
        if (key(ev[i]) <= last) continue;
        String r = j.substring(ev[i].a, ev[i].e);
        int q1 = r.indexOf('"'), q2 = r.indexOf('"', q1 + 1);
        if (q1 > 0 && q2 > q1) { String nm = tr(r.substring(q1 + 1, q2).c_str()); nm.replace(",", " "); String hd = r.substring(0, q1), tl = r.substring(q2 + 1); r = hd + nm + tl; }
        r.replace(",", ";");
        f.print(t); f.print(';'); f.println(r);
      }
      f.close();
      last = key(ev[0]);
      File k = SD.open("/logs/last.txt", FILE_WRITE); if (k) { k.println(String((unsigned long long)last)); k.close(); }
    }
  }
  sdClose();
}
void sdLogTrip(const Trip& t) {
  if (netRun || upState == UP_RUN || !sdOpen()) return;
  File f = csvOpen("/logs/trips.csv", "time;seconds;moving_s;km;max_kmh;start_V;end_V;min_V;start_pct;end_pct;hills;stops");
  if (f) {
    char s[24]; csvStamp(s, sizeof(s), t.t0);
    f.printf("%s;%u;%u;%.2f;%.1f;%.2f;%.2f;%.2f;%d;%d;%u;%u\n", s, t.dur, t.mv, t.dist / 100.0f, t.vmax / 10.0f, t.v0 / 100.0f, t.v1 / 100.0f, t.vmin / 100.0f, t.p0, t.p1, t.hills, t.stops);
    f.close();
  }
  sdClose();
}

// ===================== ПЕРЕХОДЫ И ДЕЙСТВИЯ =====================
void setupEnter(); void setupGo(int step); void factoryReset(); void netInstall();
void enterScreen(Scr s) {
  if (scr == S_UPDATE && s != S_UPDATE && sdReady && upState != UP_RUN) { SD.end(); sdReady = false; }
  if (scr == S_UPDATE && s != S_UPDATE && updTarget == 0) updSkip = true;   // посмотрел предложение — не мигать до сна
  if (scr == S_NETS && s != S_NETS && netN < 0) { netN = 0; netsDone(); }
  scr = s; menuOpen = false; scrT0 = millis(); pressId = -1;
  if (s != S_BOOT) introPrev = false;
  if (s == S_HOME || s == S_LOCK || (s == S_BOOT && !introPrev)) nst = 0;
  switch (s) {
    case S_WCAL: wcStep = 0; for (auto& a : wcAns) a = -1; wcLoad(); break;
    case S_LCAL: lcStep = 0; for (auto& a : lcRes) a = -1; lcBlink(); break;
    case S_SERVICE: loadLog(); break;
    case S_UPDATE: upState = UP_IDLE; upMsg[0] = 0; checkSd(); break;
    case S_BOOT: ltestSent = false; ltWait0 = 0; break;
    default: break;
  }
}
void go(Scr s) { if (nst < 8) stk[nst++] = scr; enterScreen(s); }
void back() { Scr s = nst ? stk[--nst] : S_HOME; if (scr == S_SET && !nst) s = S_HOME; enterScreen(s); }
// Показать выбранную заставку. На ходу, в обновлении и калибровках — нет (просто запомнили).
bool introPreview() {
  if ((carOnline() && (!car.e || car.upd)) || upState == UP_RUN || scr == S_BOOT || scr == S_CAL || scr == S_UPDATE || scr == S_WCAL || scr == S_LCAL) return false;
  introRet = scr; introPrev = true;
  lastUse = millis(); setScreen(true);
  enterScreen(S_BOOT);
  return true;
}
void introEnd(bool dark) {               // dark — оборвали: свет заставки погасить
  if (dark && carOnline()) linkReq(0, "/ltest?off=1");
  bool pv = introPrev; introPrev = false;
  enterScreen(pv ? introRet : S_HOME);
}
void bootStart() { updSlept = webWoke = false; introPrev = false; bootWait = 0; offAsked = false; if (!carOnline()) wakeUntil = millis() + 8000;
  updSkip = false;
  // v1.3.27: после заставки — проверка обновлений, потом раздача. Домашний Wi-Fi не вписан или проверка выключена — сразу раздача.
  if (homeSsid[0] && ds.upAuto) netAsk(false); else wifiAuto();
  enterScreen(S_BOOT);
}
void carOff() {
  offAsked = true; bootWait = 0;
  logRefresh();
  { int c; String b; if (!linkCall("/off", c, b, 600)) linkReq(0, "/off"); }   // не ответила — машинка уснёт сама без связи
  enterScreen(S_LOCK);
  lastUse = millis();
  toast("Выключаю всё");
  uiRender();
  uint32_t t0 = millis();
  while (millis() - t0 < 600) { linkPoll(); delay(5); }
  wifiAuto();                                               // v1.3.23: Wi-Fi ещё N мин (настройка, по умолч. 15); потом дисплей уснёт
}
void callToast(const char* path) {
  int code; String body;
  if (linkCall(path, code, body, 900)) { 
    int q = body.indexOf("\"msg\":\"");                        // {"ok":1,"msg":"Сохранено! ..."}
    if (q >= 0) { q += 7; int e = body.indexOf('"', q); body = body.substring(q, e < 0 ? body.length() : e); }
    if (body.startsWith("Сохранено!")) body = "Сохранено!";                    // подробности на экран не влезут, они видны на схеме
    toast(body.c_str(), 3500); }
  else toast("Машинка не ответила", 3000);
}

bool updWake() {                            // разбудить машинку ради обновления и узнать её версию
  if (charging()) { toast("Машинка на зарядке"); return false; }
  strlcpy(upMsg, "бужу машинку…", sizeof(upMsg)); drawUpdateScreen();
  uint32_t t0 = millis(), lw = 0;
  while (!carOnline() && millis() - t0 < 8000) {
    if (millis() - lw >= 10 && !linkBusy) { lw = millis(); Link.print("WAKEWAKEWAKEWAKEWAKEWAKE\n"); }
    linkPoll(); waitSpin(t0); delay(2);
  }
  t0 = millis();
  while (carOnline() && !carVerKnown()[0] && millis() - t0 < 3000) { linkPoll(); linkTick(); delay(5); }
  if (!carOnline()) { upState = UP_FAIL; strlcpy(upMsg, "Машинка не отвечает", sizeof(upMsg)); return false; }
  updSlept = true;
  return true;
}

void onAction(const Zone& z) {
  switch (z.id) {
    case A_BACK: back(); break;
    case A_GO: go((Scr)z.arg); break;
    case A_STOP: linkReq(0, "/stop"); linkReq(0, "/stop"); stopAskAt = millis(); toast("СТОП…", 1500); break;
    case A_POWER: menuOpen = true; break;
    case A_MCLOSE: menuOpen = false; break;
    case A_OFF: carOff(); break;
    case A_RESTART:
      if (carOnline()) { prefs.begin("disp", false); prefs.putUChar("rb", 1); prefs.end(); }   // после перезапуска — завести (только по этой кнопке)
      linkReq(0, "/reboot");
      toast("Перезапуск…"); uiRender(); delay(600); ESP.restart(); break;
    case A_START:
      if (!carOnline()) wakeUntil = millis() + 7000;
      bootStart(); break;
    case A_NETCHK:
      if (netRun || netPend) break;
      if (!homeSsid[0]) toast("Сначала выбери домашний Wi-Fi", 4000); else netAsk(true);
      break;
    case A_UPLATER: updSkip = true; toast("Спрошу, когда заведёшь снова", 3000); break;
    case A_UPALL:
      if (!carOnline() || !car.e) { toast("Сначала СТОП"); break; }
      if (carOnNet() || (!carNewer() && dispOnNet())) { netInstall(); break; }   // карты нет — сразу из интернета
      updTarget = carNewer() ? 0 : 1; updChain = updTarget == 0 && dispNewer();
      nst = 0; enterScreen(S_UPDATE);
      if (sdFile) runSdUpdate();
      if (upState != UP_OK) updChain = false;
      break;
    case A_HOW:
      if (z.arg == 0) setupGo(ST_NAME);
      else { setupPhone = z.arg == 1; setupEnter(); }
      break;
    case A_KBNAME: kbOpen(KB_NAME); break;
    case A_KBAP: kbOpen(KB_SSID); break;
    case A_KEY: {
      char c[5] = " ";
      if (z.arg != 255 && !kbChar(z.arg, c)) break;
      if (kbFor == KB_NAME ? kbCount() < NAME_MAX_CH : strlen(kbBuf) < (kbFor == KB_PASS ? 63 : 32)) strlcat(kbBuf, c, sizeof(kbBuf));
      break; }
    case A_KDEL: { int n = strlen(kbBuf); while (n && ((uint8_t)kbBuf[--n] & 0xC0) == 0x80) {} kbBuf[n] = 0; break; }
    case A_KLAY: kbLay = (kbLay + 1) % kbLays(); break;
    case A_KOK: kbOk(); break;
    case A_NETS: go(S_NETS); netsScan(); break;
    case A_NETSCAN: netsScan(); break;
    case A_NETPAGE: netPage = (netPage + 1) * 4 < netN ? netPage + 1 : 0; break;
    case A_NET: if (z.arg < netN) { strlcpy(kbNet, netList[z.arg].c_str(), sizeof(kbNet)); kbOpen(KB_PASS); } break;
    case A_SETNEXT: setupGo(ds.setup + 1); break;
    case A_SETBACK: setupGo(ds.setup - 1); break;
    case A_SETLANG: ds.lang = constrain(z.arg, 0, 3); setupGo(ds.setup + 1); break;
    case A_SETWAKE: wakeUntil = millis() + 8000; break;
    case A_SETAGAIN: setupDid = 0; setupGo(0); break;
    case A_FACTORY: if (carOnline() && !car.e) toast("Сначала СТОП"); else factoryReset(); break;
    case A_INTRO: ds.intro = constrain(z.arg, 0, INTRO_N - 1); saveDs(); if (!introPreview()) toast("Запомнил. Покажу при запуске"); break;
    case A_INSKIP: introEnd(true); break;
    case A_LZONE: lzSel = constrain(z.arg, 0, 5); break;
    case A_LT: { char b[20]; snprintf(b, sizeof(b), "/light?t=%d", z.arg); linkReq(0, b); break; }   // свет покажет ответ машинки
    case A_TOG: setV(z.arg, getV(z.arg) > 0 ? 0 : 1, true); break;
    case A_MTAB: mTab = z.arg; break;
    case A_STAB: sTab = z.arg; break;
    case A_CTL: setV(K_CTL, z.arg, true); break;
    case A_PAIR: { int c; String b; if (linkCall("/pair", c, b, 900) && c == 200) toast("Жду новый геймпад: Create + PS", 4000); else toast("Машинка не ответила", 3000); break; }
    case A_LOGCLR: { int c; String b; if (linkCall("/logclr", c, b, 900) && c == 200) { logN = 0; toast("Журнал очищен"); } else toast("Машинка не ответила", 3000); break; }
    case A_LANG: ds.lang = constrain(z.arg, 0, 3); saveDs(); back(); break;
    case A_UPDT: updTarget = z.arg; upState = UP_IDLE; upMsg[0] = 0; checkSd(); break;
    case A_UPDGO:
      if (upState == UP_RUN) break;
      if (carOnline() && !car.e) { toast("Сначала СТОП"); break; }
      if (updTarget == 1) { if (dispOnNet()) netInstall(); else { checkSd(); if (sdFile) runSdUpdate(); } break; }
      if (!carOnline() && !updWake()) break;                  // спит — разбудить (потом заглушим)
      if (carOnNet()) { netInstall(); break; }
      checkSd();
      if (sdFile && (sdNewer() || !sdCarVer[0])) { updChain = dispNewer(); runSdUpdate(); if (upState != UP_OK) updChain = false; }
      else { upMsg[0] = 0; toast("Уже стоит"); }
      break;
    case A_TCAL: startCal(); break;
    case A_WPICK: wcPick = z.arg; break;
    case A_WDIR: if (wcPick >= 0) { const int M[3][2] = {{2, 3}, {4, 5}, {1, 0}}; wcNext(M[wcPick][z.arg]); } break;
    case A_WNONE: wcNext(6); break;
    case A_WAGAIN: wcSpin(); break;
    case A_WPREV:
      if (z.arg == 1 || wcStep == 0) { wcStep = 0; for (auto& a : wcAns) a = -1; }
      else wcStep--;
      wcSpin(); break;
    case A_WSAVE: {
      char b[48]; snprintf(b, sizeof(b), "/msave?a=%d,%d,%d,%d,%d,%d", wcAns[0], wcAns[1], wcAns[2], wcAns[3], wcAns[4], wcAns[5]);
      callToast(b); wcLoad(); wcMode = 0; setupDid |= 1; break;   // после мастера — экран «что записано»
    }
    case A_WSEL: wcSel = wcSel == z.arg ? -1 : z.arg; break;
    case A_WTEST: if (wcSel >= 0) wcTest(2 * wcSel); break;     // крутит «вперёд» (руль — «вправо»)
    case A_WANS:                                                  // ответ: куда на самом деле поехало
      if (wcSel < 0) break;
      if (z.arg == 0) toast("Верно ✓", 1500);
      else { int8_t t = wcMap[2 * wcSel]; wcMap[2 * wcSel] = wcMap[2 * wcSel + 1]; wcMap[2 * wcSel + 1] = t; wcChanged = true; toast("Запомнил. Проверь ещё раз и сохрани", 2500); }
      break;
    case A_WREDO: wcMode = 1; break;
    case A_WSTART: wcMode = 2; wcStep = 0; for (auto& a : wcAns) a = -1; wcSpin(); break;
    case A_WSAVE2: wcSaveMap(); setupDid |= 1; break;
    case A_CHGOFF: chargeOff(); break;   // дальше uiTick покажет «ЗАРЯДКУ СНЯЛИ»
    case A_UPOFFER: updTarget = 0; go(S_UPDATE); break;
    case A_UPDONE: nst = 0; enterScreen(carOnline() ? S_HOME : S_LOCK); break;
    case A_WIFI15:                                             // v1.3.23: включён — выключить
      lastUse = millis();
      if (netRun) { apWant = apWant ? 0 : WIFI_MS; toast(apWant ? "Проверю обновления и включу" : "Wi-Fi не включу", 3000); break; }
      if (wifiOn) { wifiKeepUntil = 0; wifiApply(false); toast("Wi-Fi выключен", 2500); }
      else { wifiFor(15UL * 60000UL); { char w[64]; snprintf(w, sizeof(w), tr("%s · пароль %s"), apName, apPass); toast(w, 6000); } }
      break;
    case A_DEMO: demoMode = true; enterScreen(S_HOME); toast("ДЕМО: машинки нет, ничего не сохранится", 3500); break;
    case A_LANS: lcRes[lcStep] = z.arg; lcStep++; if (lcStep < 4) lcBlink(); break;
    case A_LAGAIN: if (z.arg == 1 || lcStep >= 4) { lcStep = 0; for (auto& a : lcRes) a = -1; } lcBlink(); break;
    case A_LSAVE: {
      char b[40]; snprintf(b, sizeof(b), "/lsave?a=%d,%d,%d,%d", lcRes[0], lcRes[1], lcRes[2], lcRes[3]);
      callToast(b); setupDid |= 2; back(); break;
    }
    default: break;
  }
}

// ===================== СЕНСОР =====================
void touchTick() {
  static uint32_t last = 0, downAt = 0, sentAt = 0;
  static int dc = 0, uc = 0, sx = 0, sv = 0, lastSent = -9999;
  static bool down = false, ignore = false, fired = false;
  static int lx = -1, ly = -1;   // v1.3.19: где палец был последним (при отпускании координат нет)
  static Zone cur;
  static bool have = false;
  uint32_t now = millis();
  if (now - last < 15) return;
  last = now;
  if (scr == S_CAL) { calTick(); return; }
  int x = -1, y = -1;
  bool p = tpScreen(x, y);
  if (p) { lx = x; ly = y; }
  if (p) { dc++; uc = 0; } else { uc++; dc = 0; }
  if (!down && dc >= 2) {
    down = true; downAt = now; fired = false;
    lastUse = now;
    if (!screenOn) { setScreen(true); ignore = true; return; }
    ignore = false;
    int i = uiHitIdx(x, y);
    have = i >= 0;
    if (have) {
      cur = zones[i]; pressId = cur.id; pressArg = cur.arg; holdP = 0;
      if (ds.click) PLAY(SND_CLICK);
      if (cur.kind == ZK_SLIDE) { sx = x; sv = getV(cur.arg); if (sv < cur.lo) sv = cur.lo; lastSent = sv; }
    }
  } else if (down && p) {
    lastUse = now;
    if (ignore) return;
    if (scr == S_BOOT && !introPrev && downAt >= scrT0 && now - downAt > 3000) { down = false; startCal(); return; }   // палец на заставке — калибровка касаний
    if (!have) return;
    if (cur.kind == ZK_HOLD && !fired) {
      holdP = min(1.0f, (now - downAt) / (float)cur.ms);
      if (holdP >= 1) { fired = true; PLAY(SND_START); onAction(cur); pressId = -1; }
    } else if (cur.kind == ZK_SLIDE) {
      float span = cur.hi - cur.lo;
      int v = sv + (int)lroundf((x - sx) * span / cur.tw / cur.step) * cur.step;
      v = constrain(v, (int)cur.lo, (int)cur.hi);
      if (v != getV(cur.arg)) {
        bool send = cur.arg < NK && now - sentAt > 250;
        setV(cur.arg, v, false);
        if (send) { linkSet(CFG_KEYS[cur.arg], v); car.want[cur.arg] = v; sentAt = now; lastSent = v; }
      }
    }
  } else if (down && uc >= 3) {
    down = false;
    if (!ignore && have) {
      // отпустили над той же кнопкой (с запасом 12 px) — нажатие; увёл палец — отмена
      bool inside = lx >= cur.x - 12 && lx < cur.x + cur.w + 12 && ly >= cur.y - 12 && ly < cur.y + cur.h + 12;
      if (cur.kind == ZK_TAP && inside) onAction(cur);
      if (cur.kind == ZK_SLIDE) {
        int v = getV(cur.arg);
        if (cur.arg < NK) { if (v != lastSent) { linkSet(CFG_KEYS[cur.arg], v); car.want[cur.arg] = v; } }
        else setV(cur.arg, v, true);
      }
    }
    have = false; pressId = -1; holdP = 0;
  }
}

// ===================== КАДР =====================
void drawScreen() {
  switch (scr) {
    case S_BOOT: drawBoot(); break;
    case S_HOME: drawHome(); if (updAsk() && !menuOpen) updSheet(); break;
    case S_LIGHTS: drawLights(); break;
    case S_DELAYS: drawDelays(); break;
    case S_SET: drawSettings(); break;
    case S_DRIVE: drawDrive(); break;
    case S_MODES: drawModes(); break;
    case S_STEER: drawSteer(); break;
    case S_PAD: drawPad(); break;
    case S_DISP: drawDisp(); break;
    case S_INTRO: drawIntroPick(); break;
    case S_WIFI: drawWifi(); break;
    case S_LANG: drawLang(); break;
    case S_SETUP: drawSetup(); break;
    case S_ABOUT: drawAbout(); break;
    case S_KEYB: drawKeyb(); break;
    case S_NETS: drawNets(); break;
    case S_SERVICE: drawService(); break;
    case S_CALHUB: drawCalHub(); break;
    case S_WCAL: drawWcal(); break;
    case S_LCAL: drawLcal(); break;
    case S_UPDATE: drawUpdate(); break;
    case S_LOCK: drawLock(); break;
    case S_CHARGE: drawCharge(); break;
    default: break;
  }
  if (millis() < toastUntil) {
    const lgfx::IFont* tf = cv.tw(toastMsg, FM) > 286 ? FT_S : FM;   // длинное — мельче
    int w = min(316, cv.tw(toastMsg, tf) + 28);
    cv.panel(160 - w / 2, 30, w, 26, 13, 0x1A2230u, U_AMB);
    cv.text(toastMsg, 160, 43, tf, U_AMB, TD_MC);
  }
}
uint32_t frameMs = 0;
void uiRender() {
  if (!spr.getBuffer()) {
    spr.setColorDepth(16);
    for (int h : {60, 48, 40, 30, 24, 20}) if (spr.createSprite(320, h)) break;
    if (!spr.getBuffer()) return;
    Serial.printf("Экран: полоса 320x%d, свободно %u\n", (int)spr.height(), (unsigned)ESP.getFreeHeap());
  }
  uint32_t t0 = millis();
  cv.s = &spr; cv.bh = spr.height();
  for (int oy = 0; oy < 240; oy += cv.bh) {
    cv.oy = oy; cv.first = oy == 0;
    if (cv.first) nz = 0;
    drawScreen();
    spr.pushSprite(0, oy);
    linkPoll();
  }
  frameMs = millis() - t0;
}

// v1.3.31: карты памяти нет — поставить прямо из интернета. За один заход — одна прошивка: сначала машинка, потом дисплей.
void netInstall() {
  if (netRun) return;
  strlcpy(netCar, carVerKnown()[0] ? carVerKnown() : "v9.9.999", sizeof(netCar));   // версии машинки не знаем — её не трогаем
  strlcpy(netDisp, DVERSION, sizeof(netDisp));
  uint32_t left = wifiOn && (int32_t)(wifiKeepUntil - millis()) > 0 ? wifiKeepUntil - millis() : apWant;
  if (wifiOn) wifiApply(false);
  apWant = left;
  if (scr != S_UPDATE) { nst = 0; enterScreen(S_UPDATE); }
  updTarget = carOnNet() ? 0 : 1; upState = UP_RUN; upPct = 0;
  strlcpy(upMsg, "Подключаюсь к интернету…", sizeof(upMsg));
  netJob = 1; netKeepAp = false; netPend = false; netGot = false; netPct = -1; netMsg[0] = 0; flashCar = 0; netReboot = false;
  netRun = true;
  if (xTaskCreatePinnedToCore(netTask, "net", 12288, nullptr, 1, nullptr, 0) != pdPASS) { netSay("Мало памяти для проверки"); netDone = true; }
}
bool carFromFlash(uint32_t size) {            // прошивка машинки из флеша дисплея — по проводу
  const esp_partition_t* part = esp_ota_get_next_update_partition(nullptr);
  static uint8_t buf[2048];
  strlcpy(upMsg, "Заливаю в машинку…", sizeof(upMsg)); upPct = 0; drawUpdateScreen();
  bool ok = carUpd.begin(0, "");
  for (uint32_t a = 0; ok && a < size; a += sizeof(buf)) { size_t n = min<uint32_t>(sizeof(buf), size - a); ok = esp_partition_read(part, a, buf, n) == ESP_OK && carUpd.write(buf, n); }
  return ok && carUpd.finish();
}
void netInstallDone() {                       // загрузка кончилась: отправить машинке, перезапуститься или сказать, что не вышло
  updTarget = flashCar ? 0 : updTarget;
  if (flashCar) {
    bool ok = carOnline() && car.e && carFromFlash(flashCar);
    flashCar = 0;
    if (ok) { onCar[0] = 0; upState = UP_OK; strlcpy(upMsg, "Готово! Машинка перезапускается", sizeof(upMsg)); updChain = dispOnNet(); }
    else { updChain = false; upState = UP_FAIL; updFailMsg(); }
  } else if (netReboot) {
    upState = UP_OK; strlcpy(upMsg, "Готово! Перезапуск…", sizeof(upMsg)); drawUpdateScreen(); updRestart(1500);
  } else { updChain = false; upState = UP_FAIL; strlcpy(upMsg, netMsg, sizeof(upMsg)); }
}
// v1.3.27: когда проверять обновления и что делать после
void netTick() {
  uint32_t now = millis();
  if (netDone) {
    netDone = false; netRun = false; netPct = -1;
    prefs.begin("net", false); if (homeSsid[0]) prefs.putUChar("st", homeSt); prefs.end();
    if (netJob == 2) { netJob = 0; netKeepAp = false; toast(netMsg, 5000); if (scr == S_UPDATE) checkSd(); return; }   // проверяли только домашний Wi-Fi
    if (netJob == 1) {
      netJob = 0; netInstallDone();
      return;
    }
    sdVerRead = false; sdReadVer();
    bool quiet = netQuiet; netQuiet = false;
    if (netGot) { updSkip = false; if (!quiet) { lastUse = now; setScreen(true); PLAY(SND_FULL); } }
    if (!quiet && (netManual || (netGot && !updAsk()))) toast(netMsg, 4500);
    if (scr == S_UPDATE) checkSd();
    if (apWant) { uint32_t m = apWant; apWant = 0; wifiFor(m); }
    return;
  }
  if (!netRun && apWant && upState != UP_RUN && !updChain) { uint32_t m = apWant; apWant = 0; wifiFor(m); }   // установка кончилась — вернуть раздачу
  if (netRun && netJob == 0 && scr == S_UPDATE && netPct >= 0) {             // v1.3.34: качаем на карту — проценты на экране обновления
    static int shown = -1; if (netPct != shown) { shown = netPct; snprintf(sdInfo, sizeof(sdInfo), tr("качаю из интернета… %d%%"), netPct); }
  }
  if (netRun && netJob == 1) {                                                // ставим из интернета: показать, сколько скачано
    if (netPct >= 0) { upPct = netPct; strlcpy(upMsg, "Качаю из интернета…", sizeof(upMsg)); }
    lastUse = now; return;
  }
  if (homeTestAt && !netRun && upState != UP_RUN && (int32_t)(now - homeTestAt) > 0) {   // вписали домашний Wi-Fi — сразу проверить, раздачу не выключая
    homeTestAt = 0;
    if (sdReady) { SD.end(); sdReady = false; }
    netJob = 2; netKeepAp = wifiOn; netMsg[0] = 0; netPct = -1; netGot = false; netRun = true; lastUse = now;
    if (xTaskCreatePinnedToCore(netTask, "net", 12288, nullptr, 1, nullptr, 0) != pdPASS) { netSay("Мало памяти для проверки"); netDone = true; }
    return;
  }
  {   // v1.3.32: наступил час ночной проверки, а дисплей не спит (зарядка, Wi-Fi включён) — проверить тихо; на ходу — нет
    static int doneDay = -1; static uint32_t chk = 0;
    if (!netPend && !netRun && ds.night && homeSsid[0] && timeOk() && now - chk > 20000) {
      chk = now; time_t t = localNow(); int day = t / 86400, hr = t % 86400 / 3600;
      if (hr == ds.night % 24 && day != doneDay && !screenOn && !(carOnline() && !car.e)) { doneDay = day; netAsk(false); netQuiet = true; }
    }
  }
  if (!netPend || netRun || scr == S_BOOT || upState == UP_RUN || car.upd) return;
  if (now - netPendAt < 1000) return;                                         // ответ телефону должен уйти
  if (!netManual) {
    if (wifiOn && WiFi.softAPgetStationNum() > 0) return;                      // телефон подключён — не выкидываем, проверим, когда уйдёт
    if (!carVerKnown()[0] && now - netPendAt < 25000) return;                  // ждём версию машинки
  }
  netPend = false;
  if (!homeSsid[0]) return;
  if (!sdVerRead) sdReadVer();
  strlcpy(netCar, carVerKnown()[0] ? carVerKnown() : "v0.0.0", sizeof(netCar));
  if (sdCarVer[0] && verNum(sdCarVer) > verNum(netCar)) strlcpy(netCar, sdCarVer, sizeof(netCar));
  strlcpy(netDisp, dispOnSd() ? sdDispVer : DVERSION, sizeof(netDisp));
  netJob = 0; netKeepAp = false;
  if (sdReady) { SD.end(); sdReady = false; }
  sdFile = false;                                                             // картой займётся загрузка
  uint32_t left = wifiOn && (int32_t)(wifiKeepUntil - now) > 0 ? wifiKeepUntil - now : 0;
  uint32_t after = netManual || !ds.apAuto ? left : max(left, ds.wifiOffMin * 60000UL);   // после проверки раздача — снова
  if (wifiOn) wifiApply(false);
  apWant = after;
  netGot = false; netPct = -1; netMsg[0] = 0;
  netRun = true;
  if (xTaskCreatePinnedToCore(netTask, "net", 12288, nullptr, 1, nullptr, 0) != pdPASS) { netSay("Мало памяти для проверки"); netDone = true; }
}

void uiTick() {
  uint32_t now = millis();
  static uint32_t lastT = 0, lastF = 0, lastWake = 0;
  float dt = min(0.2f, (now - lastT) / 1000.0f); lastT = now;
  bool on = carOnline();
  float tsp = on ? fabsf(car.thr) / 100.0f * fullKmh() : 0;
  uiSpd += (tsp - uiSpd) * min(1.0f, dt * 5);
  int pct = shownPct();
  if (pct >= 0) uiBat += (pct - uiBat) * min(1.0f, dt * 3);
  if (on) tripKm += tsp * dt / 3600.0f;
  if (on && car.rl[1] > 0) hazSeen = now;
  // разбудить машинку: шлём WAKE, пока не появится на связи
  if (wakeUntil) {
    if (on || (int32_t)(now - wakeUntil) > 0) wakeUntil = 0;
    else if (now - lastWake >= 10 && !linkBusy) { lastWake = now; Link.print("WAKEWAKEWAKEWAKEWAKEWAKE\n"); }
  }
  // настройку поставили, а ответа машинки нет 4 с — сказать (с ответом проверяет parseStatus)
  for (int k = 0; k < NK; k++)
    if (car.want[k] != -999 && now - car.cfgAt[k] > 4000) {
      for (int i = 0; i < NK; i++) car.want[i] = -999;
      car.cfgAt[k] = 0;
      toast("Не сохранилось: нет связи", 3500);
      break;
    }
  // СТОП с экрана: дошёл — «СТОП», нет — сказать
  if (stopAskAt) {
    if (on && car.e == 1 && (int32_t)(car.lastS - stopAskAt) > 0) { stopAskAt = 0; toast("СТОП", 1500); }
    else if (now - stopAskAt > 1500) { stopAskAt = 0; toast("СТОП не дошёл: нет связи", 4000); PLAY(SND_ERR); }
  }
  // запуск: картинка стоит на первом кадре, пока будим машинку; отозвалась — свет и картинка пошли вместе
  if (scr == S_BOOT) {
    if (!ltestSent) {
      if (!ltWait0) ltWait0 = now;
      scrT0 = now;
      if (on) {
        char q[20]; snprintf(q, sizeof(q), "/ltest?n=%d", ds.intro);
        int c; String b;
        if (!linkCall(q, c, b, 500)) linkCall(q, c, b, 500);
        ltestSent = true; scrT0 = millis();
      } else if (introPrev) ltestSent = true;                                  // просто посмотреть — машинку не будим
      else if (!wakeUntil && now - ltWait0 > 1500) { enterScreen(S_LOCK); toast("Машинка не отвечает", 4000); }
    }
    else if (on && car.thr != 0) introEnd(false);                              // поехали — сразу приборы
    else if (millis() - scrT0 >= INTRO_MS[ds.intro]) introEnd(false);
  }
  // v1.3.26: дисплей перезапустился, а машинка работает — обратно на приборы. Спит — остаёмся на замке, не будим.
  if (updSlept && upState != UP_RUN && !netRun && !updChain && scr != S_UPDATE) {   // обновились, а до этого машинка спала — заглушить обратно
    if (on && !car.e) updSlept = false;                                       // уже завели — не трогаем
    else if (on && carVerKnown()[0]) { updSlept = false; bootWait = 0; carOff(); toast("Обновлено. Машинка снова спит", 4000); }
    else if (!bootWait) updSlept = false;
  }
  if (bootWait) {
    if (scr != S_LOCK) bootWait = 0;
    else if (on && car.ver[0] != '?') { bootWait = 0; enterScreen(S_HOME); }
    else if ((int32_t)(now - bootWait) > 0) bootWait = 0;
  }
  {   // на замке, а машинка едет или держит тормоз (и её не глушили) — приборы: такую усыплять нельзя, покатится
    static uint32_t busyAt = 0;
    if (scr == S_LOCK && on && !offAsked && (!car.e || car.brk)) { if (!busyAt) busyAt = now; else if (now - busyAt > 2000) { busyAt = 0; enterScreen(S_HOME); } }
    else busyAt = 0;
  }
  if (dsDirty && pressId < 0) { saveDs(); dsDirty = false; }
  // зарядка: поставили — экран зарядки; сняли — замок (машинка выключена) или главный
  static bool wasChg = false;
  bool chg = charging();
  if (chg && !wasChg) wifiAuto();  // на зарядку — Wi-Fi на N мин (настройка)
  if (chg && !wasChg && scr != S_CAL && scr != S_UPDATE) { enterScreen(S_CHARGE); lastUse = now; setScreen(true); }
  // машинка проснулась, а мы на замке/зарядке и её не заводили — через 10 с обратно в сон (только стоящую в СТОПе)
  static uint32_t idleOn = 0;
  bool idleCar = (scr == S_LOCK || scr == S_CHARGE || chg) && carOnline() && (!wakeUntil || chg) && !bootWait && car.e == 1 && car.thr == 0 &&
                 (!car.brk || offAsked || chg) &&
                 !car.upd && upState != UP_RUN && scr != S_UPDATE;
  if (!idleCar) idleOn = 0;
  else if (!idleOn) idleOn = now;
  else if (now - idleOn > (chg ? 2000UL : 10000UL)) { idleOn = now; logRefresh(); linkReq(0, "/off"); Serial.println("Машинка не нужна — сон"); }
  if (!chg && scr == S_CHARGE) {
    if (!chgDoneAt) { chgDoneAt = now; lastUse = now; setScreen(true); PLAY(SND_CLICK); }
    else if (now - chgDoneAt > 2500) { chgDoneAt = 0; enterScreen(carOnline() ? S_HOME : S_LOCK); }
  }
  if (chg || scr != S_CHARGE) chgDoneAt = 0;
  // машинки нет на связи 6 с (и не будим) — главный и настройки без неё не нужны: замок с ENGINE START
  static uint32_t offSince = 0;
  if (carOnline() || chg) offSince = 0; else if (!offSince) offSince = now;
  if (carOnline() && scr == S_HOME) offAsked = false;
  if (carOnline()) demoMode = false;                       // машинка появилась — обычный режим
  if (demoMode && !screenOn && now - lastUse > 90000) { demoMode = false; enterScreen(S_LOCK); }   // бросили — на замок (потом сон)
  bool noCarOk = demoMode || scr == S_LOCK || scr == S_CHARGE || scr == S_UPDATE || scr == S_CAL || scr == S_BOOT || scr == S_LANG || scr == S_SETUP || scr == S_ABOUT || scr == S_KEYB || scr == S_NETS;
  if (!noCarOk && offSince && now - offSince > 6000 && !wakeUntil) {
    enterScreen(S_LOCK);
    toast("Машинка не отвечает", 4000);
  }
  wasChg = chg;
  static uint32_t okSince = 0;
  if (scr == S_UPDATE && upState == UP_OK && updTarget == 0) {
    if (!okSince) okSince = now;
    if (now - okSince > 4000 && carOnline() && !car.upd && car.ver[0] != '?') {
      if (updChain) {                                        // теперь дисплей (сам перезапустится); машинка должна стоять в СТОПе
        updChain = false;
        if (car.e && dispOnNet()) { okSince = 0; netInstall(); return; }
        if (car.e && dispNewer()) { updTarget = 1; okSince = 0; enterScreen(S_UPDATE); if (sdFile) runSdUpdate(); return; }
      }
      char t[48]; snprintf(t, sizeof(t), tr("Машинка обновлена: %s"), car.ver);
      nst = 0; enterScreen(S_HOME); toast(t, 4000); okSince = 0;
    }
  } else okSince = 0;
  if (scr == S_CHARGE) chgShown = true;   // с экрана зарядки можно уйти в журнал/обновление — зарядка идёт
  if (!chg) chgShown = false;
  // журнал машинки — в кэш раз в 2 мин, пока стоит (на зарядке её не спросишь)
  static uint32_t logSaved = 0;
  if (carOnline() && car.thr == 0 && car.str == 0 && !phoneDrives() && !car.upd && upState != UP_RUN && now - lastMoveSeen > 10000 &&
      (!logSaved || now - logSaved > 120000)) { logSaved = now; logRefresh(); }
  if (!carOnline()) logSaved = 0;
  // машинка на связи — один раз узнать, что лежит на карте
  if (carOnline() && !sdVerRead && upState != UP_RUN) sdReadVer();
  if (ds.setup != SETUP_DONE && (scr == S_HOME || scr == S_LOCK)) { enterScreen(S_SETUP); setupEnter(); }   // новый или сброшенный дисплей — настройка по шагам
  netsTick();
  netTick();
  touchTick();
  if (screenOn && scr != S_CAL && now - lastF >= (phoneDrives() ? 400 : 40)) { lastF = now; uiRender(); }   // ведёт телефон — экран рисуем редко
}
