// BabyCar · автор matviipng · github.com/matviipng/babycar · GPL-3.0 (имя автора не убирать)
// BabyCar Display v1.0 — экран на CYD (ESP32-2432S028R, 2.8" 320x240)
//
// Что делает:
//  - экран с сенсором: HOME (заряд, состояние, СТАРТ/СТОП), LIGHTS (4 канала, яркость),
//    DRIVE (настройки езды), SYSTEM (проверка колёс, геймпад, обновления, экран);
//  - Wi-Fi "BabyCar" (пароль — в настройках на экране), страница http://192.168.4.1 — то же с телефона;
//  - обновление ОСНОВНОЙ ESP32 по проводу: файл babycar.bin с SD-карты или с телефона;
//  - обновление самого экрана: display.bin с SD-карты или с телефона (логин admin);
//  - видит зарядку АКБ (своё питание прямо от АКБ, делитель 47к/10к на IO35): > 13.2 В — заряжается,
//    экран при зарядке горит всегда;
//  - экран гаснет через 1 мин (настройка), энергосбережение после 1 ч без действий (настройка),
//    просыпается от касания. АКБ ниже 11.8 В — засыпает, чтобы не посадить его.
//  v1.1: экран ILI9341_2 + инверсия + RGB (иначе видно пол-экрана и цвета наоборот);
//    динамик (разъём P4, IO26): звуки СТАРТ/СТОП, геймпад, зарядка, «заряжено», низкий заряд, щелчки;
//    SYSTEM → WHEELS: проверка руля, направление колёс и руля; SYSTEM → CALIBRATE: вольтметры
//    экрана и машинки, скорость при 100%; SYSTEM → SOUND: громкость, щелчки;
//    на зарядке: с какого % начали, сколько уже заряжается, «FULL» когда зарядник перешёл на поддержку.
//
// Сборка: пакет плат "esp32" 3.x, плата "ESP32 Dev Module", схема разделов "Minimal SPIFFS",
//         библиотека LovyanGFX.
//
// Провода к основной ESP32 (разъём CN1 дисплея): IO22 <- D17, IO27 -> D16, GND — GND.
// ИЛИ без CN1 (v1.1.12): P5 (питание): VIN, GND, TX(IO1) -> D16; P3: IO22 <- D17, IO35 — делитель, GND.
//   Выход связи идёт сразу и на IO27, и на IO1 — работают оба варианта. RX(IO3) и IO21 (подсветка!) не трогать.
//   Минус: отладка в USB после старта молчит (IO1 занят связью). Команды из USB по-прежнему принимаются.
// Питание дисплея: 5 В от своей понижайки на VIN разъёма питания (P1). 12 В не подавать!
// Делитель заряда: АКБ+ -> 47к -> IO35 (разъём P3) -> 10к -> GND.
//
// Первый запуск: калибровка сенсора — коснись трёх крестиков (лучше стилусом).
// Сенсор врёт: держи палец на экране при включении — снова калибровка.

#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <Preferences.h>
#include <SPI.h>
#include <SD.h>
#include <MD5Builder.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include "page.h"
#include "lang_web.h"   // словари сайта (tools/i18n.py)
#include "web_page.h"   // сайт «Приборная панель» — тот же, что в 0.9 (tools/embed.py)

struct Note { uint16_t f, ms; };   // звук: частота (0 — пауза), длительность мс

#include "driver/gpio.h"
#include "esp_rom_gpio.h"
#include "soc/gpio_sig_map.h"
#include "trip.h"
#include "about.h"
#define DVERSION "v1.3.41"
#include "fwsig.h"
#include "intro.h"                  // заставки при запуске
FwSig sigCar(SIG_CAR), sigDisp(SIG_DISP);   // v1.3.22: защита от чужой и старой прошивки
FwTag tagCar(TAG_CAR), tagDisp(TAG_DISP);
__attribute__((used)) const char FW_TAG[] = "BCFW|disp|" DVERSION "|";   // подпись этой прошивки
void fwReset() { sigCar.reset(); sigDisp.reset(); tagCar.reset(); tagDisp.reset(); }
void fwFeed(const uint8_t* b, size_t n) { sigCar.feed(b, n); sigDisp.feed(b, n); tagCar.feed(b, n); tagDisp.feed(b, n); }
char fwErr[160];
const char* carVerKnown();   // версия машинки, если знаем
const char* fwCheckCar() { return fwWhyNot(true, sigCar, sigDisp, tagCar, tagDisp, carVerKnown(), fwErr, sizeof(fwErr)); }
const char* fwCheckDisp() { return fwWhyNot(false, sigCar, sigDisp, tagCar, tagDisp, DVERSION, fwErr, sizeof(fwErr)); }
bool fwSniffFile(const char* path) {          // прогнать файл с карты через проверку
  File f = SD.open(path); if (!f) return false;
  static uint8_t b[2048]; fwReset();
  while (f.available()) { size_t n = f.read(b, sizeof(b)); fwFeed(b, n); }
  f.close(); return true;
}

// ================== НАСТРОЙКИ ==================
const char* OTA_USER = "admin";
const int AP_CHANNEL = 6;

const float R_TOP = 47000, R_BOTTOM = 10000;
const float VBAT_CAL  = 1.000;     // поправка: (вольты на мультиметре) / (вольты на экране)
const float CHARGE_V  = 13.2;      // выше — АКБ на зарядке
const float LOW_V     = 11.8;      // ниже (не на зарядке) 1 мин — экран засыпает
const float FULL_V_PEAK = 14.2;    // зарядник дошёл до этого...
const float FULL_V_FLOAT = 13.9;   // ...а потом опустил до поддержки — АКБ заряжен

// ================== ПИНЫ CYD ==================
const int T_CLK = 25, T_MOSI = 32, T_MISO = 39, T_CS = 33, T_IRQ = 36;   // сенсор XPT2046
const int SD_SCK = 18, SD_MISO = 19, SD_MOSI = 23, SD_CS = 5;            // SD-карта
const int LED_R = 4, LED_G = 16, LED_B = 17;                             // RGB светодиод (горит при LOW)
const int LCD_SCK = 14, LCD_MOSI = 13, LCD_MISO = 12, LCD_CS = 15, LCD_DC = 2, LCD_BL = 21;
int linkRx = 22, linkTx = 27;   // провод: RX IO22, TX IO27 (v1.3.10: сам не переставляет)
uint32_t linkGood = 0, linkBytes = 0;
const int SPK = 26;                                                      // динамик (P4), через усилитель
const int PIN_VBAT = 35;
const uint32_t LINK_BAUD = 230400, LINK_FAST = 460800;   // v1.2: связь как сайт по проводу

// ================== ЦВЕТА ==================
const uint32_t C_BG = 0x0B0D12u, C_PANEL = 0x151821u, C_PANEL2 = 0x1C202Bu, C_LINE = 0x2A2F3Du;
const uint32_t C_PINK = 0xFF4FA3u, C_VIOLET = 0x8B5CFFu, C_MINT = 0x38E1C0u, C_AMBER = 0xFFB23Eu;
const uint32_t C_RED = 0xFF4D6Au, C_TXT = 0xEEF1F8u, C_DIM = 0x8A91A5u, C_GREEN = 0x2EE59Du, C_BLUE = 0x4C9DFFu;

const lgfx::GFXfont* F9  = &fonts::FreeSansBold9pt7b;
const lgfx::GFXfont* F12 = &fonts::FreeSansBold12pt7b;
const lgfx::GFXfont* F18 = &fonts::FreeSansBold18pt7b;
const lgfx::GFXfont* F24 = &fonts::FreeSansBold24pt7b;
const auto TD_MC = lgfx::textdatum_t::middle_center;
const auto TD_ML = lgfx::textdatum_t::middle_left;
const auto TD_MR = lgfx::textdatum_t::middle_right;

// ================== ДИСПЛЕЙ ==================
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341_2 p9341;   // альтернативная инициализация — у наших CYD с обычной видно пол-экрана
  lgfx::Panel_ST7789 p7789;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;
public:
  void setup(bool st7789, bool invert) {
    auto b = bus.config();
    b.spi_host = SPI2_HOST;
    b.spi_mode = 0;
    b.freq_write = 40000000;
    b.freq_read = 16000000;
    b.spi_3wire = false;
    b.use_lock = true;
    b.dma_channel = SPI_DMA_CH_AUTO;
    b.pin_sclk = LCD_SCK; b.pin_mosi = LCD_MOSI; b.pin_miso = LCD_MISO; b.pin_dc = LCD_DC;
    bus.config(b);
    lgfx::Panel_Device* p = st7789 ? (lgfx::Panel_Device*)&p7789 : (lgfx::Panel_Device*)&p9341;
    p->setBus(&bus);
    auto pc = p->config();
    pc.pin_cs = LCD_CS; pc.pin_rst = -1; pc.pin_busy = -1;
    pc.panel_width = 240; pc.panel_height = 320;
    pc.offset_x = 0; pc.offset_y = 0; pc.offset_rotation = 0;
    pc.readable = true; pc.invert = invert; pc.rgb_order = false; pc.dlen_16bit = false; pc.bus_shared = false;   // v1.3: с true голубой выходил жёлтым (R и B наоборот)
    p->config(pc);
    auto lc = light.config();
    lc.pin_bl = LCD_BL; lc.invert = false; lc.freq = 12000; lc.pwm_channel = 7;
    light.config(lc);
    p->setLight(&light);
    setPanel(p);
  }
};
LGFX lcd;
LGFX_Sprite spr(&lcd);

// ================== СОСТОЯНИЕ МАШИНКИ (с провода) ==================
const int NK = 59;
const char* CFG_KEYS[NK] = {"max", "cru", "rev", "str", "ast", "acc", "cst", "sht", "shp", "kck",
                            "ldr", "ltl", "lbr", "lth", "lhi", "lhz", "hzm", "lbn", "lbo",
                            "clP", "clA", "clT", "clH", "dsP", "dsA", "dsS", "dsB", "dsT", "dsH", "suP", "suA", "suS", "auT",
                            "lmp", "w0", "w1", "w2", "w3", "w4", "w5", "ctl", "srk", "sst",
                            "smn", "sdz", "cSt", "cRk", "cAs", "dSt", "dRk", "dAs", "uSt", "uRk", "aSt", "aRk", "aAs", "hHc", "hHd", "hHt"};
enum { K_MAX, K_CRU, K_REV, K_STR, K_AST, K_ACC, K_CST, K_SHT, K_SHP, K_KCK,
       K_LDR, K_LTL, K_LBR, K_LTH, K_LHI, K_LHZ, K_HZM, K_LBN, K_LBO,
       K_CLP, K_CLA, K_CLT, K_CLH, K_DSP, K_DSA, K_DSS, K_DSB, K_DST, K_DSH, K_SUP, K_SUA, K_SUS, K_AUT,
       K_LMP, K_W0, K_W1, K_W2, K_W3, K_W4, K_W5, K_CTL, K_SRK, K_SST,
       K_SMN, K_SDZ, K_C_ST, K_C_RK, K_C_AS, K_D_ST, K_D_RK, K_D_AS, K_U_ST, K_U_RK, K_A_ST, K_A_RK, K_A_AS, K_HHC, K_HHD, K_HHT };
struct Car {
  uint32_t lastS = 0;
  int e = 1, a = 0, sup = 0, upd = 0, thr = 0, str = 0, v100 = 0, pct = -1, pad = 0, pb = -1, lt = 0;
  uint32_t up = 0;
  int bad = 0, rst = 0, lastBad = 0;
  char tw = '0';
  char ver[16] = "?";
  bool cfgOk = false;
  int cfg[NK] = {0};
  uint32_t cfgAt[NK] = {0};      // когда меняли на экране — опрос /s не перебивает 2.5 с
  int want[NK];                  // что поставили на экране; -999 — ничего не ждём
  int h = 0, ht = 0, idle = 0, brk = 0;   // горка 1 спуск 2 подъём, сколько осталось, сек без касаний геймпада, тормоз держит
  int rl[4] = {0, 0, 0, 0};      // что горит, %: ДХО, поворотники, габарит/стоп, дальний
} car;
bool carOnline() { return car.lastS && millis() - car.lastS < 1500; }

// ================== НАСТРОЙКИ ЭКРАНА ==================
struct DSet {
  uint8_t scrOff = 1, psave = 2, bright = 3, invert = 0, rot180 = 0, panel = 0, wifi = 1;   // psave не используется (v1.3.10)
  uint8_t vol = 2, click = 1, kmh10 = 50;   // v1.1: громкость 0..3, щелчки, скорость при 100% (десятые км/ч)
  uint16_t vcal = 1000;                     // v1.1: поправка вольтметра экрана, тысячные (1000 = 1.000)
  uint8_t sleepMin = 20;                    // v1.3: машинка сама выключается через N мин без дела (0 — нет)
  uint8_t wifiOffMin = 5;                   // раздача Wi-Fi после «завёл», «выключил» и на зарядке, мин (5..60)
  uint8_t intro = 0;                        // v1.3.26: заставка при запуске (intro.h)
  uint8_t mig = 0;                          // v1.3.27: 1 — раздачу один раз сократили до 5 мин
  uint8_t apAuto = 1;                       // v1.3.28: сам включать раздачу (завёл, выключил, зарядка); 0 — только кнопкой
  uint8_t upAuto = 1;                       // v1.3.28: при запуске искать обновления через домашний Wi-Fi
  uint8_t lang = 255;                       // v1.3.29: 0 русский, 1 украинский, 2 английский, 3 испанский; 255 — не выбран
  uint16_t setup = 0;                       // v1.3.30: шаг первой настройки; 255 — пройдена (uint16_t — чтобы не попасть в выравнивание старой записи)
  int16_t tz = 9999;                        // v1.3.32: часовой пояс с телефона, минуты от UTC; 9999 — не знаем
  uint8_t night = 3;                        // v1.3.32: ночью в этот час проснуться и поискать обновления (24 — полночь, 0 — нет)
} ds;
const uint16_t SETUP_DONE = 255;
const uint32_t SCR_OFF_MS[5] = {30000, 60000, 300000, 600000, 0};
const uint8_t  BRIGHT[4]     = {64, 128, 192, 255};
struct Cal { float ax = 320.0f / 3500, bx = -200 * 320.0f / 3500, ay = 240.0f / 3560, by = -240 * 240.0f / 3560; uint8_t swap = 1, rot = 0, valid = 0; } cal;

Preferences prefs;
#include "own.h"
void saveDs() { prefs.begin("disp", false); prefs.putBytes("ds", &ds, sizeof(ds)); prefs.end(); }
void saveCal() { prefs.begin("disp", false); prefs.putBytes("cal", &cal, sizeof(cal)); prefs.end(); }
void loadPrefs() {
  prefs.begin("disp", true);
  size_t dn = prefs.getBytesLength("ds");
  if (dn > 0 && dn <= sizeof(ds)) prefs.getBytes("ds", &ds, dn);   // старая версия короче — новое по умолчанию
  if (prefs.getBytesLength("cal") == sizeof(cal)) prefs.getBytes("cal", &cal, sizeof(cal));
  bool calOk2 = prefs.getUChar("cal2", 0);
  if (prefs.getUChar("lsw", 0)) { linkRx = 27; linkTx = 22; }
  prefs.end();
  if (!calOk2) {   // v1.1.3: поменялась развёртка экрана — старая калибровка сенсора не годится, один раз крестики
    cal.valid = 0; saveCal();
    prefs.begin("disp", false); prefs.putUChar("cal2", 1); prefs.end();
  }
  ds.scrOff = min<uint8_t>(ds.scrOff, 4); ds.bright = min<uint8_t>(ds.bright, 3);
  ds.panel = min<uint8_t>(ds.panel, 2);
  ds.vol = min<uint8_t>(ds.vol, 3); ds.click = ds.click ? 1 : 0;
  ds.kmh10 = constrain(ds.kmh10, 10, 200);
  ds.sleepMin = min<uint8_t>(ds.sleepMin, 60);
  ds.wifiOffMin = constrain(ds.wifiOffMin, 5, 60);
  if (ds.intro >= INTRO_N) ds.intro = 0;
  if (dn > 0 && dn <= offsetof(DSet, lang)) ds.lang = 0;   // был до переводов — остаётся русский
  if (dn > 0 && dn <= offsetof(DSet, setup)) ds.setup = SETUP_DONE;   // уже настроен раньше
  if (ds.setup > 7) ds.setup = SETUP_DONE;
  if (ds.night > 24) ds.night = 3;
  ds.apAuto = ds.apAuto ? 1 : 0; ds.upAuto = ds.upAuto ? 1 : 0;
  if (ds.mig != 1) { ds.mig = 1; ds.wifiOffMin = 5; saveDs(); }
  if (ds.vcal < 900 || ds.vcal > 1100) ds.vcal = 1000;
}
float fullKmh() { return ds.kmh10 / 10.0f; }

// ================== ЗВУК (динамик на P4) ==================
const Note SND_CLICK[]   = {{2400, 12}};
const Note SND_START[]   = {{523, 90}, {659, 90}, {784, 160}};
const Note SND_STOP[]    = {{784, 90}, {523, 90}, {392, 220}};
const Note SND_CARON[]   = {{660, 80}, {990, 130}};
const Note SND_CAROFF[]  = {{990, 80}, {660, 130}};
const Note SND_PADON[]   = {{880, 60}, {0, 40}, {1320, 100}};
const Note SND_PADOFF[]  = {{1320, 60}, {0, 40}, {660, 140}};
const Note SND_CHG[]     = {{523, 100}, {784, 170}};
const Note SND_FULL[]    = {{523, 130}, {659, 130}, {784, 130}, {1047, 350}};
const Note SND_LOW[]     = {{330, 220}, {0, 120}, {330, 220}, {0, 120}, {330, 350}};
const Note SND_ERR[]     = {{220, 300}};
#define PLAY(x) play(x, sizeof(x) / sizeof(Note))
const uint16_t VOL_DUTY[4] = {0, 24, 112, 512};   // 10 бит (ledcWriteTone ставит 10 бит): громкость скважностью
Note sq[12];
int sqN = 0, sqI = 0;
uint32_t sqNext = 0;
bool sqOn = false;

void soundSetup() { ledcAttachChannel(SPK, 2000, 8, 4); ledcWrite(SPK, 0); }   // канал 4 (свой таймер); подсветка — канал 0
void play(const Note* n, int cnt) {
  if (!ds.vol) return;
  sqN = min(cnt, 12);
  memcpy(sq, n, sqN * sizeof(Note));
  sqI = 0; sqNext = 0; sqOn = true;
}
void soundTick() {
  if (!sqOn || millis() < sqNext) return;
  if (sqI >= sqN) { ledcWrite(SPK, 0); sqOn = false; return; }
  const Note& n = sq[sqI++];
  if (n.f) { ledcWriteTone(SPK, n.f); ledcWrite(SPK, VOL_DUTY[ds.vol]); }
  else ledcWrite(SPK, 0);
  sqNext = millis() + n.ms;
}

// ================== СВЯЗЬ С МАШИНКОЙ ==================
HardwareSerial& Link = Serial1;
// Запуск связи + копия выхода TX на IO1 (контакт TX разъёма питания P5): машинку можно подключить через P5+P3 без CN1.
void linkBegin() {
  Link.begin(LINK_BAUD, SERIAL_8N1, linkRx, linkTx);
}
bool linkBusy = false;            // идёт обновление машинки — строки не разбираем

void linkRaw(const char* payload) {
  if (linkBusy) return;
  uint8_t cs = 0;
  for (const char* p = payload; *p; p++) cs ^= (uint8_t)*p;
  char buf[640];
  snprintf(buf, sizeof(buf), "$%s*%02X\n", payload, cs);
  Link.print(buf);
}
// v1.2: машинка понимает запросы как сайт: "H<id>,/путь?a=1". id 1 — опрос /s, 2..999 — ждём ответ, 0 — без ожидания
void linkReq(int id, const char* path) {
  char b[600];
  snprintf(b, sizeof(b), "H%d,%s", id, path);
  linkRaw(b);
}
void linkSet(const char* key, int v) {   // настройка машинки: /set?key=v
  char b[48]; snprintf(b, sizeof(b), "/set?%s=%d", key, v);
  linkReq(0, b);
}

uint32_t drvAt = 0;                  // v1.3.30: когда телефон последний раз прислал газ/руль
bool phoneDrives() { return drvAt && millis() - drvAt < 1500; }
bool usbLog = false;                 // USB-консоль: печатать строки от машинки (кроме S)
String lastStatus;                   // последний ответ /s (JSON) — отдаём телефону, если свежий
uint32_t lastStatusAt = 0;
int callId = -1, callCode = 0;       // ждём ответ на запрос телефона
bool callDone = false;
String callBody;

// число после "key": в куске JSON [from, to)
bool jnum(const char* from, const char* to, const char* key, float& out) {
  char k[24]; snprintf(k, sizeof(k), "\"%s\":", key);
  const char* p = strstr(from, k);
  if (!p || (to && p >= to)) return false;
  out = atof(p + strlen(k));
  return true;
}
int ji(const char* from, const char* to, const char* key, int def) { float v; return jnum(from, to, key, v) ? (int)lroundf(v) : def; }

void toast(const char* m, uint32_t ms);
void parseStatus(const char* j) {
  const char* cfgAt = strstr(j, "\"cfg\":");
  car.e = ji(j, cfgAt, "e", car.e); car.a = ji(j, cfgAt, "a", 0); car.sup = ji(j, cfgAt, "sup", 0); car.upd = ji(j, cfgAt, "upd", 0);
  car.thr = ji(j, cfgAt, "thr", 0); car.str = ji(j, cfgAt, "str", 0);
  float v = 0; car.v100 = jnum(j, cfgAt, "v", v) ? (int)lroundf(v * 100) : 0;
  car.pct = ji(j, cfgAt, "pct", -1); car.pad = ji(j, cfgAt, "pad", 0); car.pb = ji(j, cfgAt, "pb", -1);
  car.lt = ji(j, cfgAt, "run", 0); car.up = ji(j, cfgAt, "up", 0); car.bad = ji(j, cfgAt, "bad", 0);
  const char* tw = strstr(j, "\"tw\":\""); car.tw = tw ? tw[6] : '0';
  const char* ver = strstr(j, "\"ver\":\"");
  if (ver) { ver += 7; const char* e = strchr(ver, '"'); if (e) { size_t n = min((size_t)(e - ver), sizeof(car.ver) - 1); memcpy(car.ver, ver, n); car.ver[n] = 0; } }
  car.h = ji(j, cfgAt, "h", 0); car.ht = ji(j, cfgAt, "ht", 0); car.idle = ji(j, cfgAt, "id", 0); car.brk = ji(j, cfgAt, "brk", 0);
  const char* rl = strstr(j, "\"rl\":[");
  if (rl) { const char* q = rl + 6; for (int i = 0; i < 4 && q; i++) { car.rl[i] = atoi(q); q = strchr(q, ','); if (q) q++; } }
  else for (int i = 0; i < 4; i++) car.rl[i] = 0;
  if (cfgAt) {
    uint32_t now = millis();
    bool fail = false;
    for (int k = 0; k < NK; k++) {
      if (car.cfgAt[k] && now - car.cfgAt[k] <= 2500) continue;
      int v = ji(cfgAt, nullptr, CFG_KEYS[k], -1);
      if (car.want[k] != -999) { if (v != car.want[k]) fail = true; car.want[k] = -999; }
      car.cfg[k] = v;
    }
    if (fail) toast("Не сохранилось: нет связи", 3500);
    car.cfgOk = true;
  }
  car.lastS = millis();
}

void onCarLine(char* s) {
  if (s[0] == 'R') {                   // ответ на запрос
    int id = atoi(s + 1);
    char* c1 = strchr(s, ',');
    if (!c1) return;
    int code = atoi(c1 + 1);
    char* c2 = strchr(c1 + 1, ',');
    const char* body = c2 ? c2 + 1 : "";
    if (code == 200 && body[0] == '{' && strstr(body, "\"ver\":")) {   // любой ответ со статусом
      parseStatus(body);
      lastStatus = body; lastStatusAt = millis();
    }
    if (id == callId) { callCode = code; callBody = body; callDone = true; }
    return;
  }
  if (usbLog) Serial.printf("<< %s\n", s);
}

// Строка "$текст*XX" — проверить и разобрать. Возвращает true, если строка целая.
bool checkLine(char* line) {
  size_t n = strlen(line);
  char* star = strrchr(line, '*');
  if (n < 5 || line[0] != '$' || !star || strlen(star) != 3) return false;
  uint8_t cs = 0;
  for (char* p = line + 1; p < star; p++) cs ^= (uint8_t)*p;
  if (cs != strtoul(star + 1, nullptr, 16)) return false;
  *star = 0;
  return true;
}

void linkPoll() {
  static char line[6144];
  static size_t n = 0;
  if (linkBusy) return;
  while (Link.available()) {
    char c = Link.read();
    linkBytes++;
    if (c == '$') { n = 0; line[n++] = c; continue; }
    if (c == '\n' || c == '\r') {
      line[n] = 0;
      if (n && checkLine(line)) { linkGood = millis(); onCarLine(line + 1); }
      n = 0;
      continue;
    }
    if (n && n < sizeof(line) - 1) line[n++] = c;
  }
}

// v1.2: опрос состояния 4 раза в секунду, раз в секунду — напряжение АКБ с делителя экрана
float shownV();
int shownPct();
bool dHasDivF();
void linkTick() {
  static uint32_t lastQ = 0, lastV = 0;
  if (linkBusy) return;
  uint32_t now = millis();
  if (now - lastQ >= 250) { lastQ = now; linkReq(1, "/s"); }
  if (now - lastV >= 1000) {
    lastV = now;
    if (dHasDivF()) { char b[24]; snprintf(b, sizeof(b), "V,%d,%d", (int)lroundf(shownV() * 100), shownPct()); linkRaw(b); }
  }
}
void waitSpin(uint32_t t0);   // ui.h: крутилка «жду машинку»
// Запрос телефона: ждём ответ машинки (до ms), пока разбираем всё, что приходит
bool linkCall(const String& path, int& code, String& body, uint32_t ms) {
  static int seq = 2;
  if (linkBusy) return false;
  seq = seq >= 999 ? 2 : seq + 1;
  callId = seq; callDone = false;
  linkReq(callId, path.c_str());
  uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    linkPoll();
    if (callDone) { code = callCode; body = callBody; callId = -1; callBody = String(); return true; }
    waitSpin(t0);
    delay(1);
  }
  callId = -1;
  return false;
}

// ================== ОБНОВЛЕНИЕ МАШИНКИ ПО ПРОВОДУ ==================
uint16_t crc16(const uint8_t* d, size_t n, uint16_t crc = 0xFFFF) {   // CRC-16/CCITT-FALSE
  while (n--) {
    crc ^= (uint16_t)(*d++) << 8;
    for (int i = 0; i < 8; i++) crc = crc & 0x8000 ? (crc << 1) ^ 0x1021 : crc << 1;
  }
  return crc;
}

void drawUpdateProgress();          // ниже
int upPct = 0;                      // 0..100, -1 — размер неизвестен

struct CarUpdater {
  uint16_t seq = 0;
  uint8_t blk[1024];
  size_t fill = 0;
  uint32_t sent = 0, total = 0;
  String err;
  bool active = false;

  bool waitUR(uint32_t ms) {
    char line[160];
    size_t n = 0;
    uint32_t t0 = millis();
    while (millis() - t0 < ms) {
      while (Link.available()) {
        char c = Link.read();
        if (c == '$') { n = 0; line[n++] = c; continue; }
        if (c == '\n') {
          line[n] = 0; n = 0;
          if (!checkLine(line) || strncmp(line, "$UR,", 4)) continue;
          if (line[4] == '1') return true;
          err = String("Машинка: ") + (strlen(line) > 6 ? line + 6 : "отказ");
          return false;
        }
        if (n && n < sizeof(line) - 1) line[n++] = c;
      }
      delay(2);
    }
    err = "Машинка не отвечает";
    return false;
  }

  bool begin(uint32_t size, const String& md5) {
    err = ""; seq = 0; fill = 0; sent = 0; total = size;
    if (!carOnline()) {
      // v1.3.40: сначала просто спросить — машинка могла не спать, а молчать, пока мы читали файл с карты
      // (проверка подписи — несколько секунд без опроса; машинка сама статус не шлёт)
      uint32_t t0 = millis();
      while (!carOnline() && millis() - t0 < 1500) { linkTick(); linkPoll(); delay(5); }
    }
    if (!carOnline()) {                              // спит — будим: шлём WAKE, пока не появится на связи
      uint32_t t0 = millis(), lw = 0;
      while (!carOnline() && millis() - t0 < 6000) {
        if (millis() - lw >= 10) { lw = millis(); Link.print("WAKEWAKEWAKEWAKEWAKEWAKE\n"); }
        linkTick(); linkPoll(); waitSpin(t0); delay(2);
      }
      t0 = millis();
      while (carOnline() && millis() - t0 < 1500) { linkTick(); linkPoll(); delay(5); }   // дать прийти статусу
    }
    if (!carOnline()) { err = "Машинка выключена или нет провода"; return false; }
    if (!car.e) { err = "Сначала СТОП"; return false; }
    while (Link.available()) Link.read();
    char b[80];
    snprintf(b, sizeof(b), "UPD,%u,%s", (unsigned)size, md5.length() == 32 ? md5.c_str() : "-");
    linkRaw(b);
    linkBusy = true;
    active = true;
    if (!waitUR(3000)) { linkBusy = false; active = false; return false; }
    delay(80);
    Link.updateBaudRate(LINK_FAST);
    delay(10);
    while (Link.available()) Link.read();
    return true;
  }

  // Ответ машинки на блок: 'K', 'D', 'F' или 0 (ошибки связи)
  int sendBlock(const uint8_t* d, uint16_t len) {
    uint8_t hdr[5] = {0xA5, (uint8_t)(seq & 0xFF), (uint8_t)(seq >> 8), (uint8_t)(len & 0xFF), (uint8_t)(len >> 8)};
    uint16_t crc = crc16(hdr + 1, 4);
    crc = crc16(d, len, crc);
    uint8_t tail[2] = {(uint8_t)(crc & 0xFF), (uint8_t)(crc >> 8)};
    for (int tries = 0; tries < 8; tries++) {
      while (Link.available()) Link.read();
      Link.write(hdr, 5);
      if (len) Link.write(d, len);
      Link.write(tail, 2);
      uint32_t t0 = millis(), to = len ? 800 : 5000;
      int r = 0;
      while (millis() - t0 < to) {
        if (Link.available()) { r = Link.read(); if (r == 'K' || r == 'D' || r == 'F' || r == 'N') break; r = 0; }
        delay(1);
      }
      if (r == 'K' || r == 'D') { seq++; return r; }
      if (r == 'F') { err = "Машинка не приняла прошивку (файл не тот или испорчен)"; return 'F'; }
    }
    err = "Помехи на проводе, обновление прервано";
    return 0;
  }

  bool write(const uint8_t* d, size_t n) {
    while (n) {
      size_t k = min(n, sizeof(blk) - fill);
      memcpy(blk + fill, d, k);
      fill += k; d += k; n -= k;
      if (fill == sizeof(blk)) {
        if (sendBlock(blk, fill) != 'K') { abort(); return false; }
        sent += fill; fill = 0;
        upPct = total ? (int)(sent * 100ULL / total) : -1;
        drawUpdateProgress();
      }
    }
    return true;
  }

  bool finish() {
    if (fill) {
      if (sendBlock(blk, fill) != 'K') { abort(); return false; }
      sent += fill; fill = 0;
    }
    int r = sendBlock(nullptr, 0);
    if (r != 'D') { if (!err.length()) err = "Машинка не подтвердила"; abort(); return false; }
    Link.updateBaudRate(LINK_BAUD);
    linkBusy = false; active = false;
    car.lastS = 0; car.cfgOk = false; strcpy(car.ver, "?");
    upPct = 100;
    return true;
  }

  void abort() {
    Link.updateBaudRate(LINK_BAUD);
    delay(10);
    while (Link.available()) Link.read();
    linkBusy = false; active = false;
  }
} carUpd;

// ================== СЕНСОР XPT2046 (программный SPI) ==================
uint16_t tpXfer(uint8_t cmd) {
  for (int i = 7; i >= 0; i--) {
    digitalWrite(T_MOSI, (cmd >> i) & 1);
    delayMicroseconds(1);
    digitalWrite(T_CLK, HIGH); delayMicroseconds(1); digitalWrite(T_CLK, LOW);
  }
  digitalWrite(T_MOSI, LOW);
  uint16_t r = 0;
  for (int i = 0; i < 16; i++) {
    digitalWrite(T_CLK, HIGH); delayMicroseconds(1);
    r = (r << 1) | digitalRead(T_MISO);
    digitalWrite(T_CLK, LOW); delayMicroseconds(1);
  }
  return (r >> 3) & 0x0FFF;
}

int best2(int a, int b, int c) {   // среднее двух самых близких
  int ab = abs(a - b), ac = abs(a - c), bc = abs(b - c);
  if (ab <= ac && ab <= bc) return (a + b) / 2;
  if (ac <= ab && ac <= bc) return (a + c) / 2;
  return (b + c) / 2;
}

// rx — канал X (0xD0), ry — канал Y (0x90). false — не нажато.
bool tpRaw(int& rx, int& ry) {
  digitalWrite(T_CS, LOW);
  int z1 = tpXfer(0xB1), z2 = tpXfer(0xC1);
  int z = z1 + 4095 - z2;
  if (z < 350) { tpXfer(0xD0); digitalWrite(T_CS, HIGH); return false; }
  tpXfer(0x91);                                     // первый замер шумный
  int y1 = tpXfer(0x91), x1 = tpXfer(0xD1), y2 = tpXfer(0x91), x2 = tpXfer(0xD1), y3 = tpXfer(0x91), x3 = tpXfer(0xD0);
  digitalWrite(T_CS, HIGH);
  rx = best2(x1, x2, x3);
  ry = best2(y1, y2, y3);
  return true;
}

int fakeX = 0, fakeY = 0;            // USB-консоль: «нажатие» без пальца
uint32_t fakeUntil = 0;
bool tpScreen(int& x, int& y) {
  if (fakeUntil && (int32_t)(fakeUntil - millis()) > 0) { x = fakeX; y = fakeY; return true; }
  int rx, ry;
  if (!tpRaw(rx, ry)) return false;
  float a = cal.swap ? ry : rx, b = cal.swap ? rx : ry;
  x = (int)(cal.ax * a + cal.bx);
  y = (int)(cal.ay * b + cal.by);
  if (cal.rot != ds.rot180) { x = 319 - x; y = 239 - y; }   // повернули экран после калибровки
  x = constrain(x, 0, 319); y = constrain(y, 0, 239);
  return true;
}

// ================== ЗАРЯД АКБ (свой делитель) ==================
float dV = 0;          // вольты, 0 — делителя нет
int dPct = -1;
bool dHasDiv = false;
uint32_t lastMoveSeen = 0;

int chargePercent(float v) {   // свинцовый 12 В, напряжение в покое
  const float volts[] = {11.8, 12.0, 12.2, 12.4, 12.7};
  const int   pct[]   = {0,    25,   50,   75,   100};
  if (v <= volts[0]) return 0;
  for (int i = 1; i < 5; i++)
    if (v <= volts[i])
      return pct[i - 1] + (int)roundf((v - volts[i - 1]) / (volts[i] - volts[i - 1]) * (pct[i] - pct[i - 1]));
  return 100;
}

float readVolts() {
  uint32_t mv = 0;
  for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(PIN_VBAT);
  return mv / 8 / 1000.0f * (R_TOP + R_BOTTOM) / R_BOTTOM * VBAT_CAL * ds.vcal / 1000.0f;
}

// v1.3.15: зарядку узнаём только по напряжению (машинка на зарядке бывает под питанием — по связи нельзя).
// Поставили — напряжение прыгает вверх, сняли — падает. Прыжок ловим за минуту, пока машинка стоит;
// во сне дисплея — сравнением с напряжением перед сном.
RTC_DATA_ATTR bool chgOn = false;    // идёт зарядка
// v1.3.24: человек сказал «снял зарядку» — верим ему 5 мин, что бы ни показывали вольты (после зарядника на АКБ ещё > 14 В)
const uint32_t CHG_USER_MS = 5UL * 60000UL;
uint32_t chgUserAt = 0;
void chargeOff() { chgOn = false; chgUserAt = max(1UL, millis()); Serial.println("Зарядку сняли: кнопка"); }
RTC_DATA_ATTR float sleepV = 0;      // напряжение, когда дисплей уснул
void readDispBat() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < 500) return;
  last = now;
  float v = readVolts();
  if (v < 6.0f) { dHasDiv = false; dV = 0; dPct = -1; return; }
  dHasDiv = true;
  dV = (dV == 0) ? v : dV * 0.8f + v * 0.2f;
  // v1.3.11: на зарядке машинка обесточена. Машинка на связи — значит, под питанием: зарядку сняли.
  // Сняли и снова поставили — зарядник поднимает напряжение: +0.3 В от того, что было, — снова зарядка.
  bool moving = carOnline() && (car.thr != 0 || car.str != 0);
  if (moving) lastMoveSeen = now;
  {
    static float hist[12];                         // раз в 5 с, минута
    static int hn = 0;
    static uint32_t lastH = 0;
    static bool first = true;
    if (first) {                                   // проснулись: сравнить с тем, что было перед сном
      first = false;
      if (sleepV > 6) { if (dV > sleepV + 0.3f) chgOn = true; else if (dV < sleepV - 0.3f) chgOn = false; }
    }
    if (now - lastH >= 5000) {
      lastH = now;
      memmove(hist + 1, hist, sizeof(float) * 11);
      hist[0] = dV; hn = min(hn + 1, 12);
      bool calm = lastMoveSeen == 0 || now - lastMoveSeen > 70000;   // после езды напряжение само подрастает
      if (hn >= 12 && calm) {
        float lo = hist[0], hi = hist[0];
        for (int i = 1; i < 12; i++) { lo = min(lo, hist[i]); hi = max(hi, hist[i]); }
        if (!chgOn && dV - lo >= 0.25f) { chgOn = true; Serial.println("Зарядка: напряжение прыгнуло вверх"); }
        if (chgOn && hi - dV >= 0.25f) { chgOn = false; hn = 1; Serial.println("Зарядку сняли: напряжение упало"); }
      }
    }
    if (dV > 14.0f) chgOn = true;                  // столько АКБ сам не держит — точно зарядник
    if (dV < 12.4f || moving) chgOn = false;
    if (chgUserAt) {
      if (now - chgUserAt < CHG_USER_MS) { chgOn = false; hn = 0; }
      else chgUserAt = 0;
    }
  }
  // на зарядке (и пока на клеммах выше 13.2 В) проценты по вольтам врут — держим последние честные
  if (v > CHARGE_V || dV > CHARGE_V) return;   // не знаем — пусть будет «--», а не выдуманные 100%
  if (dPct < 0 || (!moving && now - lastMoveSeen > 5000)) dPct = chargePercent(dV);
}

bool charging() { return dHasDiv && chgOn; }
bool dHasDivF() { return dHasDiv; }

// Зарядка: с какого % начали, сколько идёт, дошёл ли зарядник до поддержки (= заряжен).
uint32_t chgSince = 0;
int chgFromPct = -1;
float chgPeak = 0;
bool chgFull = false;
bool chgShown = false;              // экран зарядки показан (машинка не ответила на WAKE) — только тогда считаем зарядку
void chargeTrack() {
  static bool was = false;
  bool c = charging() && chgShown;
  if (c && !was) { chgSince = millis(); chgFromPct = dPct; chgPeak = 0; chgFull = false; PLAY(SND_CHG); }
  if (c) {
    chgPeak = max(chgPeak, dV);
    if (!chgFull && chgPeak >= FULL_V_PEAK && dV <= FULL_V_FLOAT && millis() - chgSince > 600000UL) {
      chgFull = true; dPct = 100; PLAY(SND_FULL);
    }
  }
  if (!c && was && chgFull) dPct = 100;
  was = c;
}
float shownV() { return dHasDiv ? dV : (carOnline() ? car.v100 / 100.0f : 0); }
int shownPct() { return dHasDiv ? dPct : (carOnline() ? car.pct : -1); }

// ================== ПИТАНИЕ ЭКРАНА И СОН ==================
RTC_DATA_ATTR char rtcCar[16] = "";       // версия машинки, какой её видели последний раз (для ночной проверки)
RTC_DATA_ATTR int8_t rtcPct = -1;        // последний честный % — переживает сон
RTC_DATA_ATTR uint8_t sleepKind = 0;      // 0 — не спали, 2 — низкий заряд, 3 — выключили (машинка спит)
uint32_t lastUse = 0;                     // касание или событие машинки — экран горит
bool screenOn = true;
bool wifiOn = false;
// v1.3.17: Wi-Fi включается на время: кнопка — 15 мин, завели машинку — 30 мин, выключили машинку или
// поставили на зарядку — 1 ч. Пока телефон подключён — отсчёт стоит. Пока Wi-Fi включён, дисплей не спит.
const uint32_t WIFI_MS = 15UL * 60000UL;
uint32_t wifiKeepUntil = 0;         // когда Wi-Fi выключится
uint32_t wifiSpan = WIFI_MS;        // на сколько включили (телефон подключён — держим полный срок)
uint32_t lowSince = 0;

void ledsOff() {
  for (int p : {LED_R, LED_G, LED_B}) { pinMode(p, OUTPUT); digitalWrite(p, HIGH); }
}

// Подсветка: включается и гаснет плавно (0.6 с), без рывков.
uint8_t blCur = 0, blFrom = 0, blTo = 0;
uint32_t blT0 = 0;
bool blSleeping = false;
void setScreen(bool on) {
  if (on == screenOn) return;
  screenOn = on;
  if (on && blSleeping) { lcd.wakeup(); blSleeping = false; }
  blFrom = blCur; blTo = on ? BRIGHT[ds.bright] : 0; blT0 = millis();
}
void blTick() {
  if (screenOn) blTo = BRIGHT[ds.bright];          // яркость поменяли в настройках — тоже плавно
  float k = (millis() - blT0) / 600.0f;
  if (k > 1) k = 1;
  k = k * k * (3 - 2 * k);
  uint8_t v = blFrom + (int)((blTo - blFrom) * k);
  if (k >= 1) v = blTo;
  if (v != blCur) { lcd.setBrightness(v); blCur = v; }
  if (!screenOn && blCur == 0 && !blSleeping) { lcd.sleep(); blSleeping = true; }
}

// ================== МОИ ПОЕЗДКИ ==================
// Поездка: от первого газа до 5 мин без движения (или машинки нет на связи 30 с). Короче 10 с езды — не пишем.
// Время — с телефона (сайт шлёт /dtime), дальше часы ESP идут сами (и во сне). Скорость и путь — по газу (датчика нет).
const int NTRIP = 60;
Trip trips[NTRIP];
int tripCnt = -1;                         // -1 — ещё не прочитали из памяти
Trip cur;
bool tripOn = false;
uint32_t tripMs0 = 0, tripLastMove = 0;
float tripDist = 0, tripMove = 0;
bool timeOk() { return time(nullptr) > 1700000000; }
void tripsLoad() {
  if (tripCnt >= 0) return;
  prefs.begin("trips", true);
  size_t n = prefs.getBytesLength("t");
  tripCnt = (n % sizeof(Trip) == 0 && n <= sizeof(trips)) ? n / sizeof(Trip) : 0;
  if (tripCnt) prefs.getBytes("t", trips, n);
  prefs.end();
}
void tripsSave() {
  prefs.begin("trips", false);
  if (tripCnt) prefs.putBytes("t", trips, tripCnt * sizeof(Trip)); else prefs.remove("t");
  prefs.end();
}
void tripFill(Trip& t, uint32_t now) {    // текущая поездка → запись
  t = cur;
  t.dur = min<uint32_t>(65535, (tripLastMove - tripMs0) / 1000);
  t.mv = min<uint32_t>(65535, (uint32_t)tripMove);
  t.dist = min<uint32_t>(65535, (uint32_t)(tripDist * 100));          // десятки метров
  t.v1 = shownV() * 100; t.p1 = shownPct();
  if (!t.t0 && timeOk()) t.t0 = time(nullptr) - (now - tripMs0) / 1000;  // время узнали уже в пути
}
void sdLogTrip(const Trip& t);
void tripEnd() {
  if (!tripOn) return;
  tripOn = false;
  if (tripMove < 10) return;
  tripsLoad();
  Trip t; tripFill(t, millis());
  memmove(&trips[1], &trips[0], sizeof(Trip) * min(tripCnt, NTRIP - 1));
  trips[0] = t;
  tripCnt = min(tripCnt + 1, NTRIP);
  tripsSave();
  sdLogTrip(t);
}
void tripTick() {
  static uint32_t last = 0, offSince = 0;
  static bool wasH = false, wasE = true;
  uint32_t now = millis();
  float dt = min(0.5f, (now - last) / 1000.0f); last = now;
  bool on = carOnline();
  bool mv = on && car.thr != 0;
  if (!tripOn && mv) {
    tripOn = true; memset(&cur, 0, sizeof(cur));
    cur.t0 = timeOk() ? time(nullptr) : 0;
    cur.v0 = cur.vmin = shownV() * 100; cur.p0 = shownPct();
    tripMs0 = tripLastMove = now; tripDist = tripMove = 0;
    wasH = car.h; wasE = car.e;
  }
  if (!tripOn) return;
  if (on) {
    offSince = 0;
    float sp = fabsf(car.thr) / 100.0f * fullKmh();
    if (mv) { tripMove += dt; tripLastMove = now; }
    tripDist += sp * dt / 3600.0f;
    cur.vmax = max<uint16_t>(cur.vmax, sp * 10);
    uint16_t v = shownV() * 100;
    if (v > 600 && v < cur.vmin) cur.vmin = v;
    if (car.h && !wasH) cur.hills++;
    if (car.e && !wasE) cur.stops++;
    wasH = car.h; wasE = car.e;
  } else if (!offSince) offSince = now;
  if (now - tripLastMove > 300000UL || (offSince && now - offSince > 30000)) tripEnd();
}
String tripJson(const Trip& t) {
  char b[120];
  snprintf(b, sizeof(b), "[%lu,%u,%u,%u,%u,%u,%u,%u,%d,%d,%u,%u]", (unsigned long)t.t0, t.dur, t.mv, t.dist, t.vmax,
           t.v0, t.v1, t.vmin, t.p0, t.p1, t.hills, t.stops);
  return b;
}

void wifiApply(bool on);
#include "net.h"
void wifiFor(uint32_t ms) { if (netRun) { apWant = ms; return; } wifiSpan = ms; wifiKeepUntil = millis() + ms; wifiApply(true); }   // включить на срок (заново)
void apRestart() {                             // сменили имя или пароль сети — включить заново с тем же временем
  if (!wifiOn || netRun) return;
  int32_t left = wifiKeepUntil - millis();
  wifiApply(false); delay(100); wifiFor(max<int32_t>(left, 5 * 60000));
}
void wifiAuto() { if (ds.apAuto) wifiFor(ds.wifiOffMin * 60000UL); }   // раздача сама — если не выключена в настройках
WebServer server(80);

// v1.3.32: через сколько секунд ночная проверка обновлений; 0 — не надо
time_t localNow() { return time(nullptr) + (ds.tz == 9999 ? 0 : ds.tz * 60L); }
uint32_t nightSecs() {
  if (!ds.night || !homeSsid[0]) return 0;
  if (!timeOk()) return 4 * 3600;                  // часов ещё нет — проснёмся, узнаем время из интернета
  long d = (ds.night % 24) * 3600L - (long)(localNow() % 86400);
  while (d < 900) d += 86400;                      // только что проверяли — до завтра
  return d;
}
void goSleep(uint8_t kind) {
  tripEnd();
  Serial.printf("Сон (%d), будит только касание\n", kind);
  if (wifiOn) { server.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_OFF); }
  lcd.setBrightness(0);
  lcd.sleep();
  pinMode(LCD_BL, OUTPUT); digitalWrite(LCD_BL, LOW);
  ledsOff();
  ledcDetach(SPK); pinMode(SPK, OUTPUT); digitalWrite(SPK, LOW);
  for (int p : {LCD_BL, LED_R, LED_G, LED_B, SPK}) gpio_hold_en((gpio_num_t)p);
  gpio_deep_sleep_hold_en();
  int rx, ry; tpRaw(rx, ry);                       // последняя команда сенсора включает его прерывание
  sleepKind = kind;
  rtcPct = dPct;
  sleepV = dV;
  esp_sleep_enable_ext0_wakeup((gpio_num_t)T_IRQ, 0);
  // во сне будит касание; раз в сутки — таймер, тихо поискать обновления (при разряде — нет)
  if (carVerKnown()[0]) strlcpy(rtcCar, carVerKnown(), sizeof(rtcCar));
  if (uint32_t n = kind == 2 ? 0 : nightSecs()) { esp_sleep_enable_timer_wakeup(n * 1000000ULL); Serial.printf("Ночная проверка через %lu мин\n", (unsigned long)n / 60); }
  Serial.flush();
  esp_deep_sleep_start();
}

#include "ui.h"

// ================== ЭКРАН: ПРИМЕНИТЬ НАСТРОЙКИ ==================
// Тип панели: ID из самого экрана (ST7789 отвечает 85 85 52, ILI9341 — 93 41).
uint32_t readPanelId(uint8_t cmd) {
  pinMode(LCD_CS, OUTPUT); pinMode(LCD_DC, OUTPUT); pinMode(LCD_SCK, OUTPUT); pinMode(LCD_MOSI, OUTPUT); pinMode(LCD_MISO, INPUT);
  digitalWrite(LCD_CS, HIGH); digitalWrite(LCD_SCK, LOW);
  delay(5);
  digitalWrite(LCD_CS, LOW); digitalWrite(LCD_DC, LOW);
  for (int i = 7; i >= 0; i--) { digitalWrite(LCD_MOSI, (cmd >> i) & 1); delayMicroseconds(2); digitalWrite(LCD_SCK, HIGH); delayMicroseconds(2); digitalWrite(LCD_SCK, LOW); }
  digitalWrite(LCD_DC, HIGH);
  uint32_t v = 0;
  for (int i = 0; i < 32; i++) { digitalWrite(LCD_SCK, HIGH); delayMicroseconds(2); v = (v << 1) | digitalRead(LCD_MISO); digitalWrite(LCD_SCK, LOW); delayMicroseconds(2); }
  digitalWrite(LCD_CS, HIGH);
  return v;
}

bool detectST7789() {
  if (ds.panel == 1) return false;
  if (ds.panel == 2) return true;
  uint32_t a = readPanelId(0x04), b = readPanelId(0xD3);
  Serial.printf("Экран: ID 04=%08lX D3=%08lX\n", (unsigned long)a, (unsigned long)b);
  for (int s = 0; s <= 8; s++) if (((b >> s) & 0xFFFF) == 0x9341) return false;
  for (int s = 0; s <= 8; s++) if (((a >> s) & 0xFFFFFF) == 0x858552) return true;
  return false;
}

bool panelST = false;
void applyDisplay() {
  // инверсия: у ST7789 «правильно» — с инверсией, у ILI9341 — без; настройка переворачивает
  lcd.invertDisplay(!ds.invert);   // оба наших экрана нужно инвертировать
  lcd.setRotation(ds.rot180 ? 5 : 7);   // у ILI9341_2 на CYD 1/3 дают зеркало; 7 — то же направление, что 1, без зеркала
  // кадр и так рисуется заново
}

// ================== Wi-Fi И СТРАНИЦА ==================
void sendJson() {
  bool on = carOnline();
  char buf[1600];
  int n = snprintf(buf, sizeof(buf),
    "{\"on\":%d,\"e\":%d,\"a\":%d,\"sup\":%d,\"upd\":%d,\"thr\":%d,\"str\":%d,\"kmh\":%.1f,\"v\":%.2f,\"pct\":%d,\"chg\":%d,"
    "\"pad\":%d,\"pb\":%d,\"lt\":%d,\"up\":%lu,\"bad\":%d,\"rst\":%d,\"lb\":%d,\"tw\":\"%c\",\"ver\":\"%s\",\"dver\":\"%s\","
    "\"ds\":{\"so\":%d,\"br\":%d,\"inv\":%d,\"rot\":%d,\"pan\":%d,\"wifi\":%d}",
    on, on ? car.e : 1, car.a, car.sup, car.upd, on ? car.thr : 0, on ? car.str : 0, on ? fabsf(car.thr) / 100.0f * fullKmh() : 0.0f,
    shownV(), shownPct(), charging(), on ? car.pad : 0, car.pb, car.lt, (unsigned long)car.up, car.bad, constrain(car.rst, 0, 6),
    constrain(car.lastBad, 0, 6), on ? car.tw : '0', car.ver, DVERSION,
    ds.scrOff, ds.bright, ds.invert, ds.rot180, ds.panel, wifiOn);
  if (car.cfgOk) {
    n += snprintf(buf + n, sizeof(buf) - n, ",\"cfg\":{");
    bool first = true;
    for (int k = 0; k < NK; k++) {
      if (car.cfg[k] < 0) continue;
      n += snprintf(buf + n, sizeof(buf) - n, "%s\"%s\":%d", first ? "" : ",", CFG_KEYS[k], car.cfg[k]);
      first = false;
    }
    n += snprintf(buf + n, sizeof(buf) - n, "}");
  }
  snprintf(buf + n, sizeof(buf) - n, "}");
  server.send(200, "application/json", buf);
}

bool needCar() {
  if (carOnline()) return true;
  server.send(503, "text/plain; charset=utf-8", "Машинка выключена");
  return false;
}

bool otaAuth() {
  if (server.authenticate(OTA_USER, otaPass)) return true;
  server.requestAuthentication(BASIC_AUTH, "BabyCar", "Нужен пароль");
  return false;
}

// ---- заливка с телефона ----
bool upOk = false;
String upText;

// v1.3.12: машинки нет на связи (или не в СТОПе) — файл кладём на карту дисплея, при включении предложим
bool upToSd = false;
File upF;
void handleCarUploadSd(HTTPUpload& up) {
  if (up.status == UPLOAD_FILE_START) {
    upOk = false;
    if (!sdOpen()) { upText = "Машинки нет на связи, а карты памяти в дисплее нет — некуда сохранить."; return; }
    SD.remove("/babycar.tmp");
    upF = SD.open("/babycar.tmp", FILE_WRITE);
    upOk = (bool)upF;
    if (!upOk) upText = "Не получилось записать на карту.";
    else { toast("Сохраняю прошивку на карту…", 60000); setScreen(true); lastUse = millis(); }
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (upOk && upF.write(up.buf, up.currentSize) != up.currentSize) { upOk = false; upText = "Карта не записала файл."; }
  } else if (up.status == UPLOAD_FILE_END) {
    if (upF) upF.close();
    char v[16] = "";
    if (upOk) {
      fwSniffFile("/babycar.tmp");
      if (fwCheckCar()) { upOk = false; upText = String(fwErr) + " Старая на карте осталась."; }
      else strlcpy(v, tagCar.ver, sizeof(v));
    }
    if (upOk) {
      SD.remove("/babycar.bin");
      upOk = SD.rename("/babycar.tmp", "/babycar.bin");
      if (upOk) { File f = SD.open("/babycar.ver", FILE_WRITE); if (f) { f.println(v); f.close(); } strlcpy(sdCarVer, v, sizeof(sdCarVer)); updSkip = false; sdVerRead = true; }
      upText = upOk ? String("Сохранено на карту: ") + v + ". Включишь машинку — дисплей предложит обновить (только в СТОПе)."
                    : String("Не получилось переименовать файл на карте.");
    }
    if (!upOk) SD.remove("/babycar.tmp");
    toast(upOk ? "Прошивка машинки на карте" : "Не сохранилось на карту", 4000);
    sdClose();
    if (scr == S_UPDATE) checkSd();
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (upF) upF.close();
    SD.remove("/babycar.tmp"); sdClose();
    upOk = false; upText = "Загрузка прервалась, на карте осталась прежняя прошивка.";
    toast("Загрузка прервалась", 3000);
  }
}

void handleCarUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    upOk = false;
    if (!server.authenticate(OTA_USER, otaPass)) { upText = "Неверный пароль"; upToSd = false; return; }
    upToSd = !(carOnline() && car.e == 1);
  }
  if (upToSd) { handleCarUploadSd(up); return; }
  if (up.status == UPLOAD_FILE_START) {
    updTarget = 0; scr = S_UPDATE; upState = UP_RUN; upPct = -1; strcpy(upMsg, "Обновление с телефона…");
    strcpy(sdInfo, "From phone");
    setScreen(true); lastUse = millis();
    upOk = carUpd.begin(0, "");
    fwReset();
    if (!upOk) { upText = carUpd.err; upState = UP_FAIL; strlcpy(upMsg, "Failed", sizeof(upMsg)); }
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (upOk) { fwFeed(up.buf, up.currentSize); upOk = carUpd.write(up.buf, up.currentSize); if (!upOk) upText = carUpd.err; }
  } else if (up.status == UPLOAD_FILE_END) {
    if (upOk && fwCheckCar()) { carUpd.abort(); upOk = false; upText = fwErr; }
    if (upOk) { upOk = carUpd.finish(); upText = upOk ? "Готово! Машинка перезапускается с новой версией." : carUpd.err; }
    upState = upOk ? UP_OK : UP_FAIL;
    strlcpy(upMsg, upOk ? "Готово! Машинка перезапускается" : (fwErr[0] && upText == fwErr) ? fwErr : "Не вышло — в машинке старая версия", sizeof(upMsg));
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (carUpd.active) carUpd.abort();
    upOk = false; upText = "Загрузка прервалась, прошивка машинки не изменилась.";
    upState = UP_FAIL; strcpy(upMsg, "Upload interrupted");
  }
}

// v1.3.32: «Отложить» — любую прошивку на карту. Чья она, видно по подписи внутри; дисплей предложит её при запуске машинки.
void handleSdUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    upOk = false;
    if (!server.authenticate(OTA_USER, otaPass)) { upText = "Неверный пароль"; return; }
    if (!sdOpen()) { upText = "В дисплее нет карты памяти — отложить нельзя"; return; }
    SD.remove("/up.tmp"); upF = SD.open("/up.tmp", FILE_WRITE);
    upOk = (bool)upF;
    if (!upOk) upText = "Не получилось записать на карту.";
    else { toast("Сохраняю прошивку на карту…", 60000); setScreen(true); lastUse = millis(); }
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (upOk && upF.write(up.buf, up.currentSize) != up.currentSize) { upOk = false; upText = "Карта не записала файл."; }
  } else if (up.status == UPLOAD_FILE_END) {
    if (upF) upF.close();
    if (upOk) {
      fwSniffFile("/up.tmp");
      bool car_ = tagCar.found();
      const char* e = car_ ? fwCheckCar() : fwCheckDisp();
      if (e) { upOk = false; upText = fwErr; }
      else {
        const char* bin = car_ ? "/babycar.bin" : "/display.bin"; const char* vf = car_ ? "/babycar.ver" : "/display.ver";
        const char* v = car_ ? tagCar.ver : tagDisp.ver;
        SD.remove(vf); SD.remove(bin);
        upOk = SD.rename("/up.tmp", bin);
        if (upOk) { File f = SD.open(vf, FILE_WRITE); if (f) { f.println(v); f.close(); } strlcpy(car_ ? sdCarVer : sdDispVer, v, 16); sdVerRead = true; updSkip = false; }
        upText = upOk ? String("Отложено: ") + v : String("Не получилось переименовать файл на карте.");
      }
    }
    if (!upOk) SD.remove("/up.tmp");
    toast(upOk ? "Обновление отложено" : "Не сохранилось на карту", 4000);
    sdClose();
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (upF) upF.close();
    SD.remove("/up.tmp"); sdClose();
    upOk = false; upText = "Загрузка прервалась"; toast("Загрузка прервалась", 3000);
  }
}

void handleDispUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    upOk = false;
    if (!server.authenticate(OTA_USER, otaPass)) { upText = "Неверный пароль"; return; }
    updTarget = 1; scr = S_UPDATE; upState = UP_RUN; upPct = -1; strcpy(upMsg, "Обновление с телефона…");
    strcpy(sdInfo, "From phone");
    setScreen(true);
    upOk = Update.begin(UPDATE_SIZE_UNKNOWN);
    fwReset();
    if (!upOk) upText = String("Ошибка: ") + Update.errorString();
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (upOk) fwFeed(up.buf, up.currentSize);
    if (upOk && Update.write(up.buf, up.currentSize) != up.currentSize) { upText = String("Ошибка записи: ") + Update.errorString(); Update.abort(); upOk = false; }
  } else if (up.status == UPLOAD_FILE_END) {
    if (upOk && fwCheckDisp()) { Update.abort(); upOk = false; upText = fwErr; }
    if (upOk) {
      if (Update.end(true)) upText = "Готово! Экран перезапускается. Через 10 секунд подключись к Wi-Fi BabyCar.";
      else { upText = String("Ошибка: ") + Update.errorString(); upOk = false; }
    }
    upState = upOk ? UP_OK : UP_FAIL;
    strlcpy(upMsg, upOk ? "Готово! Перезапуск…" : upText.c_str(), sizeof(upMsg));
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (upOk) Update.abort();
    upOk = false; upText = "Загрузка прервалась, прошивка экрана не изменилась.";
    upState = UP_FAIL; strcpy(upMsg, "Upload interrupted");
  }
}

String urlEnc(const String& v) {
  String o;
  for (size_t i = 0; i < v.length(); i++) {
    char c = v[i];
    if (isalnum((unsigned char)c) || strchr(",-_.~", c)) o += c;
    else { char b[4]; snprintf(b, sizeof(b), "%%%02X", (uint8_t)c); o += b; }
  }
  return o;
}
// в JSON машинки заменить число у ключа
void jsonSet(String& s, const char* key, const String& val) {
  String k = String("\"") + key + "\":";
  int p = s.indexOf(k);
  if (p < 0) return;
  int a = p + k.length(), e = a;
  while (e < (int)s.length() && s[e] != ',' && s[e] != '}') e++;
  s = s.substring(0, a) + val + s.substring(e);
}
// км/ч и % АКБ считает дисплей — на сайте те же цифры, что на экране
String patchStatus(String s) {
  bool st = s.startsWith("{\"e\":");                 // /s
  bool pins = s.startsWith("{\"v\":");               // /dpins (у машинки делителя нет — вольты с дисплея)
  if (!st && !pins) return s;
  if (st) jsonSet(s, "kmh", String(fabsf(car.thr) / 100.0f * fullKmh(), 1));
  if (dHasDiv) { jsonSet(s, "v", String(shownV(), 2)); jsonSet(s, "pct", String(shownPct())); }
  return s;
}
// Всё, чего нет на экране, — запрос в машинку как есть, её ответ — телефону
void forwardToCar() {
  String req = server.uri();
  int n = 0;
  for (int i = 0; i < server.args(); i++) {
    if (server.argName(i) == "plain") continue;
    req += n++ ? '&' : '?';
    req += urlEnc(server.argName(i)); req += '='; req += urlEnc(server.arg(i));
  }
  if (req == "/s" && lastStatus.length() && millis() - lastStatusAt < 400) { server.send(200, "application/json", patchStatus(lastStatus)); return; }
  if (req == "/s" && !carOnline()) { server.send(503, "text/plain; charset=utf-8", "Машинка не на связи"); return; }
  if (req == "/log" && !carOnline() && logCache[0]) { server.send(200, "application/json", logCache); return; }
  int code = 0; String body;
  if (!linkCall(req, code, body, 3500)) {
    if (req == "/log" && logCache[0]) { server.send(200, "application/json", logCache); return; }
    server.send(503, "text/plain; charset=utf-8", "Машинка не отвечает"); return;
  }
  if (req == "/log" && code == 200) logStore(body);
  bool js = body.length() && (body[0] == '{' || body[0] == '[');
  server.send(code, js ? "application/json" : "text/plain; charset=utf-8", js ? patchStatus(body) : body);
}

void setupServer() {
  server.collectHeaders(nullptr, 0);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/wifioff", [] { server.send(200, "text/plain", "ok"); delay(300); wifiApply(false); });
  // с сайта: дисплей завис по касаниям — перезапуск, крестики, сброс
  server.on("/dtime", [] {                    // часы с телефона (сек UTC)
    uint32_t t = strtoul(server.arg("t").c_str(), nullptr, 10);
    if (t > 1700000000) { timeval tv = {(time_t)t, 0}; settimeofday(&tv, nullptr); }
    if (server.hasArg("tz")) { int z = constrain(server.arg("tz").toInt(), -720, 840); if (z != ds.tz) { ds.tz = z; saveDs(); } }
    server.send(200, "text/plain", "ok");
  });
  server.on("/dtrips", [] {
    tripsLoad();
    if (server.hasArg("clr")) { tripCnt = 0; tripsSave(); }
    String s = "{\"now\":" + String((unsigned long)(timeOk() ? time(nullptr) : 0)) + ",\"cur\":";
    if (tripOn && tripMove >= 1) { Trip t; tripFill(t, millis()); s += tripJson(t); } else s += "null";
    s += ",\"t\":[";
    for (int i = 0; i < tripCnt; i++) { if (i) s += ','; s += tripJson(trips[i]); }
    s += "]}";
    server.send(200, "application/json", s);
  });
  server.on("/dwake", [] {
    lastUse = millis();
    if (server.arg("chg") == "off") chargeOff();       // v1.3.24: на сайте ответили «зарядку снял»
    if (charging()) { server.send(409, "text/plain; charset=utf-8", "Машинка на зарядке — спит, будить нельзя"); return; }
    bool upd = server.hasArg("upd");
    if (upd) webWoke = !carOnline();
    // v1.3.35: «ЗАВЕСТИ» с телефона = ENGINE START на дисплее: экран сразу включается, заставка ждёт машинку столько же (8 с).
    // Раньше ждали 6 с и заставку включали только потом: не успела — на дисплее оставался замок, а машинку через 10 с снова усыпляли.
    if (!upd && (scr == S_LOCK || scr == S_CHARGE)) { setScreen(true); bootStart(); uiRender(); }
    uint32_t t0 = millis(), lw = 0;
    while (!carOnline() && millis() - t0 < 8000) {
      if (millis() - lw >= 10 && !linkBusy) { lw = millis(); Link.print("WAKEWAKEWAKEWAKEWAKEWAKE\n"); }
      linkPoll(); waitSpin(t0); delay(2);
    }
    server.send(carOnline() ? 200 : 503, "text/plain; charset=utf-8", carOnline() ? "Машинка заведена" : "Машинка не отвечает");
  });
  server.on("/doff", [] {
    if (upState == UP_RUN || car.upd || (netRun && netJob == 1)) {   // v1.3.35: посреди обновления не глушим
      server.send(409, "text/plain; charset=utf-8", "Идёт обновление — глушить нельзя"); return;
    }
    webWoke = false;                     // v1.3.20: «Заглушить» с сайта = «Выключить» на дисплее
    if (!carOnline()) { server.send(200, "text/plain; charset=utf-8", "Машинка уже спит"); return; }
    server.send(200, "text/plain; charset=utf-8", "Машинка заглушена");
    carOff();
  });
  server.on("/dinfo", [] {
    String s = "{\"d\":\"" DVERSION "\",\"in\":" + String(ds.intro) + ",\"inn\":[";
    for (int i = 0; i < INTRO_N; i++) { if (i) s += ','; s += '"'; s += INTRO_NAME[i]; s += '"'; }
    server.send(200, "application/json", s + "],\"name\":" + jsonStr(ownName) + ",\"nmax\":" + String(NAME_MAX_CH) +
                ",\"ap\":" + jsonStr(apName) + ",\"setup\":" + String(ds.setup == SETUP_DONE ? 1 : 0) + ",\"home\":" + jsonStr(homeSsid) + ",\"hst\":" + String(homeSt) + ",\"hbusy\":" + String(homeTestAt || (netRun && netJob == 2) ? 1 : 0) + ",\"net\":" + jsonStr(netMsg) +
                ",\"lang\":" + String(ds.lang > 3 ? 2 : ds.lang) + ",\"apa\":" + String(ds.apAuto) + ",\"upa\":" + String(ds.upAuto) + ",\"night\":" + String(ds.night) + ",\"apm\":" + String(ds.wifiOffMin) + "}");
  });
  // v1.3.27: имя на экране, пароль своей сети, домашний Wi-Fi, проверка обновлений. Пароли — только в теле запроса, назад не отдаём.
  server.on("/dname", HTTP_POST, [] {
    char t[sizeof(ownName)];
    if (!nameClean(server.arg("n"), t, sizeof(t))) {
      server.send(400, "text/plain; charset=utf-8", String("Не подходит: до ") + NAME_MAX_CH + " знаков — буквы, цифры, пробел, дефис"); return;
    }
    strlcpy(ownName, t, sizeof(ownName)); ownSave("n", ownName);
    server.send(200, "text/plain; charset=utf-8", String("Имя на экране: ") + ownName);
  });
  server.on("/dpass", HTTP_POST, [] {        // имя и пароль своей сети: что прислали — то и меняем
    char n[33]; strlcpy(n, apName, sizeof(n));
    String w = server.arg("p");
    if (server.arg("s").length() && !ssidClean(server.arg("s"), n)) { server.send(400, "text/plain; charset=utf-8", "Имя сети: до 32 знаков, латиница и цифры"); return; }
    if (w.length() && !passClean(w)) { server.send(400, "text/plain; charset=utf-8", "Не подходит: 8–32 знака, латиница и цифры, без пробелов"); return; }
    apSave(n, w.length() ? w.c_str() : apPass);
    server.send(200, "text/plain; charset=utf-8", "Запомнил. Сейчас Wi-Fi перезапустится, подключись заново");
    delay(700); apRestart();
  });
  server.on("/dscan", [] {                    // список сетей: телефон спрашивает, пока не придёт код 200
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) { server.send(202, "application/json", "[]"); return; }
    if (n < 0 || server.hasArg("new")) { WiFi.mode(WIFI_AP_STA); WiFi.scanNetworks(true); server.send(202, "application/json", "[]"); return; }
    String o = "[";
    for (int i = 0; i < n && i < 20; i++) {
      String q = WiFi.SSID(i); bool dup = q.length() == 0 || q == apName;
      for (int k = 0; k < i && !dup; k++) dup = WiFi.SSID(k) == q;
      if (!dup) { if (o.length() > 1) o += ','; o += jsonStr(q.c_str()); }
    }
    WiFi.scanDelete(); WiFi.mode(WIFI_AP);
    server.send(200, "application/json", o + "]");
  });
  server.on("/dhome", HTTP_POST, [] {
    String q = server.arg("s"), w = server.arg("p");
    if (q.length() > 32 || w.length() > 63 || (w.length() && w.length() < 8)) { server.send(400, "text/plain; charset=utf-8", "Пароль Wi-Fi — от 8 знаков"); return; }
    homeSave(q, w);
    server.send(200, "text/plain; charset=utf-8", q.length() ? "Запомнил. Проверяю, подключается ли…" : "Домашний Wi-Fi забыт");
  });
  server.on("/i18n.js", [] { server.send_P(200, "text/javascript; charset=utf-8", I18N_JS); });
  server.on("/lang.json", [] {                // словарь: выбранный язык (или ?l=uk|en|es|ru)
    String l = server.arg("l");
    int k = l == "ru" ? 0 : l == "uk" ? 1 : l == "en" ? 2 : l == "es" ? 3 : langNow();
    const char* const J[4] = {"{\"l\":\"ru\"}", LANG_UK, LANG_EN, LANG_ES};
    server.send_P(200, "application/json; charset=utf-8", J[k]);
  });
  server.on("/dlang", HTTP_POST, [] {         // язык и для экрана, и для сайта
    int k = server.arg("l").toInt();
    if (k < 0 || k > 3) { server.send(400, "text/plain", "?"); return; }
    ds.lang = k; saveDs();
    if (scr == S_LANG) back();
    server.send(200, "text/plain; charset=utf-8", "Сохранено");
  });
  // v1.3.30: перенос настроек. Дисплей отдаёт своё, настройки машинки сайт берёт из /s. Пароль домашнего Wi-Fi — только с логином.
  server.on("/dexport", [] {
    bool pw = server.arg("pw") == "1";
    if (pw && !otaAuth()) return;
    char b[256];
    snprintf(b, sizeof(b), "{\"scrOff\":%d,\"bright\":%d,\"vol\":%d,\"click\":%d,\"kmh10\":%d,\"sleepMin\":%d,\"wifiMin\":%d,\"apAuto\":%d,\"upAuto\":%d,\"intro\":%d,\"night\":%d,\"lang\":%d",
             ds.scrOff, ds.bright, ds.vol, ds.click, ds.kmh10, ds.sleepMin, ds.wifiOffMin, ds.apAuto, ds.upAuto, ds.intro, ds.night, langNow());
    String s = b;
    s += ",\"name\":" + jsonStr(ownName) + ",\"home\":" + jsonStr(homeSsid);
    if (pw) s += ",\"homePass\":" + jsonStr(homePass);
    server.send(200, "application/json", s + "}");
  });
  server.on("/dimport", HTTP_POST, [] {       // что прислали — то и ставим, лишнее и чужое не трогаем
    auto get = [](const char* k, uint8_t& v, int lo, int hi) { if (server.hasArg(k)) v = constrain((int)server.arg(k).toInt(), lo, hi); };
    get("scrOff", ds.scrOff, 0, 4); get("bright", ds.bright, 0, 3); get("vol", ds.vol, 0, 3); get("click", ds.click, 0, 1);
    get("kmh10", ds.kmh10, 10, 200); get("sleepMin", ds.sleepMin, 0, 60); get("wifiMin", ds.wifiOffMin, 5, 60);
    get("apAuto", ds.apAuto, 0, 1); get("upAuto", ds.upAuto, 0, 1); get("intro", ds.intro, 0, INTRO_N - 1); get("lang", ds.lang, 0, 3); get("night", ds.night, 0, 24);
    saveDs();
    char t[sizeof(ownName)];
    if (server.hasArg("name") && nameClean(server.arg("name"), t, sizeof(t))) { strlcpy(ownName, t, sizeof(ownName)); ownSave("n", ownName); }
    String q = server.arg("home"), w = server.arg("homePass");
    if (q.length() && q.length() <= 32 && server.hasArg("homePass") && w.length() <= 63 && (!w.length() || w.length() >= 8)) homeSave(q, w);
    server.send(200, "text/plain; charset=utf-8", "Сохранено");
  });
  server.on("/dsetup", HTTP_POST, [] {        // первая настройка: done=1 — закончили в телефоне, done=0 — пройти заново
    if (server.arg("done").toInt()) { ds.setup = SETUP_DONE; saveDs(); if (scr == S_SETUP) enterScreen(carOnline() ? S_HOME : S_LOCK); }
    else { ds.setup = 0; saveDs(); setupDid = 0; lastUse = millis(); setScreen(true); enterScreen(S_SETUP); }
    server.send(200, "text/plain; charset=utf-8", "Сохранено");
  });
  server.on("/dfactory", HTTP_POST, [] {      // стереть всё, как новая
    if (carOnline() && !car.e) { server.send(409, "text/plain; charset=utf-8", "Сначала СТОП"); return; }
    server.send(200, "text/plain; charset=utf-8", "Стираю всё. Пароль новой сети BabyCar покажет дисплей");
    delay(500); factoryReset();
  });
  server.on("/dwset", HTTP_POST, [] {         // v1.3.28: выключатели раздачи и проверки обновлений
    if (server.hasArg("ap")) ds.apAuto = server.arg("ap").toInt() ? 1 : 0;
    if (server.hasArg("up")) ds.upAuto = server.arg("up").toInt() ? 1 : 0;
    if (server.hasArg("night")) ds.night = constrain(server.arg("night").toInt(), 0, 24);
    if (server.hasArg("min")) ds.wifiOffMin = constrain(server.arg("min").toInt(), 5, 60);
    saveDs();
    server.send(200, "text/plain; charset=utf-8", "Сохранено");
  });
  server.on("/dcheck", HTTP_POST, [] {
    if (!homeSsid[0]) { server.send(409, "text/plain; charset=utf-8", "Сначала впиши домашний Wi-Fi"); return; }
    server.send(200, "text/plain; charset=utf-8", "Проверяю. Wi-Fi BabyCar пропадёт на минуту, итог — на дисплее");
    netAsk(true);
  });
  server.on("/dintro", [] {                   // v1.3.26: /dintro?n=N — выбрать заставку и показать (на дисплее, а если машинка стоит — и светом)
    ds.intro = constrain(server.arg("n").toInt(), 0, INTRO_N - 1); saveDs();
    bool run = carOnline() && !car.e;
    bool ok = introPreview();
    server.send(200, "text/plain; charset=utf-8", run ? "Выбрано. Покажу при запуске — машинка сейчас не в СТОПе" :
                !ok ? "Выбрано. Покажу при следующем запуске" : carOnline() ? "Выбрано, смотри на машинку" : "Выбрано. Машинка спит — картинка на дисплее");
  });
  server.on("/dreboot", [] { server.send(200, "text/plain", "ok"); delay(400); ESP.restart(); });
  server.on("/dtcal", [] { server.send(200, "text/plain", "ok"); lastUse = millis(); setScreen(true); startCal(); });
  server.on("/dreset", [] {
    server.send(200, "text/plain", "ok"); delay(300);
    prefs.begin("disp", false); prefs.clear(); prefs.end();
    delay(100); ESP.restart();
  });
  // v1.3.30: газ и руль с телефона. Без ожидания машинки: команду — в провод, телефону — последнее состояние.
  server.on("/drv", [] {
    char b[96];
    snprintf(b, sizeof(b), "/drv?c=%lu&t=%d&s=%d", strtoul(server.arg("c").c_str(), nullptr, 10),
             (int)constrain(server.arg("t").toInt(), -100, 100), (int)constrain(server.arg("s").toInt(), -100, 100));
    bool on = carOnline();
    if (on && !linkBusy) { linkReq(0, b); drvAt = millis(); }
    snprintf(b, sizeof(b), "{\"on\":%d,\"e\":%d,\"ctl\":%d,\"thr\":%d,\"h\":%d,\"ht\":%d,\"lt\":%d,\"kmh\":%.1f,\"pct\":%d}",
             on, car.e, car.cfg[K_CTL] == 1, car.thr, car.h, car.ht, car.lt, fabsf(car.thr) / 100.0f * fullKmh(), shownPct());
    server.send(200, "application/json", b);
  });
  server.onNotFound(forwardToCar);
  server.on("/dset", [] {
    bool restart = false;
    if (server.hasArg("so"))  ds.scrOff = constrain(server.arg("so").toInt(), 0, 4);
    if (server.hasArg("br"))  { ds.bright = constrain(server.arg("br").toInt(), 0, 3); }
    if (server.hasArg("inv")) { ds.invert = server.arg("inv").toInt() ? 1 : 0; applyDisplay(); }
    if (server.hasArg("rot")) { ds.rot180 = server.arg("rot").toInt() ? 1 : 0; applyDisplay(); }
    if (server.hasArg("pan")) { ds.panel = constrain(server.arg("pan").toInt(), 0, 2); restart = true; }
    bool wifiOff = server.hasArg("wifi") && server.arg("wifi").toInt() == 0;
    saveDs();
    sendJson();
    if (restart) { delay(300); ESP.restart(); }
    if (wifiOff) { delay(300); wifiApply(false); }
  });
  server.on("/update", HTTP_GET, [] {
    if (!otaAuth()) return;
    String p = FPSTR(UPDATE_PAGE);
    p.replace("%CVER%", carVerKnown()[0] ? car.ver : "неизвестно");
    if (!sdVerRead) sdReadVer();
    p.replace("%SDBTN%", sdNewer() ? String("<button id=\"gsd\" style=\"margin-top:10px;background:#17a26a\">ОБНОВИТЬ С КАРТЫ (") + sdCarVer + ")</button>" : String(""));
    p.replace("%DVER%", DVERSION);
    server.send(200, "text/html", p);
  });
  server.on("/dsdupd", [] {                   // v1.3.21: «Завести и обновить с карты»
    if (!otaAuth()) return;
    if (charging()) { server.send(409, "text/plain; charset=utf-8", "Машинка на зарядке — сначала сними зарядку"); return; }
    lastUse = millis(); setScreen(true);
    bool slept = !carOnline();                // спала — после обновления заглушим обратно
    uint32_t t0 = millis(), lw = 0;
    while (!carOnline() && millis() - t0 < 6000) {
      if (millis() - lw >= 10 && !linkBusy) { lw = millis(); Link.print("WAKEWAKEWAKEWAKEWAKEWAKE\n"); }
      linkPoll(); waitSpin(t0); delay(2);
    }
    t0 = millis();
    while (carOnline() && car.ver[0] == '?' && millis() - t0 < 2000) { linkPoll(); linkTick(); delay(5); }   // узнать версию
    if (!carOnline()) { server.send(503, "text/plain; charset=utf-8", "Машинка не проснулась"); return; }
    if (!car.e) { server.send(409, "text/plain; charset=utf-8", "Машинка не в СТОПе — нажми СТОП"); return; }
    if (!sdNewer()) { server.send(200, "text/plain; charset=utf-8", String("На машинке уже ") + car.ver); return; }
    updSlept = slept; updChain = dispOnSd();
    updTarget = 0; nst = 0; enterScreen(S_UPDATE);
    if (!sdFile) { server.send(500, "text/plain; charset=utf-8", "На карте нет файла"); return; }
    runSdUpdate();
    if (upState != UP_OK) updChain = false;
    server.send(upState == UP_OK ? 200 : 500, "text/plain; charset=utf-8", upMsg);
  });
  server.on("/upinfo", [] {                  // страница обновления: спит ли машинка, едет ли, какие версии, есть ли карта (?sd=1)
    char b[160]; static int sd = -1;
    if (server.hasArg("sd") || sd < 0) { sd = sdOpen(); sdClose(); }
    snprintf(b, sizeof(b), "{\"on\":%d,\"e\":%d,\"chg\":%d,\"sd\":%d,\"cver\":\"%s\",\"dver\":\"%s\"}", carOnline(), car.e, charging(), sd, carVerKnown(), DVERSION);
    server.send(200, "application/json", b);
  });
  server.on("/upsd", HTTP_POST, [] {
    if (!otaAuth()) return;
    server.send(upOk ? 200 : 409, "text/plain; charset=utf-8", upText);
  }, handleSdUpload);
  server.on("/upcar", HTTP_POST, [] {
    if (!otaAuth()) return;
    server.send(upOk ? 200 : 409, "text/plain; charset=utf-8", upText);
  }, handleCarUpload);
  server.on("/updisp", HTTP_POST, [] {
    if (!otaAuth()) return;
    server.send(upOk ? 200 : 409, "text/plain; charset=utf-8", upText);
    if (upOk) { drawUpdateScreen(); updRestart(800); }
  }, handleDispUpload);
}

void wifiApply(bool on) {
  if (netRun) { apWant = on ? (apWant ? apWant : WIFI_MS) : 0; return; }   // радио занято проверкой обновлений — включим после неё
  if (on && !wifiKeepUntil) { wifiSpan = WIFI_MS; wifiKeepUntil = millis() + WIFI_MS; }
  if (!on) wifiKeepUntil = 0;                 // выключили — срок сбросить (включат — отсчёт заново)
  if (on == wifiOn) return;
  if (on) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(apName, apPass, AP_CHANNEL);
    server.begin();
    Serial.println("Wi-Fi: включён, http://192.168.4.1");
  } else {
    server.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    Serial.println("Wi-Fi: выключен");
  }
  wifiOn = on;
}

// v1.3.32: ночная проверка. Экран и машинка спят: подключиться к домашнему Wi-Fi, скачать новое на карту, уснуть до завтра.
// Ставить предложим, когда заведут машинку. Тронули экран — обычный запуск.
void nightCheck() {
  uint8_t kind = sleepKind;
  float v = readVolts();
  int rx, ry;
  if (!(v > 6 && v < 12.0f)) {                     // АКБ почти пуст — не тратим
    sdReadVer();
    strlcpy(netCar, rtcCar[0] ? rtcCar : "v0.0.0", sizeof(netCar));
    if (sdCarVer[0] && verNum(sdCarVer) > verNum(netCar)) strlcpy(netCar, sdCarVer, sizeof(netCar));
    strlcpy(netDisp, dispOnSd() ? sdDispVer : DVERSION, sizeof(netDisp));
    tpRaw(rx, ry);                                 // касание снова тянет прерывание вниз
    netJob = 0; netRun = true;
    if (xTaskCreatePinnedToCore(netTask, "net", 12288, nullptr, 1, nullptr, 0) == pdPASS) {
      uint32_t t0 = millis(); int touch = 0;
      while (!netDone && millis() - t0 < 300000UL) {
        delay(40);
        touch = digitalRead(T_IRQ) == LOW ? touch + 1 : 0;
        if (touch > 2) {                           // кто-то пришёл: «уснуть» с пальцем на экране — сразу проснёмся как от касания
          sleepKind = kind; esp_sleep_enable_ext0_wakeup((gpio_num_t)T_IRQ, 0); esp_deep_sleep_start();
        }
      }
    }
    netRun = false;
  }
  tpRaw(rx, ry);
  sleepKind = kind;
  esp_sleep_enable_ext0_wakeup((gpio_num_t)T_IRQ, 0);
  if (uint32_t n = nightSecs()) esp_sleep_enable_timer_wakeup(n * 1000000ULL);
  Serial.flush();
  esp_deep_sleep_start();
}

// ================== SETUP / LOOP ==================
void setup() {
  Serial.begin(115200);
  Serial.println(FW_TAG);
  esp_sleep_wakeup_cause_t why = esp_sleep_get_wakeup_cause();

  pinMode(T_CLK, OUTPUT); pinMode(T_MOSI, OUTPUT); pinMode(T_CS, OUTPUT); pinMode(T_MISO, INPUT); pinMode(T_IRQ, INPUT);
  digitalWrite(T_CS, HIGH); digitalWrite(T_CLK, LOW);
  analogSetPinAttenuation(PIN_VBAT, ADC_11db);
  pinMode(SPK, OUTPUT); digitalWrite(SPK, LOW);

  Link.setRxBufferSize(2048);
  loadPrefs();
  ownLoad();
  homeLoad();
  if (why == ESP_SLEEP_WAKEUP_TIMER) nightCheck();   // ночь: проверить и спать дальше (сюда уже не вернёмся)
  for (int k = 0; k < NK; k++) car.want[k] = -999;
  for (int p : {LCD_BL, LED_R, LED_G, LED_B, SPK}) gpio_hold_dis((gpio_num_t)p);
  gpio_deep_sleep_hold_dis();
  if (why != ESP_SLEEP_WAKEUP_UNDEFINED) dPct = rtcPct;   // проснулись — % как был до сна
  uint8_t prevKind = sleepKind;
  sleepKind = 0;
  ledsOff();

  panelST = detectST7789();
  Serial.printf("BabyCar Display " DVERSION ", экран %s\n", panelST ? "ST7789" : "ILI9341");
  lcd.setup(panelST, false);
  lcd.init();
  lcd.setBrightness(0); blCur = 0; blFrom = 0; blTo = BRIGHT[ds.bright]; blT0 = millis();   // при старте — плавно из темноты
  applyDisplay();

  soundSetup();
  fontsInit();
  linkBegin();
  setupServer();
  lastUse = millis();
  if (!cal.valid) startCal();
  else if (why == ESP_SLEEP_WAKEUP_EXT0 && prevKind >= 2) enterScreen(S_LOCK);   // машинка выключена — сразу замок
  else if (why == ESP_SLEEP_WAKEUP_EXT0) enterScreen(S_HOME);
  else {
    // v1.3.26: дисплей перезапустился сам (питание, сбой, обновление, кнопка) — машинку НЕ будим.
    // Она на связи — едем дальше как было, спит — замок. Заводит только человек: ENGINE START, «ЗАВЕСТИ» или «Перезапустить».
    prefs.begin("disp", false);
    bool both = prefs.getUChar("rb", 0);
    if (both) prefs.remove("rb");
    if (prefs.getUChar("upoff", 0)) { prefs.remove("upoff"); updSlept = true; }      // обновлялись со спящей машинкой — заглушить, когда отзовётся
    prefs.end();
    if (both) bootStart();                                                       // «Перезапустить» — обе сразу, с заставкой
    else { enterScreen(S_LOCK); bootWait = millis() + 6000; wifiAuto(); }
  }
}

void soundEvents() {
  static bool inited = false;
  static bool wOn = false, wE = true, wPad = false;
  bool on = carOnline(), e = car.e, pd = on && car.pad == 1;
  if (!inited) { inited = millis() > 3000; wOn = on; wE = e; wPad = pd; return; }
  if (on != wOn) PLAY(on ? SND_CARON : SND_CAROFF);
  else if (on && e != wE) PLAY(e ? SND_STOP : SND_START);
  else if (pd != wPad && on) PLAY(pd ? SND_PADON : SND_PADOFF);
  wOn = on; wE = e; wPad = pd;
}

void usbConsole();
void loop() {
  usbConsole();
  linkPoll();
  linkTick();
  readDispBat();
  chargeTrack();
  tripTick();
  soundEvents();
  soundTick();
  if (wifiOn) server.handleClient();
  blTick();

  uint32_t now = millis();
  // Wi-Fi: 15 мин после кнопки; телефон подключён — таймер держим на 15:00
  static uint32_t wifiChk = 0;
  if (!wifiOn) wifiKeepUntil = 0;
  else if (now - wifiChk >= 1000) {
    wifiChk = now;
    if (!wifiKeepUntil || WiFi.softAPgetStationNum() > 0) wifiKeepUntil = now + wifiSpan;
    if ((int32_t)(now - wifiKeepUntil) >= 0) { wifiApply(false); Serial.println("Wi-Fi: 15 мин прошло"); }
  }
  {   // v1.3.36: ведёт телефон — без Wi-Fi ехать нечем: раздача не гаснет, пока машинка на связи; переключили — подсказать, куда заходить
    static bool wasPh = false;
    bool ph = carOnline() && car.cfg[K_CTL] == 1;
    if (ph && !wifiOn) wifiFor(30UL * 60000UL);
    else if (ph) wifiKeepUntil = now + wifiSpan;
    if (ph && !wasPh) { char t[96]; snprintf(t, sizeof(t), tr("Телефон: сеть %s, 192.168.4.1"), apName); toast(t, 6000); }
    wasPh = ph;
  }
  // события машинки будят экран (кроме замка)
  static uint32_t lastSig = 0;
  H sig; sig << carOnline() << car.e << car.pad << car.a << car.sup << car.h << car.upd << charging();
  bool running = carOnline() && !car.e;
  // экран под капотом: на ходу не включаем, события машинки будят только когда она стоит в СТОПе
  if (sig.h != lastSig) { lastSig = sig.h; if (scr != S_LOCK && !running) { lastUse = now; setScreen(true); } }

  bool chg = charging();
  bool busy = upState == UP_RUN || scr == S_CAL || scr == S_BOOT || scr == S_WCAL || scr == S_LCAL;
  uint32_t off = scr == S_LOCK ? 30000 : scr == S_CHARGE || scr == S_SETUP || scr == S_KEYB || scr == S_NETS ? 600000 : SCR_OFF_MS[ds.scrOff];   // зарядка: 10 мин
  setScreen(busy || off == 0 || now - lastUse < off);   // на ходу сам не горит — только касание
  // машинка без дела ds.sleepMin минут (геймпад не трогали, экран не трогали, стоит) — выключить
  bool svc = scr == S_UPDATE || scr == S_CAL || scr == S_WCAL || scr == S_LCAL || scr == S_BOOT || scr == S_LOCK || scr == S_CHARGE || scr == S_SETUP || scr == S_KEYB || scr == S_NETS;
  if (ds.sleepMin && !svc && carOnline() && car.thr == 0 && !car.upd &&
      now - lastUse > ds.sleepMin * 60000UL && car.idle >= (int)ds.sleepMin * 60) carOff();
  // замок погас — дисплей спит, тап разбудит
  bool phoneHold = wifiOn || netRun || netPend;                        // Wi-Fi включён или качаем обновление — не спать
  if ((scr == S_LOCK || scr == S_SETUP || scr == S_KEYB || scr == S_NETS) && !screenOn && now - lastUse > (scr == S_LOCK ? 90000 : 660000) && !phoneHold) goSleep(3);
  // под нагрузкой напряжение проседает — считаем только когда машинка 10 с стоит
  if (dHasDiv && !chg && dV < LOW_V && now - lastMoveSeen > 10000) {
    if (!lowSince) { lowSince = now; toast("АКБ разряжен — скоро сон", 10000); setScreen(true); lastUse = now; PLAY(SND_LOW); }
    if (now - lowSince > 60000) {                     // v1.3.10: спят оба — сначала машинка
      if (carOnline()) { logRefresh(); int c; String b; linkCall("/off", c, b, 600); }
      goSleep(2);
    }
  } else lowSince = 0;

  uiTick();
  delay(1);
}

// USB-консоль для проверки с компа (строки):
//   ?            — состояние экрана и машинки
//   tap X Y [ms] — «нажать» в точку экрана (по умолчанию 150 мс)
//   > ТЕКСТ      — отправить машинке как есть (STOP, ARM, SET,max,40 ...)
//   log          — печатать строки от машинки
void usbConsole() {
  static char b[320];
  static size_t n = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\r') continue;
    if (ch != '\n') { if (n < sizeof(b) - 1) b[n++] = ch; continue; }
    b[n] = 0; n = 0;
    if (!b[0]) continue;
    if (!strcmp(b, "log")) { usbLog = !usbLog; Serial.printf("log %d\n", usbLog); }
    else if (!strcmp(b, "wires")) {
      // диагностика провода: уровни и «шевеление» на IO22 / IO27 (машинка шлёт S 5 раз/с)
      linkBusy = true;
      Link.end();
      for (int pin : {22, 27, 35}) {
        gpio_reset_pin((gpio_num_t)pin);
        int lo = -1, hi = -1;
        if (pin != 35) { pinMode(pin, INPUT_PULLDOWN); delay(5); lo = digitalRead(pin); pinMode(pin, INPUT_PULLUP); delay(5); hi = digitalRead(pin); }
        pinMode(pin, INPUT);
        int lows = 0, edges = 0, prev = digitalRead(pin);
        uint32_t t0 = micros();
        while (micros() - t0 < 1000000) { int v = digitalRead(pin); lows += !v; edges += v != prev; prev = v; }
        Serial.printf("wires IO%d: pulldown=%d pullup=%d lows=%d edges=%d\n", pin, lo, hi, lows, edges);
      }
      linkBegin();
      linkBusy = false;
    }
    else if (!strcmp(b, "skipcal")) { if (scr == S_CAL) enterScreen(S_HOME); Serial.println("skipcal (калибровка не сохранена)"); }
    else if (!strncmp(b, "goto ", 5)) { int sc = 0; sscanf(b + 5, "%d", &sc); enterScreen((Scr)constrain(sc, 0, (int)S_CAL - 1)); Serial.printf("goto %d\n", (int)scr); }
    else if (!strcmp(b, "fps")) Serial.printf("кадр %u мс, полоса %d, свободно %u\n", (unsigned)frameMs, (int)spr.height(), (unsigned)ESP.getFreeHeap());
    else if (!strncmp(b, "tap ", 4)) {
      int x = 0, y = 0, ms = 150;
      if (sscanf(b + 4, "%d %d %d", &x, &y, &ms) >= 2) {
        fakeX = constrain(x, 0, 319); fakeY = constrain(y, 0, 239); fakeUntil = millis() + constrain(ms, 40, 15000);
        Serial.printf("tap %d,%d %dms zone=%d\n", fakeX, fakeY, ms, uiHit(fakeX, fakeY));
      }
    }
    else if (b[0] == '<') { char* p = b + 1; while (*p == ' ') p++; Serial.printf("<< (fake) %s\n", p); onCarLine(p); }
    else if (b[0] == '>') { const char* p = b + 1; while (*p == ' ') p++; linkReq(0, p); Serial.printf(">> %s\n", p); }
    else if (!strcmp(b, "?")) {
      Serial.printf("DISP scr=%d page=%d screenOn=%d cal=%d toast=\"%s\" dV=%.2f dPct=%d chg=%d chgFrom=%d full=%d vol=%u click=%u kmh10=%u vcal=%u\n",
        (int)scr, page, screenOn, cal.valid, millis() < toastUntil ? toastMsg : "", dV, dPct, charging(), chgFromPct, chgFull,
        ds.vol, ds.click, ds.kmh10, ds.vcal);
      Serial.printf("CAR on=%d ver=%s e=%d a=%d sup=%d upd=%d thr=%d str=%d v=%.2f pct=%d pad=%d tw=%c cfgOk=%d\nCFG",
        carOnline(), car.ver, car.e, car.a, car.sup, car.upd, car.thr, car.str, car.v100 / 100.0f, car.pct, car.pad, car.tw, car.cfgOk);
      for (int k = 0; k < NK; k++) Serial.printf(" %s=%d", CFG_KEYS[k], car.cfg[k]);
      Serial.println();
      Serial.printf("LINK rx=IO%d tx=IO%d bytes=%lu good=%ld ms ago\n", linkRx, linkTx, (unsigned long)linkBytes,
        linkGood ? (long)(millis() - linkGood) : -1L);
    }
  }
}
