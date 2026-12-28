// BabyCar · автор matviipng · github.com/matviipng/babycar · GPL-3.0 (имя автора не убирать)
// BabyCar v0.9 — родительское управление детской машинкой
// ESP32 + 3x BTS7960. Едем с геймпада DualSense (Bluetooth), телефон — настройки по Wi-Fi.
//
// Сборка: пакет плат "esp32_bluepad32" 4.1.0, плата "ESP32 Dev Module",
//         схема разделов "Minimal SPIFFS" (нужна для обновления по Wi-Fi).
//
// Геймпад:  R2 — газ вперёд (плавно)      L2 — назад; если едем вперёд — сначала резкий тормоз
//           левый стик — руль             △ — автопилот вкл/выкл
//           Options — СТАРТ / СТОП (в режиме — выход в обычный СТАРТ), L1 — резкий тормоз
//           □ подержать 2 с — Wi-Fi вкл/выкл (подсветка мигнёт фиолетовым)
//           ↑ подержать 3 с — SUPER SPEED вкл/выкл (только для пустой машинки: увезти её быстро)
//           ↑ — помощь на ПОДЪЁМЕ (мигает красным, 30 с)   ↓ — помощь на СПУСКЕ (мигает зелёным, 90 с)
//           → — ДХО → ДХО+фары → выкл, подержать 1 с — дальний;  ← — аварийка, подержать 1 с — весь свет выкл
// SUPER SPEED: скорость и задний ход 100%, разгон 1 с, руль сразу на полную, помощь в повороте 50%.
//   Не сохраняется: после перезапуска или потери геймпада выключен. Подсветка часто мигает
//   зелёным (в СТОПе — красным).
// Подсветка: красная — СТОП, зелёная — готов/едет, синяя — автопилот; Wi-Fi включён — раз в 2 с мигает фиолетовым.
// Лампочки внизу — заряд АКБ машинки. СТОП (Options, телефон, потеря геймпада) — торможение моторами, не накатом.
//
// Wi-Fi и Bluetooth делят одну антенну. Поэтому Wi-Fi включён только когда нужен:
//  - кнопкой □ (2 с);
//  - сам, если геймпад не подключён 30 с (или ещё не привязан).
// Пока заливается прошивка, геймпад отключается, чтобы эфир был свободен.

#include <Bluepad32.h>
#include "driver/gpio.h"
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <Preferences.h>
#include <esp_coexist.h>
#include <esp_wifi.h>
#include <esp_system.h>
#include <esp_core_dump.h>

#ifdef DISPLAY_LINK                       // сборка «машинка с дисплеем» (tools/build.sh car): без Wi-Fi, связь по проводу
#define VERSION "v1.2.31"
#else
#define VERSION "v0.9.31"
#endif

// ================== НАСТРОЙКИ, КОТОРЫЕ НЕ МЕНЯЮТСЯ С ТЕЛЕФОНА ==================
// Пароли: положи рядом файл private.h с MY_AP_PASS и MY_OTA_PASS. Без него — как ниже: ПОМЕНЯЙ, если собираешь без дисплея.
// (В сборке с дисплеем у машинки Wi-Fi нет, эти пароли не нужны.)
#if !defined(PUBLIC_BUILD) && __has_include("private.h")
#include "private.h"
#endif
#ifndef MY_AP_PASS
#define MY_AP_PASS "change-me-1234"     // пароль Wi-Fi, минимум 8 символов
#endif
#ifndef MY_OTA_PASS
#define MY_OTA_PASS "change-me-1234"    // пароль страницы обновления прошивки
#endif
const char* AP_SSID  = "BabyCar";
const char* AP_PASS  = MY_AP_PASS;
const char* OTA_USER = "admin";
const char* OTA_PASS = MY_OTA_PASS;

const float SPEED_LIMIT_MAX = 1.00;      // потолок скорости, выше не выставить даже с телефона
const float AUTO_LIMIT_MAX  = 0.60;      // потолок автопилота
const float BRAKE_PER_S     = 0.6;       // тормоз L2 на ходу вперёд, курок чуть-чуть: 100% -> 0 за 1.7 с
const float BRAKE_HARD_PER_S = 4.0;      // v0.9.12: L2 до упора — добавка: 100% -> 0 за 0.2 с (сила тормоза растёт с нажатием)
const float L1_BRAKE_PER_S  = 2.5;       // v0.9.13: L1 — резкий тормоз в любую сторону: 100% -> 0 за 0.4 с, газ не работает (без СТОПа)
const float SMOOTH_S        = 0.60;      // сглаживание газа при разгоне: убирает рывок на старте (было 0.35)
const float KICK_FADE       = 0.06;      // «старт моторов» подмешивается плавно, пока газ растёт от 0 до 6% (раньше — скачком)
const float KICK_RISE_S     = 1.2;       // v1.2.29: с места порог набирается за 1.2 с (как софт-старт), а не за полсекунды
const float KICK_RISE_HILL  = 0.4;       // на ПОДЪЁМЕ и в SUPER — быстрее, чтобы не скатывалась назад
float kickG = 0;                         // доля порога сейчас: 0 стоим → 1 поехали
const float STEER_STILL_THR = 0.03;      // машина стоит (газ < 3%) — руль с силой «на месте» (cfg.sSt) вместо «Сила руля»
const float REV_ACCEL_K     = 1.5;       // назад разгон в 1.5 раза дольше, чем вперёд
const uint32_t PAD_TIMEOUT_MS = 500;     // нет данных от геймпада 0.5 с -> сразу СТОП с торможением
// v1.2.26: управление с телефона (cfg.ctl = 1). Телефон шлёт /drv 10 раз в секунду; пропал — сначала отпустить газ, потом СТОП с тормозом
const uint32_t PHONE_SOFT_MS = 300, PHONE_STOP_MS = 600;
const float PHONE_MAX = 0.50, PHONE_MAX_CLIMB = 0.60;   // потолок газа с телефона (Wi-Fi медленнее геймпада); SUPER и автопилота нет
const uint32_t BRAKE_HOLD_MS  = 600000;  // v0.9.12: после СТОПа моторы держат тормоз 10 мин (было 3 с — на горке катилась).
                                         // Отпустить раньше: ✕ на геймпаде в СТОПе или кнопка на телефоне.
const float TRIG_DEAD  = 0.04;           // мёртвая зона курков
// мёртвая зона стика руля — настройка cfg.sDz (v1.2.31, было 0.12)
const float FULL_SPEED_KMH = 5.0;        // скорость при 100% газа — замерь и впиши свою
const int AP_CHANNEL = 6;                // постоянный канал Wi-Fi
const uint32_t WIFI_HOLD_MS = 2000;      // сколько держать □, чтобы включить/выключить Wi-Fi
const uint32_t WIFI_AUTO_MS = 30000;     // геймпада нет столько — Wi-Fi включается сам
const uint32_t OTA_QUIET_MS = 300000;    // открыл страницу обновления и ничего не залил — через 5 мин геймпад снова можно
const uint32_t SUPER_HOLD_MS = 5000;     // v0.9.13: держать ↑ 5 с — SUPER SPEED вкл/выкл
const uint32_t HIGH_HOLD_MS = 2000;      // v0.9.13: держать R1 2 с — дальний вкл/выкл (коротко — моргнуть)
const float SUPER_ACCEL_S  = 1.0;        // SUPER: разгон до 100% за 1 с
const float SUPER_ASSIST   = 0.50;       // SUPER: помощь в повороте (максимум, как на странице)
// Помощь на горке (v0.9.10), крестовина: ↑ ПОДЪЁМ, ↓ СПУСК. Датчиков нет — меняем пределы и плавность.
// В обоих режимах: задний ход не урезан (горку можно и задом), мигают аварийки,
// режим сам выключается по таймеру. Вкл — 2 коротких вибро, выкл (и сам) — 1 длинная.
const float DESCENT_K       = 0.50;      // СПУСК: потолок скорости вдвое ниже
const float DESCENT_ACCEL_S = 8.0;       // СПУСК: с нуля, без порога «старт моторов», до потолка за 8 с
const float DESCENT_STOP_S  = 1.0;       // СПУСК: отпустил газ — до нуля за 1 с (было 1.5), дальше держит тормоз моторами
const float DESCENT_BACK_S  = 1.5;       // v0.9.12: СПУСК, задний ход (держать машинку на горке) — до потолка за 1.5 с, а не 8
const uint32_t DESCENT_MS   = 90000;     // СПУСК сам выключится через 90 с
const float CLIMB_K         = 2.00;      // ПОДЪЁМ: потолок вдвое выше обычного...
const float CLIMB_MIN       = 0.60;      //         ...но не меньше 60%
const float CLIMB_MAX       = 0.85;      //         ...и не больше 85%
const float CLIMB_ACCEL_S   = 5.0;       // ПОДЪЁМ: до потолка за 5 с — сильно, но не резко
const uint32_t CLIMB_MS     = 30000;     // ПОДЪЁМ сам выключится через 30 с (моторы не перегреются)

// Делитель напряжения: АКБ+ (после автомата) -> R_TOP -> GPIO34 -> R_BOTTOM -> GND
const float R_TOP    = 47000;
const float R_BOTTOM = 10000;
const float VBAT_CAL = 1.000;            // поправка: (вольты на мультиметре) / (вольты в пульте)
const int   LOW_BAT_PCT  = 20;           // ниже — вибрация-предупреждение
const int   EMPTY_BAT_PCT = 10;          // ниже — скорость вдвое меньше, чтобы не убить АКБ

// ================== ПИНЫ (v0.9.3: та же распиновка, что у линии v1) ==================
// ЛЕВАЯ сторона платы (EN, VP, VN, D34, D35, D32, D33, D25, D26, D27, D14, D12, D13, GND, VIN) — только моторы и АКБ.
// ПРАВАЯ сторона (D23, D22, TX0, RX0, D21, D19, D18, D5, TX2, RX2, D4, D2, D15, GND, 3V3) — свет и дисплей.
const int PIN_EN = 4;                    // R_EN + L_EN всех трёх драйверов (+ резистор 10к на GND)
// Три пары проводов к драйверам (RPWM, LPWM): пара 0 = D26/D25, пара 1 = D33/D32, пара 2 = D14/D27 (подряд по колодке от D14; D12, D13 не трогать). EN — D4, рядом с 3V3/GND на другой стороне.
// Какая пара чья и в какую сторону — «калибровка управления» (192.168.4.1/motors).
const int MP[6] = {26, 25, 33, 32, 14, 27};
int L_FWD = 26, L_REV = 25;              // левый задний мотор: вперёд, назад  (назначает applyMap)
int R_FWD = 33, R_REV = 32;              // правый задний мотор
int S_RGT = 14, S_LFT = 27;              // мотор руля: вправо, влево
const int PIN_VBAT = 34;                 // середина делителя
// Свет: 4 модуля ANMBEST D4184, на их вход TRIG/PWM. Лента 12 В — на выход модуля.
// Выходы 1..4: D23, D19, D21, D22. Какой выход какая роль — «калибровка света» (192.168.4.1/lights).
const int LIGHT_PINS[4] = {23, 19, 21, 22};
enum { LT_DRL = 1, LT_HAZ = 2, LT_HIGH = 8 };    // ДХО, поворотники (аварийка), ВЕСЬ СВЕТ на 100%, дальний
// Роли выходов: 0 ДХО (ленты спереди), 1 поворотники, 2 габарит сзади, 3 дальний (2 лампы спереди)
const int LIGHT_CH0 = 8;                 // каналы ШИМ 8..11 = роли (моторы заняли 0..5)
const int LIGHT_FREQ = 1000;             // 1 кГц, 8 бит — яркость без мерцания
const uint32_t LIGHT_HOLD_MS = 1000;     // «подержать» на крестовине
const uint32_t HAZ_HALF_MS = 400;        // аварийка: 0.4 с горит, 0.4 с нет
// v0.9.13: габарит сзади (роль «фары+задние»), % от общей яркости
const uint32_t AUTO_HAZ_OFF_MS = 5000;   // тронули геймпад — через 5 с аварийка сама гаснет
// Свободны: D13 (RTC — под пробуждение от дисплея), D18 (адресная лента), D5, D2, D15, D12, D35. D15/D2 — strapping, под EN не брать

const int PWM_FREQ = 20000, PWM_RES = 10, PWM_MAX = 1023;

// ================== НАСТРОЙКИ С ТЕЛЕФОНА (хранятся в ESP32) ==================
struct Config {
  uint8_t maxSpd = 30;   // макс. скорость, %                      10..100
  uint8_t cruise = 30;   // скорость автопилота, %                 10..60
  uint8_t rev    = 50;   // задний ход, % от переднего             30..100
  uint8_t steer  = 80;   // сила руля, %                           30..100
  uint8_t assist = 25;   // помощь в повороте, %                   0..50
  uint8_t accel  = 20;   // разгон до макс., десятые секунды       10..60
  uint8_t coast  = 20;   // плавная остановка, десятые секунды     5..50
  uint8_t holdT  = 30;   // защита руля: через сколько, десятые с  10..60
  uint8_t holdP  = 50;   // защита руля: сила в упоре, %           20..80
  uint8_t kick   = 15;   // старт моторов: ниже этого % колёса не крутятся  0..40
  uint8_t swap   = 0;    // не используется с v1.2.22 (было «Поменять колёса»; направление — только калибровкой)
  uint8_t light  = 100;  // не используется (яркость по ролям)
  uint8_t pL     = 0;    // карта моторов: пара*2 + (1 = наоборот). Левое колесо (v0.9.2)
  uint8_t pR     = 2;    // правое колесо
  uint8_t pS     = 4;    // руль (без «наоборот» первый провод пары = вправо)
  uint8_t lMap   = 228;  // калибровка света: роль r -> выход (lMap >> 2r) & 3   (v0.9.3)
  // карта проводов (v0.9.5): какой провод MP[0..5] у каждой роли. Заменяет pL/pR/pS.
  uint8_t wLF = 0, wLR = 1, wRF = 2, wRR = 3, wSR = 4, wSL = 5;   // левое вперёд/назад, правое вперёд/назад, руль вправо/влево
  // новые поля — только в конец: старые сохранённые настройки читаются как есть, новые берут умолчание
  // v0.9.14: яркость по ролям, % (общая «light» больше не используется) и авто-аварийка
  uint8_t bDrl = 35, bTail = 20, bBrake = 50, bTailHi = 75, bHigh = 100, bHaz = 100;
  uint8_t hazMin = 5;    // стоим столько минут — аварийка сама (0 — выкл)
  // v0.9.15: задержки стоп-сигнала, десятые доли секунды
  uint8_t brkOn = 20, brkOff = 0;   // ярче через 0.5 с после «отпустил газ / стоим», тусклее через 1.5 с после газа
  // v0.9.21: параметры режимов — были константы
  uint8_t clP = 60, clA = 50, clT = 30, clH = 1;             // ПОДЪЁМ: потолок %, разгон (десятые с), сам выкл (с), аварийка
  uint8_t dsP = 50, dsA = 80, dsS = 10, dsB = 15, dsT = 90, dsH = 1;   // СПУСК: % от обычного, разгон, остановка, назад (десятые с), выкл (с), аварийка
  uint8_t suP = 100, suA = 10, suS = 50;                     // SUPER: потолок %, разгон (десятые с), помощь в повороте %
  uint8_t auT = 0;                                           // автопилот сам выкл через, мин (0 — нет)
  uint8_t ctl = 0;                                           // v1.2.26: чем управляем — 0 геймпад, 1 телефон
  uint8_t sRk = 6, sSt = 100;                                // v1.2.31: резкость руля 0..10 (0 — набор 1 с, 10 — сразу), сила руля на месте %
  uint8_t sMn = 30, sDz = 12;                                // сила руля с малого наклона стика %, мёртвая зона стика %
  // руль в режимах: сила %, резкость 0..10, помощь в повороте % (у SUPER помощь — suS)
  uint8_t cSt = 80, cRk = 6, cAs = 25;                       // ПОДЪЁМ
  uint8_t dSt = 80, dRk = 6, dAs = 25;                       // СПУСК
  uint8_t uSt = 100, uRk = 10;                               // SUPER
  uint8_t aSt = 80, aRk = 6, aAs = 25;                       // АВТОПИЛОТ
  uint8_t hHc = 12, hHd = 10, hHt = 20;                      // удержание на горке: ПОДЪЁМ вперёд %, СПУСК назад %, держать до, с
};
struct Range { const char* key; uint8_t Config::*field; uint8_t lo, hi; };
const Range RANGES[] = {
  {"max", &Config::maxSpd, 10, 100}, {"cru", &Config::cruise, 10, 60}, {"rev", &Config::rev, 30, 100},
  {"str", &Config::steer, 30, 100},  {"ast", &Config::assist, 0, 50},  {"acc", &Config::accel, 10, 60},
  {"cst", &Config::coast, 5, 50},    {"sht", &Config::holdT, 10, 60},  {"shp", &Config::holdP, 20, 80},
  {"kck", &Config::kick, 0, 40},
  {"lmp", &Config::lMap, 0, 255},
  {"w0", &Config::wLF, 0, 5}, {"w1", &Config::wLR, 0, 5}, {"w2", &Config::wRF, 0, 5},
  {"w3", &Config::wRR, 0, 5}, {"w4", &Config::wSR, 0, 5}, {"w5", &Config::wSL, 0, 5},
  {"ldr", &Config::bDrl, 0, 100}, {"ltl", &Config::bTail, 0, 100}, {"lbr", &Config::bBrake, 0, 100},
  {"lth", &Config::bTailHi, 0, 100}, {"lhi", &Config::bHigh, 0, 100}, {"lhz", &Config::bHaz, 0, 100},
  {"hzm", &Config::hazMin, 0, 15},
  {"lbn", &Config::brkOn, 0, 50}, {"lbo", &Config::brkOff, 0, 50},
  {"clP", &Config::clP, 30, 100}, {"clA", &Config::clA, 10, 100}, {"clT", &Config::clT, 10, 250}, {"clH", &Config::clH, 0, 1},
  {"dsP", &Config::dsP, 20, 100}, {"dsA", &Config::dsA, 10, 120}, {"dsS", &Config::dsS, 5, 30}, {"dsB", &Config::dsB, 5, 40},
  {"dsT", &Config::dsT, 10, 250}, {"dsH", &Config::dsH, 0, 1},
  {"suP", &Config::suP, 50, 100}, {"suA", &Config::suA, 10, 60}, {"suS", &Config::suS, 0, 50}, {"auT", &Config::auT, 0, 15},
  {"ctl", &Config::ctl, 0, 1},
  {"srk", &Config::sRk, 0, 10}, {"sst", &Config::sSt, 30, 100}, {"smn", &Config::sMn, 0, 80}, {"sdz", &Config::sDz, 5, 30},
  {"cSt", &Config::cSt, 30, 100}, {"cRk", &Config::cRk, 0, 10}, {"cAs", &Config::cAs, 0, 50},
  {"dSt", &Config::dSt, 30, 100}, {"dRk", &Config::dRk, 0, 10}, {"dAs", &Config::dAs, 0, 50},
  {"uSt", &Config::uSt, 30, 100}, {"uRk", &Config::uRk, 0, 10},
  {"aSt", &Config::aSt, 30, 100}, {"aRk", &Config::aRk, 0, 10}, {"aAs", &Config::aAs, 0, 50},
  {"hHc", &Config::hHc, 0, 50}, {"hHd", &Config::hHd, 0, 50}, {"hHt", &Config::hHt, 5, 120},
};
Config cfg;
bool cfgDirty = false;
uint32_t cfgChangedAt = 0;

// ================== СОСТОЯНИЕ ==================
SemaphoreHandle_t lock;                  // всё ниже читают/пишут три задачи: моторы, геймпад, веб
bool estop = true;                       // старт в режиме СТОП
bool autoMode = false;
bool superMode = false;                  // SUPER SPEED (R1 10 с), не сохраняется
uint8_t hill = 0;                        // помощь на горке: 0 нет, 1 СПУСК, 2 ПОДЪЁМ (не сохраняется)
uint32_t hillUntil = 0;                  // когда режим горки выключится сам
bool updating = false;                   // идёт обновление прошивки: СТАРТ запрещён
bool gasLocked = true;                   // после СТАРТ газ не работает, пока курки не отпущены
float targetThr = 0, curThr = 0, rampThr = 0;   // -1..1
float targetSteer = 0;                   // -1..1, уже с силой руля
float steerIn = 0;                       // -1..1, положение стика (для помощи в повороте)
float steerOut = 0, leftOut = 0, rightOut = 0;  // что реально идёт на моторы (для пульта)
uint32_t lastPad = 0;                    // когда последний раз пришли данные от геймпада
bool padOk = false;                      // наш геймпад подключён
uint32_t lastPhone = 0, phoneId = 0;     // v1.2.26: когда пришла команда с телефона и с какого

float vbat = 0;                          // вольты, 0 = делитель не подключён
int vbatPct = -1;                        // заряд %, -1 = неизвестно
int padBat = -1;                         // заряд геймпада %, -1 = неизвестно

ControllerPtr pad = nullptr;
uint8_t padAddr[6];
bool wCalDone = false;                   // калибровка моторов пройдена (сохранена хоть раз)
bool havePadAddr = false;                // привязан ли геймпад
volatile bool pairRequest = false;       // телефон попросил привязать новый

volatile bool wifiWant = false;          // кто-то попросил Wi-Fi (кнопка □, автомат)
bool wifiActive = false;                 // Wi-Fi реально включён (меняет только веб-задача)
volatile bool otaQuiet = false;          // открыта страница обновления: геймпад отключаем
volatile uint32_t otaQuietAt = 0;
uint32_t padGoneAt = 0;                  // когда геймпад пропал (0 = с включения)
bool wifiAutoDone = false;               // автовключение Wi-Fi уже было за этот раз без геймпада

// Свет (работает и в СТОПе, и без геймпада). Яркость — своя у каждой роли.
volatile uint8_t lightsOn = 0;           // биты LT_*: что горит
volatile bool brakeHard = false;         // v0.9.15: настоящий тормоз (L1, обратный курок) — стоп сразу, без задержки
volatile bool brakeLamp = false;         // v0.9.13: тормозим или стоим (не в СТОПе) — габарит ярче
volatile bool autoHaz = false;           // v0.9.13: стоим дольше AUTO_HAZ_MS — аварийка
volatile bool hazCancel = false;         // ← нажали, пока горит авто-аварийка — погасить и не включать, пока не поедем
volatile bool highFlash = false;         // v0.9.13: R1 нажат — дальний моргает
volatile uint32_t lastTouch = 0;         // v0.9.13: когда последний раз трогали геймпад
int LPIN[4] = {23, 19, 21, 22};          // пин для каждой роли (после калибровки)
uint8_t lmpApplied = 228;                // 228 = выходы 1,2,3,4 по порядку
volatile int8_t lxOut = -1;              // проверка выхода света: горит/мигает только выход lxOut
volatile uint32_t lxSteadyUntil = 0, lxUntil = 0;

float trigL2 = 0, trigR2 = 0;            // v0.9.12: как сильно нажаты курки (для силы тормоза)
bool l1Brake = false;                    // v0.9.12: L1 держат — тормоз
uint8_t hillRecent = 0;                  // горка была включена в последние 3 с (для журнала:
uint32_t hillRecentAt = 0;               //  при потере геймпада горка выключается раньше, чем пишется событие)

const char* resetWhy = "";               // почему ESP32 последний раз запустилась
int badResets = 0;                       // сколько было сбоев (просадка питания, зависание) — хранится
const char* lastBad = "нет";
bool badBoot = false;                    // этот запуск — после сбоя/просадки/зависания

// ================== ЖУРНАЛ (v0.9.12) ==================
// Последние EV_N событий во флеше: СТОП, пропал геймпад, сбой ESP, просадка АКБ.
// В каждом — номер запуска, сколько секунд с включения, газ, горка, АКБ сейчас и минимум за 2 с.
// Снимок состояния каждые 10 мс пишется в RTC-память: она переживает перезагрузку от сбоя,
// поэтому после сбоя видно, что было за мгновение до него.
struct Snap { uint32_t magic, upMs; uint16_t v10, vmin10; int8_t thr; uint8_t hill, pad, run; };
RTC_NOINIT_ATTR Snap snap;
const uint32_t SNAP_MAGIC = 0xBC09120A;
enum { EV_STOP_PAD = 1, EV_STOP_WEB, EV_PAD_GONE, EV_PANIC, EV_WDT, EV_BROWNOUT, EV_LOWBAT, EV_PAD_SILENT,
       // v1.2.23: обычные события — чтобы по журналу было видно всю поездку
       EV_START, EV_ON, EV_OFF, EV_SLEEP, EV_M_CLIMB, EV_M_DESC, EV_M_SUPER, EV_M_AUTO, EV_PAD_ON, EV_PAD_OFF, EV_PHONE_GONE };
// cnt — сколько раз подряд (просадки за 90 с склеиваются в одну запись, в ней худшая); vd10 — у драйверов (D34), 0 — нет делителя
struct Ev { uint32_t boot, upS; uint8_t type, cnt; int8_t thr; uint8_t hill, pad, rsv; uint16_t v10, vmin10, vd10; };
const int EV_N = 30;
bool evDirty = false;                    // склеили просадку в уже записанную — переписать флеш
uint32_t lowLastS = 0;                   // когда была последняя просадка (сек с включения)
Ev evLog[EV_N]; int evCount = 0;         // по порядку, последнее — в конце
Ev evPend[4]; int evPendN = 0;           // ждут записи во флеш (пишет loop, не моторная задача)
uint32_t bootNo = 0;
String crashTxt = "";                    // разбор последнего сбоя программы (адреса для расшифровки)
float vMin2s = 0;                        // минимум АКБ за последние ~2 с, вольты (без фильтра)
float vDrv = 0;                          // v1.2.23: у драйверов (делитель на D34), 0 — делителя нет

#include "fwsig.h"
#include "intro.h"                        // v1.2.25: заставки при запуске (свет)
FwSig sigCar(SIG_CAR), sigDisp(SIG_DISP);   // v1.2.24: защита от чужой и старой прошивки
FwTag tagCar(TAG_CAR), tagDisp(TAG_DISP);
__attribute__((used)) const char FW_TAG[] = "BCFW|car|" VERSION "|";   // подпись этой прошивки
void fwReset() { sigCar.reset(); sigDisp.reset(); tagCar.reset(); tagDisp.reset(); }
void fwFeed(const uint8_t* b, size_t n) { sigCar.feed(b, n); sigDisp.feed(b, n); tagCar.feed(b, n); tagDisp.feed(b, n); }
char fwErr[160];
const char* fwCheck() { return fwWhyNot(true, sigCar, sigDisp, tagCar, tagDisp, VERSION, fwErr, sizeof(fwErr)); }
#ifdef DISPLAY_LINK
#include "link_server.h"
LinkServer server;
const int LINK_RX = 16, LINK_TX = 17;    // провод к дисплею: D16 <- IO27, D17 -> IO22 (CN1)
const uint32_t LINK_BAUD = 230400, LINK_FAST = 460800;
volatile float dispV = 0;                // напряжение АКБ с дисплея (делитель на его IO35)
volatile uint32_t dispVAt = 0;
volatile uint32_t linkSeenAt = 0;        // последний запрос от дисплея
volatile int dispPct = -1;               // v1.2.22: % АКБ считает дисплей (V,<сотые В>,<%>)
#else
WebServer server(80);
#endif
float diagPw = 0.40f;                    // сила проверки одного провода (руль на проверке части — cfg.steer)

// ================== СТРАНИЦА НАСТРОЕК ==================
// Главная страница (вкладки: панель, настройки, калибровка, сервис) — в web_page.h,
// её делает tools/embed.py из web/index.html при сборке (v0.9.11).
#include "web_page.h"
#ifndef DISPLAY_LINK
#include "lang_web.h"                     // словари сайта; с дисплеем сайт раздаёт он
#endif

// ================== СТРАНИЦА ОБНОВЛЕНИЯ ==================
const char UPDATE_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html lang="ru"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>BabyCar: прошивка</title>
<style>body{margin:0;min-height:100vh;font:16px/1.4 system-ui,sans-serif;color:#eef2ff;background:radial-gradient(800px 400px at 10% -10%,#26306b,transparent 60%),#0b1020;padding:18px}
.card{max-width:520px;margin:0 auto;background:rgba(255,255,255,.055);border:1px solid rgba(255,255,255,.09);border-radius:22px;padding:20px}
h2{margin:0 0 6px}p{color:#8b93b5}input{margin:12px 0;color:#eef2ff;width:100%}
button{width:100%;border:0;border-radius:16px;padding:15px;font:inherit;font-weight:800;color:#fff;background:linear-gradient(135deg,#7c8cff,#4c5fe0)}
#bar{height:10px;background:rgba(255,255,255,.1);border-radius:10px;overflow:hidden;margin:16px 0}#fill{height:100%;width:0;background:linear-gradient(90deg,#2ee59d,#4c9dff)}
a{color:#7c8cff;text-decoration:none;font-weight:600}#msg{color:#eef2ff}</style></head><body><div class="card">
<h2>Обновление прошивки</h2>
<p>Сейчас стоит <b style="color:#eef2ff">%VER%</b>. Машинка в режиме СТОП.</p>
<p>Выбери файл <b style="color:#eef2ff">BabyCar.ino.bin</b>:</p>
<input id="f" type="file" accept=".bin">
<button id="go">ЗАЛИТЬ</button>
<div id="bar"><div id="fill"></div></div>
<p id="msg"></p>
<a href="/">← к настройкам</a></div>
<script>
const $=id=>document.getElementById(id);
$('go').onclick=()=>{const file=$('f').files[0];
 if(!file){$('msg').textContent='Сначала выбери файл';return;}
 if(!file.name.endsWith('.bin')){$('msg').textContent='Нужен файл .bin';return;}
 $('go').disabled=true;$('msg').textContent='Заливаю... не закрывай страницу';
 const fd=new FormData();fd.append('fw',file);
 const x=new XMLHttpRequest();x.open('POST','/update');
 x.upload.onprogress=e=>{if(e.lengthComputable)$('fill').style.width=(e.loaded/e.total*100)+'%';};
 x.onload=()=>{$('msg').textContent=x.responseText;$('msg').style.color=x.status==200?'#2ee59d':'#ff4d6a';$('go').disabled=false;};
 x.onerror=()=>{$('msg').textContent='Связь прервалась. Если машинка перезагрузилась — подключись к Wi-Fi BabyCar снова.';$('go').disabled=false;};
 x.send(fd);};
</script></body></html>
)rawliteral";

// ================== НАСТРОЙКИ: ХРАНЕНИЕ ==================
void loadConfig() {
  Preferences p;
  p.begin("babycar", true);
  Config c;
  size_t n = p.getBytesLength("cfg");
  if (n > 0 && n <= sizeof(Config)) p.getBytes("cfg", &c, n);   // старая версия короче — остальное по умолчанию
  havePadAddr = p.getBytesLength("pad") == 6 && p.getBytes("pad", padAddr, 6) == 6;
  wCalDone = p.getBool("wcal", false);
  p.end();
  for (const Range& r : RANGES) c.*(r.field) = constrain(c.*(r.field), r.lo, r.hi);   // защита от мусора
  cfg = c;
}

void saveConfig() {            // только из веб-задачи
  xSemaphoreTake(lock, portMAX_DELAY);
  Config c = cfg;
  cfgDirty = false;
  xSemaphoreGive(lock);
  Preferences p;
  p.begin("babycar", false);
  p.putBytes("cfg", &c, sizeof(Config));
  p.end();
}

void savePadAddr(bool have) {  // только из задачи геймпада (loop)
  Preferences p;
  p.begin("babycar", false);
  if (have) p.putBytes("pad", padAddr, 6); else p.remove("pad");
  p.end();
}

// ================== МОТОРЫ ==================
// Пакет Bluepad32 собран на ядре ESP32 2.0.x: там ШИМ пишется по номеру канала, а не по ножке.
const int PWM_PINS[6] = {26, 25, 33, 32, 14, 27};   // канал = индекс (физические пины, не роли)

// Карта проводов -> пины ролей. Под lock. Каждой из 6 ролей — свой провод; битая карта — по порядку.
bool wireMapValid(const int* w) {
  bool used[6] = {false, false, false, false, false, false};
  for (int i = 0; i < 6; i++) { if (w[i] < 0 || w[i] > 5 || used[w[i]]) return false; used[w[i]] = true; }
  return true;
}
void applyMap() {
  int w[6] = {cfg.wLF, cfg.wLR, cfg.wRF, cfg.wRR, cfg.wSR, cfg.wSL};
  if (!wireMapValid(w)) for (int i = 0; i < 6; i++) w[i] = i;
  int* f[6] = {&L_FWD, &L_REV, &R_FWD, &R_REV, &S_RGT, &S_LFT};
  for (int i = 0; i < 6; i++) *f[i] = MP[w[i]];
}

void pwmPin(int pin, int duty) {
  for (int ch = 0; ch < 6; ch++) if (PWM_PINS[ch] == pin) { ledcWrite(ch, duty); return; }
}

void driveMotor(int pinA, int pinB, float v) {   // v: -1..1
  int duty = (int)(fabsf(v) * PWM_MAX);
  if (v > 0)      { pwmPin(pinB, 0); pwmPin(pinA, duty); }
  else if (v < 0) { pwmPin(pinA, 0); pwmPin(pinB, duty); }
  else            { pwmPin(pinA, 0); pwmPin(pinB, 0); }
}

void allOff() {
  driveMotor(L_FWD, L_REV, 0);
  driveMotor(R_FWD, R_REV, 0);
  driveMotor(S_RGT, S_LFT, 0);
  steerOut = leftOut = rightOut = 0;
}

// ================== ДИАГНОСТИКА (/diag) ==================
// Проверка проводов от ESP к драйверам и свету: только в СТОПе, под lock (моторная задача ждёт ~0.1 с).
// Для каждого пина: подтяжка вниз/вверх (кто-то держит линию?) и «выход HIGH/LOW, читаем обратно»
// (замыкание на минус/плюс или сгоревший пин). Потом — замыкания между проводами.
const int DIAG_N = 11;
const int DIAG_PINS[DIAG_N] = {PIN_EN, 26, 25, 33, 32, 14, 27, 23, 19, 21, 22};
const char* DIAG_NAMES[DIAG_N] = {"EN драйверов (R_EN+L_EN) D4", "Моторы, пара 1: D26", "Моторы, пара 1: D25",
  "Моторы, пара 2: D33", "Моторы, пара 2: D32", "Моторы, пара 3: D14", "Моторы, пара 3: D27",
  "Свет, выход 1: D23", "Свет, выход 2: D19", "Свет, выход 3: D21", "Свет, выход 4: D22"};
char diagM = 0;                // проверка мотора со страницы: 'l','L','r','R','s','S' (маленькая — вперёд/вправо)
uint32_t diagUntil = 0, diagEnUntil = 0, diagStart = 0;
float diagBase = 0, diagSum = 0; int diagN = 0;   // просадка АКБ во время прокрутки = мотор реально тянет ток

float diagVolts() {            // АКБ без фильтра, вольты
  uint32_t mv = 0;
  for (int i = 0; i < 16; i++) mv += analogReadMilliVolts(PIN_VBAT);
  return mv / 16 / 1000.0f * (R_TOP + R_BOTTOM) / R_BOTTOM * VBAT_CAL;
}

void diagRestorePins() {       // вернуть пины как в setup()
  pinMode(PIN_EN, OUTPUT); digitalWrite(PIN_EN, LOW);
  for (int ch = 0; ch < 6; ch++) { ledcAttachPin(PWM_PINS[ch], ch); ledcWrite(ch, 0); }
  for (int r = 0; r < 4; r++) { ledcAttachPin(LPIN[r], LIGHT_CH0 + r); ledcWrite(LIGHT_CH0 + r, 0); }
}

String diagPinsJson() {        // lock уже взят, estop = true. {"pins":[{n,v,c}],"pairs":[...],"bad":0/1}
  String j = "{\"pins\":[";
  bool bad = false, stuck[DIAG_N];
  for (int i = 0; i < DIAG_N; i++) {
    int p = DIAG_PINS[i];
    gpio_reset_pin((gpio_num_t)p);
    pinMode(p, INPUT_PULLDOWN); delay(2); int pd = digitalRead(p);
    pinMode(p, INPUT_PULLUP);   delay(2); int pu = digitalRead(p);
    gpio_set_direction((gpio_num_t)p, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_level((gpio_num_t)p, 1); delayMicroseconds(300); int rh = gpio_get_level((gpio_num_t)p);
    gpio_set_level((gpio_num_t)p, 0); delayMicroseconds(300); int rl = gpio_get_level((gpio_num_t)p);
    pinMode(p, OUTPUT); digitalWrite(p, LOW);
    stuck[i] = !rh || rl;
    const char* v = "OK"; const char* c = "ok";
    if (!rh) { v = "Замкнут на минус или пин сгорел"; c = "bad"; }
    else if (rl) { v = "Замкнут на плюс"; c = "bad"; }
    else if (pd && pu) { v = "Что-то тянет вверх"; c = "warn"; }
    else if (p == PIN_EN && pu) { v = "Резистор 10к на минус не найден (или провод EN оторван)"; c = "warn"; }
    else if (p == PIN_EN) v = "OK, резистор 10к на месте";
    else if (i >= 7 && !pu) v = "OK, модуль света виден";
    else if (i >= 7) { v = "Модуль света не виден: провод не подключён?"; c = "warn"; }
    else if (!pu) { v = "Тянет вниз: у драйвера нет 3.3 В на VCC"; c = "warn"; }
    if (stuck[i]) bad = true;
    if (i) j += ",";
    j += String("{\"n\":\"") + DIAG_NAMES[i] + "\",\"v\":\"" + v + "\",\"c\":\"" + c + "\"}";
  }
  j += "],\"pairs\":[";
  bool first = true;
  for (int i = 0; i < DIAG_N; i++) {
    if (stuck[i]) continue;
    for (int k = 0; k < DIAG_N; k++) if (k != i && !stuck[k]) pinMode(DIAG_PINS[k], INPUT_PULLDOWN);
    pinMode(DIAG_PINS[i], OUTPUT); digitalWrite(DIAG_PINS[i], HIGH); delay(2);
    for (int k = i + 1; k < DIAG_N; k++)
      if (!stuck[k] && digitalRead(DIAG_PINS[k])) {
        if (!first) j += ",";
        j += String("\"") + DIAG_NAMES[i] + " и " + DIAG_NAMES[k] + "\""; first = false; bad = true;
      }
    digitalWrite(DIAG_PINS[i], LOW);
    for (int k = 0; k < DIAG_N; k++) if (!stuck[k]) { pinMode(DIAG_PINS[k], OUTPUT); digitalWrite(DIAG_PINS[k], LOW); }
  }
  diagRestorePins();
  return j + "],\"bad\":" + (bad ? 1 : 0) + "}";
}

// СТОП, lock уже взят. Резкий: драйверы остаются включёнными, а оба входа ШИМ = 0 —
// BTS7960 замыкает мотор на себя, и он тормозит (а не катится по инерции).
// Через BRAKE_HOLD_MS драйверы выключаются (EN LOW), чтобы машинку можно было катать руками.
uint32_t brakeUntil = 0;
// Проверка колёс со страницы: только в СТОПе. Пока кнопку держат, страница каждые 150 мс шлёт /test,
// колесо крутится вперёд; отпустили — стоп (через TEST_MS без запросов — тоже стоп).
// 'L'/'R' — колесо, которое прошивка считает левым/правым (с учётом «Поменять местами»).
char testWheel = 0;
uint32_t testUntil = 0;
const uint32_t TEST_MS = 400;
uint16_t v10(float v) { return (uint16_t)constrain((int)roundf(v * 10), 0, 999); }

// событие в журнал (lock уже взят). Во флеш его запишет loop().
void addEventLocked(uint8_t type) {
  uint32_t up = millis() / 1000;
  int8_t thr = (int8_t)roundf(curThr * 100);
  uint8_t hl = hill ? hill : (millis() - hillRecentAt < 3000 ? hillRecent : 0);
  if (type == EV_LOWBAT && lowLastS && up - lowLastS <= 90) {     // просадки подряд — одна запись, в ней худшая
    Ev* t = nullptr;
    if (evPendN && evPend[evPendN - 1].type == EV_LOWBAT) t = &evPend[evPendN - 1];
    else if (evCount && evLog[evCount - 1].type == EV_LOWBAT && evLog[evCount - 1].boot == bootNo) { t = &evLog[evCount - 1]; evDirty = true; }
    if (t) {
      lowLastS = up;
      if (t->cnt < 255) t->cnt++;
      uint16_t vm = v10(vMin2s);
      if (vm && (vm < t->vmin10 || !t->vmin10)) { t->vmin10 = vm; t->v10 = v10(vbat); t->vd10 = v10(vDrv); t->thr = thr; t->hill = hl; }
      t->upS = up;
      return;
    }
  }
  if (type == EV_LOWBAT) lowLastS = up;
  if (evPendN >= 4) return;
  Ev& e = evPend[evPendN++];
  e = Ev{};
  e.boot = bootNo; e.upS = up; e.type = type; e.cnt = 1;
  e.thr = thr; e.hill = hl;
  e.pad = padOk; e.v10 = v10(vbat); e.vmin10 = v10(vMin2s); e.vd10 = v10(vDrv);
}

bool brakeHeld() { return (int32_t)(brakeUntil - millis()) > 0; }

// why: 0 — служебный (страницы калибровки и т.п., в журнал не пишется), иначе EV_STOP_PAD / EV_STOP_WEB / EV_PAD_GONE / EV_PAD_SILENT
void stopLocked(uint8_t why) {
  bool wasRunning = !estop;
  if (wasRunning && why) addEventLocked(why);
  estop = true;
  autoMode = false;
  targetThr = curThr = rampThr = targetSteer = steerIn = 0;
  if (hill == 2) hill = 0;     // ПОДЪЁМ после СТОПа не остаётся (СПУСК — остаётся, он только безопаснее)
  allOff();
  // v0.9.12: тормоз держится BRAKE_HOLD_MS (10 мин). Повторный СТОП его НЕ отпускает
  // (если в панике жмёшь СТОП несколько раз — колёса так и держат). Отпустить: ✕ или кнопка на телефоне.
  if (wasRunning) { digitalWrite(PIN_EN, HIGH); brakeUntil = millis() + BRAKE_HOLD_MS; }
}

void doStop(uint8_t why) {
  xSemaphoreTake(lock, portMAX_DELAY);
  stopLocked(why);
  xSemaphoreGive(lock);
}

void releaseBrake() {          // только в СТОПе: колёса свободны, машинку можно катать руками
  xSemaphoreTake(lock, portMAX_DELAY);
  if (estop) { brakeUntil = 0; digitalWrite(PIN_EN, LOW); }
  xSemaphoreGive(lock);
}

void doArm() {
  xSemaphoreTake(lock, portMAX_DELAY);
  if (!updating) {
    if (estop) addEventLocked(EV_START);
    estop = false;
    gasLocked = true;          // газ заработает только после того, как курки отпущены
    lightsOn |= LT_DRL;        // v0.9.13: поехали — ДХО и габарит горят сами
    targetThr = curThr = rampThr = targetSteer = steerIn = 0;
    digitalWrite(PIN_EN, HIGH);
  }
  xSemaphoreGive(lock);
}

// v0.9.13: режимы взаимоисключающие. Кнопка режима: из СТОПа — СТАРТ + режим; этот режим уже включён — выключить.
enum { M_AUTO = 1, M_CLIMB, M_DESC, M_SUPER };
bool pickMode(int m) {         // вернёт true, если режим теперь включён
  xSemaphoreTake(lock, portMAX_DELAY);
  bool cur = m == M_AUTO ? autoMode : m == M_CLIMB ? hill == 2 : m == M_DESC ? hill == 1 : superMode;
  bool needArm = estop;
  bool on = needArm || !cur;
  autoMode = false; hill = 0; superMode = false;
  if (on) {
    if (m == M_AUTO) { autoMode = true; hillUntil = millis() + cfg.auT * 60000UL; }
    if (m == M_CLIMB) { hill = 2; hillUntil = millis() + cfg.clT * 1000UL; }
    if (m == M_DESC)  { hill = 1; hillUntil = millis() + cfg.dsT * 1000UL; }
    if (m == M_SUPER) superMode = true;
    addEventLocked(m == M_AUTO ? EV_M_AUTO : m == M_CLIMB ? EV_M_CLIMB : m == M_DESC ? EV_M_DESC : EV_M_SUPER);
  }
  xSemaphoreGive(lock);
  if (needArm && on) doArm();
  Serial.printf("Режим %d: %s\n", m, on ? "вкл" : "выкл");
  return on;
}

// Потолок скорости вперёд с учётом горки. base — обычный потолок (maxSpd или круиз).
float hillScale(float base) {
  if (superMode && !autoMode) return base;       // SUPER и так на полную
  if (hill == 1) return base * cfg.dsP / 100.0f;
  if (hill == 2 && !autoMode) return max(base, cfg.clP / 100.0f);
  return base;
}

void stepToward(float& v, float goal, float step) {
  if (fabsf(goal - v) <= step) v = goal;
  else v += (goal > v) ? step : -step;
}

// 0 -> 0; чуть больше 0 -> порог kick; dirMax -> dirMax.
// Назад предел меньше, поэтому порог не больше 60% от него — иначе задний ход был бы «весь рывком».
float withKick(float v, float dirMax) {
  float a = fabsf(v);
  if (a < 0.005f) return 0;
  if (hill == 1) return v;                        // СПУСК: машина катится сама, рывок с порога не нужен
  float k = min(cfg.kick / 100.0f, 0.6f * dirMax);
  if (k <= 0 || dirMax <= 0) return v;
  float out = k * kickG * min(1.0f, a / KICK_FADE) + a * (dirMax - k) / dirMax;   // порог входит плавно, без скачка
  return v > 0 ? out : -out;
}

// v1.2.31: руль текущего режима — сила %, резкость 0..10, помощь в повороте %
void steerSet(uint8_t& st, uint8_t& rk, uint8_t& as) {
  if (superMode && !autoMode) { st = cfg.uSt; rk = cfg.uRk; as = cfg.suS; }
  else if (autoMode)          { st = cfg.aSt; rk = cfg.aRk; as = cfg.aAs; }
  else if (hill == 2)         { st = cfg.cSt; rk = cfg.cRk; as = cfg.cAs; }
  else if (hill == 1)         { st = cfg.dSt; rk = cfg.dRk; as = cfg.dAs; }
  else                        { st = cfg.steer; rk = cfg.sRk; as = cfg.assist; }
}

void controlStep(float dt) {   // только из motorTask, под lock
  static float holdTime = 0;
  static int holdSign = 0;
  static float steerNow = 0;   // v1.2.30: что сейчас идёт на руль (плавно растёт к цели)
  static float holdNow = 0, holdFor = 0;   // v1.2.31: удержание на горке — сила и сколько уже держим
  applyMap();
  if (estop) {
    curThr = rampThr = 0; holdTime = 0; steerNow = 0; holdNow = holdFor = 0; allOff();
    brakeLamp = false; brakeHard = false;
    if (diagM && millis() < diagUntil && !updating) {
      digitalWrite(PIN_EN, HIGH);
      if (millis() - diagStart > 400) { diagSum += diagVolts(); diagN++; }
      float sp = cfg.steer / 100.0f * 0.8f, wp = 0.30f;
      switch (diagM) {
        case 's': driveMotor(S_RGT, S_LFT, sp); break;  case 'S': driveMotor(S_RGT, S_LFT, -sp); break;
        case 'l': driveMotor(L_FWD, L_REV, wp); break;  case 'L': driveMotor(L_FWD, L_REV, -wp); break;
        case 'r': driveMotor(R_FWD, R_REV, wp); break;  case 'R': driveMotor(R_FWD, R_REV, -wp); break;
        case 'a': case 'b': case 'c': case 'd': case 'e': case 'f': {   // один провод: он 40%, его пара 0
          int k = diagM - 'a';
          driveMotor(MP[k], MP[k ^ 1], diagPw);
          break;
        }
        case '0': case '1': case '2': {                   // мастер карты моторов: пара как есть, первый провод
          int k = diagM - '0';
          driveMotor(MP[k * 2], MP[k * 2 + 1], 0.40f);
          break;
        }
      }
      return;
    }
    if (diagM) { diagM = 0; brakeUntil = millis() + 300; digitalWrite(PIN_EN, HIGH); }
    if (millis() < diagEnUntil && !updating) { digitalWrite(PIN_EN, HIGH); return; }
    if (testWheel && millis() < testUntil && !updating) {
      // проверка колеса: заметно выше порога «Старт моторов» (20..35%), чтобы точно было видно
      float pw = constrain(cfg.kick + 10, 20, 35) / 100.0f;
      bool leftPins = testWheel == 'L';
      digitalWrite(PIN_EN, HIGH);
      if (leftPins) driveMotor(L_FWD, L_REV, pw); else driveMotor(R_FWD, R_REV, pw);
      return;
    }
    if (testWheel) { testWheel = 0; brakeUntil = millis() + 300; digitalWrite(PIN_EN, HIGH); }   // короткий тормоз после проверки
    digitalWrite(PIN_EN, brakeHeld() && !updating ? HIGH : LOW);   // держим тормоз, пока не вышло время / не отпустили
    return;
  }

  // Геймпад пропал или молчит -> СРАЗУ стоп с торможением моторами (нужен СТАРТ)
  if (cfg.ctl) {                // ведёт телефон: 0.3 с тишины — отпустить газ и руль, 0.6 с — СТОП с тормозом
    uint32_t quiet = millis() - lastPhone;
    if (quiet > PHONE_STOP_MS) { stopLocked(EV_PHONE_GONE); return; }
    if (quiet > PHONE_SOFT_MS) { targetThr = targetSteer = steerIn = 0; trigL2 = trigR2 = 0; }
  } else {
    bool lost = !padOk || millis() - lastPad > PAD_TIMEOUT_MS;
    if (lost) { stopLocked(padOk ? EV_PAD_SILENT : EV_PAD_GONE); return; }
  }
  if (hill) { hillRecent = hill; hillRecentAt = millis(); }
  float target = targetThr;

  // v0.9.12: L1 — тормоз в любую сторону: газ до нуля за 0.8 с со 100%, дальше моторы держат тормоз
  if (l1Brake) {
    stepToward(curThr, 0, L1_BRAKE_PER_S * dt);
    rampThr = curThr;
    target = curThr;           // ниже ничего не разгоняем
  }
  float steerCmd = targetSteer;

  float scale = hillScale(autoMode ? cfg.cruise / 100.0f : (superMode ? cfg.suP / 100.0f : cfg.maxSpd / 100.0f));
  // Назад предел меньше (rev %), а разгон и остановка должны занимать столько же секунд, как вперёд
  bool back = target < 0 || (target == 0 && curThr < 0);
  float revK = ((superMode && !autoMode) || hill) ? 1.0f : cfg.rev / 100.0f;   // на горке задом — без урезания
  float dirMax = back ? scale * revK : scale;
  float accelS = (superMode && !autoMode) ? cfg.suA / 10.0f
               : hill == 1 ? cfg.dsA / 10.0f : hill == 2 ? cfg.clA / 10.0f : cfg.accel / 10.0f;
  if (back && !hill && !(superMode && !autoMode)) accelS *= REV_ACCEL_K;
  if (back && hill == 1) accelS = cfg.dsB / 10.0f;   // v0.9.12: на спуске L2 — быстро упереться назад
  bool reversing = curThr != 0 && target != 0 && (curThr > 0) != (target > 0);
  if (reversing || fabsf(target) < fabsf(curThr)) {
    // Нажал обратный курок на ходу -> тормоз, тем сильнее, чем глубже курок. Просто отпустил газ -> плавная остановка.
    // СПУСК: отпустил газ — плавно до нуля за DESCENT_STOP_S, дальше моторы держат тормоз
    float press = curThr > 0 ? trigL2 : trigR2;
    float rate = reversing ? BRAKE_PER_S + press * press * BRAKE_HARD_PER_S
               : hill == 1 ? dirMax / (cfg.dsS / 10.0f) : dirMax / (cfg.coast / 10.0f);
    stepToward(curThr, reversing ? 0 : target, rate * dt);
    rampThr = curThr;
  } else {
    // Разгон: линейный, плюс сглаживание -> газ нарастает мягко
    stepToward(rampThr, target, dirMax / accelS * dt);
    float sm = (back && hill == 1) ? 0.15f : SMOOTH_S;   // на спуске назад — почти без задержки
    curThr += (rampThr - curThr) * dt / (sm + dt);
    if (rampThr == target && fabsf(rampThr - curThr) < 0.002f) curThr = rampThr;
  }

  // v0.9.13: стоп-сигнал — тормозим или стоим
  // v0.9.15: мелкое дрожание газа не считается торможением; задержки — в lightsStep
  brakeHard = l1Brake || reversing;
  // стоп: газ отпущен (стоим или катимся) или тормоз. Лёгкий газ (моторы уже крутятся с 0.5%) — не стоп
  // v0.9.17: стоп — машина встала (через brkOn) или L1/обратный курок (сразу). Тронулся — гаснет через brkOff
  brakeLamp = brakeHard || fabsf(curThr) < 0.001f;

  // Защита руля: держат в одну сторону дольше holdT -> сила падает до holdP
  int sign = steerCmd > 0 ? 1 : (steerCmd < 0 ? -1 : 0);
  if (sign != 0 && sign == holdSign) holdTime += dt; else { holdSign = sign; holdTime = 0; }
  float want = steerCmd;
  uint8_t st, rk, as; steerSet(st, rk, as);
  // v1.2.31: на месте руль тяжелее — сила «на месте» (sst), если она больше силы режима
  if (sign != 0 && !superMode && fabsf(curThr) < STEER_STILL_THR && st > 0 && cfg.sSt > st)
    want = sign * min(1.0f, fabsf(want) * cfg.sSt / st);
  if (sign != 0 && holdTime > cfg.holdT / 10.0f) want = sign * min(fabsf(want), cfg.holdP / 100.0f);
  // v1.2.30: плавный набор силы. Отпустил или повернул в другую сторону — сразу 0 (мотор тормозит), потом снова плавно
  if (want == 0 || (steerNow != 0 && (want > 0) != (steerNow > 0))) steerNow = 0;
  else if (fabsf(want) > fabsf(steerNow)) {
    float rise = (10 - min(rk, (uint8_t)10)) * 0.1f;   // резкость 0 — 1 с, 6 — 0.4 с, 10 — сразу
    if (rise <= 0) steerNow = want; else stepToward(steerNow, want, dt / rise);
  }
  else steerNow = want;
  float steer = steerNow;

  // Помощь в повороте: внутреннее колесо слабее, внешнее чуть сильнее.
  // Поворот вправо: правое колесо внутреннее (какой провод где — знает калибровка).
  float a = as / 100.0f * fabsf(steerIn);
  float inner = curThr * (1 - a), outer = curThr * (1 + 0.4f * a);
  float turn = steerIn;
  float left  = turn > 0 ? outer : (turn < 0 ? inner : curThr);
  float right = turn > 0 ? inner : (turn < 0 ? outer : curThr);
  // Старт моторов: мотор не крутится, пока ШИМ ниже порога, поэтому газ начинается
  // сразу с порога и дальше растёт до предела в эту сторону (сам предел не меняется).
  // v1.2.29: мягкий старт — с места порог растёт по времени; встали (газ 0) — снова с нуля
  if (fabsf(curThr) < 0.005f) kickG = 0;
  else kickG = min(1.0f, kickG + dt / ((hill == 2 || superMode) ? KICK_RISE_HILL : KICK_RISE_S));
  // v1.2.31: удержание на горке. Датчика скорости нет, а тормоз моторами у нуля не держит — машинка сползает.
  // Поэтому на ПОДЪЁМЕ, когда газ отпущен (или L1) и встали, моторы слегка тянут вперёд, на СПУСКЕ — назад, до hHt секунд.
  bool still = target == 0 && fabsf(curThr) < 0.001f;
  float holdWant = 0;
  if (hill && still) {
    holdFor += dt;
    if (holdFor < cfg.hHt) holdWant = hill == 2 ? cfg.hHc / 100.0f : -(cfg.hHd / 100.0f);
  } else holdFor = 0;
  if (!still) holdNow = 0;
  else stepToward(holdNow, holdWant, dt * 1.0f);      // входит и уходит плавно: 20% за 0.2 с
  if (holdNow != 0) {
    left = right = holdNow;
    if ((int32_t)(hillUntil - millis()) < 1000) hillUntil = millis() + 1000;   // пока держим, режим сам не выключается
  } else {
    left  = withKick(left, dirMax);
    right = withKick(right, dirMax);
  }
  left  = constrain(left,  -SPEED_LIMIT_MAX, SPEED_LIMIT_MAX);
  right = constrain(right, -SPEED_LIMIT_MAX, SPEED_LIMIT_MAX);

  driveMotor(L_FWD, L_REV, left);
  driveMotor(R_FWD, R_REV, right);
  driveMotor(S_RGT, S_LFT, steer);
  leftOut = left; rightOut = right; steerOut = steer;
}

// Отдельная задача с высоким приоритетом: разгон, тормоз и failsafe работают,
// даже если веб-сервер или Bluetooth на что-то отвлеклись.
void motorTask(void*) {
  TickType_t wake = xTaskGetTickCount();
  uint32_t last = millis();
  for (;;) {
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(10));
    xSemaphoreTake(lock, portMAX_DELAY);
    uint32_t now = millis();
    controlStep((now - last) / 1000.0f);
    last = now;
    // снимок для журнала: переживает перезагрузку от сбоя
    snap.magic = SNAP_MAGIC; snap.upMs = now; snap.v10 = v10(vbat); snap.vmin10 = v10(vMin2s);
    snap.thr = (int8_t)roundf(curThr * 100); snap.hill = hill; snap.pad = padOk; snap.run = !estop;
    xSemaphoreGive(lock);
  }
}

// ================== АККУМУЛЯТОР ==================
int chargePercent(float v) {   // свинцовый 12 В, напряжение в покое
  const float volts[] = {11.8, 12.0, 12.2, 12.4, 12.7};
  const int   pct[]   = {0,    25,   50,   75,   100};
  if (v <= volts[0]) return 0;
  for (int i = 1; i < 5; i++)
    if (v <= volts[i])
      return pct[i - 1] + (int)roundf((v - volts[i - 1]) / (volts[i] - volts[i - 1]) * (pct[i] - pct[i - 1]));
  return 100;
}

void readBattery() {
  static uint32_t lastRead = 0, lastMove = 0;
  uint32_t now = millis();
  if (now - lastRead < 200) return;
  lastRead = now;

  uint32_t mv = 0;
  for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(PIN_VBAT);
  float v = mv / 8 / 1000.0f * (R_TOP + R_BOTTOM) / R_BOTTOM * VBAT_CAL;
  // v1.2.23: D34 — напряжение у драйверов (если делитель стоит), АКБ — с дисплея (прямо на клеммах).
  // Разница под нагрузкой = потери в проводах, предохранителе, выключателе.
  if (v >= 6.0f) vDrv = (vDrv == 0) ? v : vDrv * 0.8f + v * 0.2f; else vDrv = 0;
#ifdef DISPLAY_LINK
  if (dispVAt && now - dispVAt < 3000) v = dispV;               // АКБ — делитель на дисплее
#endif
  if (v < 6.0f) { vbat = 0; vbatPct = -1; vMin2s = 0; return; }      // делитель не подключён
  vbat = (vbat == 0) ? v : vbat * 0.8f + v * 0.2f;

  // минимум за ~2 с: два окна по 1 с
  static float winMin = 99, prevMin = 99;
  static uint32_t winStart = 0, lowBatAt = 0;
  if (now - winStart > 1000) { prevMin = winMin; winMin = 99; winStart = now; }
  winMin = min(winMin, v);
  vMin2s = min(winMin, prevMin);

  xSemaphoreTake(lock, portMAX_DELAY);
  bool moving = curThr != 0 || steerOut != 0;
  // АКБ просела ниже 9.5 В на ходу — в журнал (не чаще раза в 30 с)
  if (moving && !estop && v < 9.5f && (lowBatAt == 0 || now - lowBatAt > 5000)) { lowBatAt = now; addEventLocked(EV_LOWBAT); }
  xSemaphoreGive(lock);
  if (moving) lastMove = now;

  // под нагрузкой напряжение проседает, поэтому заряд обновляем только после 5 с покоя
#ifdef DISPLAY_LINK
  if (dispVAt && now - dispVAt < 3000 && dispPct >= 0 && v == dispV) { vbatPct = dispPct; return; }   // % считает дисплей
#endif
  if (vbatPct < 0 || (!moving && now - lastMove > 5000)) vbatPct = chargePercent(vbat);
}

// ================== ГЕЙМПАД ==================
bool sameAddr(const uint8_t* a, const uint8_t* b) { return memcmp(a, b, 6) == 0; }

void onConnected(ControllerPtr ctl) {
  ControllerProperties props = ctl->getProperties();
  if (pad != nullptr) { ctl->disconnect(); return; }                   // второй геймпад не нужен
  if (cfg.ctl) { ctl->disconnect(); return; }                          // v1.2.27: ведёт телефон — геймпад не нужен
  if (havePadAddr && !sameAddr(props.btaddr, padAddr)) {               // чужой геймпад
    Serial.println("Геймпад: чужой, отключаю");
    ctl->disconnect();
    return;
  }
  if (!havePadAddr) {                                                  // первый — привязываем
    memcpy(padAddr, props.btaddr, 6);
    havePadAddr = true;
    savePadAddr(true);
    Serial.println("Геймпад: привязан новый");
  }
  pad = ctl;
  xSemaphoreTake(lock, portMAX_DELAY); addEventLocked(EV_PAD_ON); xSemaphoreGive(lock);
  BP32.enableNewBluetoothConnections(false);   // свой есть — больше не ищем, эфир свободнее для Wi-Fi
  Serial.printf("Геймпад: подключён %s\n", ctl->getModelName().c_str());
  ctl->setColorLED(255, 0, 0);
  ctl->playDualRumble(0, 200, 0x80, 0x40);
}

void onDisconnected(ControllerPtr ctl) {
  if (ctl != pad) return;
  pad = nullptr;
  xSemaphoreTake(lock, portMAX_DELAY);
  if (estop) addEventLocked(EV_PAD_OFF);     // на ходу запишет motorTask («отключился на ходу»)
  padOk = false;               // motorTask сам затормозит и включит СТОП
  superMode = false;           // SUPER только пока геймпад в руках
  hill = 0;                    // геймпад пропал — горка выключается
  l1Brake = false; trigL2 = trigR2 = 0;
  highFlash = false;
  xSemaphoreGive(lock);
  padBat = -1;
  padGoneAt = millis();
  wifiAutoDone = false;
  if (!otaQuiet && !cfg.ctl) BP32.enableNewBluetoothConnections(true);   // ждём, пока он снова подключится (ведёт телефон — не ищем)
  Serial.println("Геймпад: отключился");
}

// Газ (r2, l2: 0..1), руль (s: -1..1), резкий тормоз → цель для моторов. Одно и то же для геймпада и телефона. lock уже взят.
void driveInput(float r2, float l2, float s, bool l1) {
  trigL2 = l2; trigR2 = r2;
  l1Brake = l1;
  if (gasLocked && r2 == 0 && l2 == 0) gasLocked = false;
  float slow = (vbatPct >= 0 && vbatPct <= EMPTY_BAT_PCT) ? 0.5f : 1.0f;   // разряжен — вдвое медленнее
  bool sup = superMode && !autoMode;
  float rev = (sup || hill) ? 1.0f : cfg.rev / 100.0f, t = 0;   // на горке задом — без урезания
  if (!estop && !gasLocked) {
    if (autoMode && !cfg.ctl) {
      // автопилот: скорость постоянная, курок только выбирает направление
      float c = hillScale(min(cfg.cruise / 100.0f, AUTO_LIMIT_MAX)) * slow;
      if (r2 > 0.05f && l2 == 0) t = c;
      else if (l2 > 0.05f && r2 == 0) t = -c * rev;
    } else {
      float m = hillScale(sup ? cfg.suP / 100.0f : min(cfg.maxSpd / 100.0f, SPEED_LIMIT_MAX)) * slow;
      if (cfg.ctl) m = min(m, hill == 2 ? PHONE_MAX_CLIMB : PHONE_MAX);
      t = r2 * m - l2 * m * rev;
    }
  }
  targetThr = t;
  steerIn = estop ? 0 : s;
  // SUPER: руль сразу на полную силу, как только стик вышел из мёртвой зоны
  // v1.2.31: сила — из режима (steerSet), с малого наклона — sMn
  uint8_t st, rk, as; steerSet(st, rk, as);
  float mn = cfg.sMn / 100.0f;
  targetSteer = s == 0 || estop ? 0 : (s > 0 ? 1 : -1) * (superMode ? 1.0f : mn + (1 - mn) * fabsf(s)) * (st / 100.0f);
}

// Wi-Fi вкл/выкл — только из веб-задачи (она хозяйка сервера)
// Полное выключение (WiFi.mode(WIFI_OFF)) вместе с Bluetooth роняло плату,
// поэтому Wi-Fi только ставим на паузу (esp_wifi_stop) и снова запускаем (esp_wifi_start).
void applyWifi(bool on) {
  static bool inited = false;
  if (on) {
    if (!inited) {
      WiFi.mode(WIFI_AP);
      WiFi.softAP(AP_SSID, AP_PASS, AP_CHANNEL);
      inited = true;
    } else {
      esp_wifi_start();
    }
    WiFi.setTxPower(WIFI_POWER_19_5dBm);
    server.begin();
    esp_coex_preference_set(ESP_COEX_PREFER_BALANCE);
    Serial.println("Wi-Fi: включён, http://192.168.4.1");
  } else {
    server.stop();
    if (inited) esp_wifi_stop();
    esp_coex_preference_set(ESP_COEX_PREFER_BT);
    Serial.println("Wi-Fi: выключен");
  }
  wifiActive = on;
}

// ================== СВЕТ ==================
// Карта света -> каналы ШИМ (канал = роль). Перецепляем только когда карта поменялась.
void lightMapApply() {
  uint8_t m = cfg.lMap;
  if (m == lmpApplied) return;
  int ph[4]; bool used[4] = {false, false, false, false}, ok = true;
  for (int r = 0; r < 4; r++) { ph[r] = (m >> (2 * r)) & 3; if (used[ph[r]]) ok = false; used[ph[r]] = true; }
  if (!ok) for (int r = 0; r < 4; r++) ph[r] = r;   // битая карта — по порядку
  for (int r = 0; r < 4; r++) { ledcWrite(LIGHT_CH0 + r, 0); ledcDetachPin(LPIN[r]); }
  for (int r = 0; r < 4; r++) { LPIN[r] = LIGHT_PINS[ph[r]]; ledcAttachPin(LPIN[r], LIGHT_CH0 + r); ledcWrite(LIGHT_CH0 + r, 0); }
  lmpApplied = m;
}

volatile uint8_t roleOut[4] = {0, 0, 0, 0};   // v0.9.20: что реально горит по ролям, % (для экрана)
uint32_t ltestAt = 0;                          // v0.9.20: свет при запуске — когда начали (0 — нет)
uint8_t ltestN = INTRO_OLD;                    // v1.2.25: какая заставка (intro.h)

inline void lw(int r, uint32_t d) { ledcWrite(LIGHT_CH0 + r, d); roleOut[r] = d * 100 / 255; }

void lightsStep() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < 20) return;
  last = now;
  lightMapApply();
  if (lxOut >= 0 && (int32_t)(lxUntil - now) > 0) {   // проверка выхода: сначала горит ровно, потом мигает
    bool on = (int32_t)(lxSteadyUntil - now) > 0 || (now / 250) % 2 == 0;
    for (int r = 0; r < 4; r++) ledcWrite(LIGHT_CH0 + r, (LPIN[r] == LIGHT_PINS[lxOut] && on) ? 255 : 0);
    return;
  }
  lxOut = -1;
  if (ltestAt && (fabsf(curThr) >= 0.01f || highFlash)) ltestAt = 0;   // поехали или моргнули дальним — заставка обрывается
  if (ltestAt && now - ltestAt < INTRO_MS[ltestN]) {   // заставка при запуске
    uint32_t t = now - ltestAt;
    for (int r = 0; r < 4; r++) {
      float L = introLevel(ltestN, r, t);
      lw(r, (uint32_t)(255 * L * L + 0.5f));        // квадрат — на глаз равномерно
    }
    return;
  }
  ltestAt = 0;
  {   // авто-аварийка: стоим 4 мин без касаний (не в СТОПе) — вкл; тронули — через 5 с выкл
    static uint32_t idleSince = 0, offAt = 0;
    static bool on = false, blocked = false;
    bool idle = !estop && fabsf(curThr) < 0.01f && now - lastTouch > 300;
    if (hazCancel) { hazCancel = false; on = false; offAt = 0; blocked = true; }
    if (blocked && fabsf(curThr) >= 0.01f) { blocked = false; idleSince = now; }   // поехали — снова можно
    if (estop) { on = false; offAt = 0; idleSince = now; }
    else if (blocked) idleSince = now;
    else if (!on) { if (!idle) idleSince = now; else if (cfg.hazMin && now - idleSince > cfg.hazMin * 60000UL) on = true; }
    else {
      if (!idle && !offAt) offAt = now + AUTO_HAZ_OFF_MS;
      if (offAt && (int32_t)(now - offAt) > 0) { on = false; offAt = 0; idleSince = now; }
    }
    autoHaz = on;
  }
  uint8_t l = lightsOn;
  if ((hill == 2 && cfg.clH) || (hill == 1 && cfg.dsH) || autoHaz) l |= LT_HAZ;              // горка или долго стоим — мигают аварийки
  const uint32_t duty = 255;                     // v0.9.14: яркость каждой роли — своя настройка
  // габарит сзади: 25% со светом, 50% тормоз/стоим, 75% с дальним, с дальним и тормозом 100%
  int tail = 0;
  if (l & LT_DRL) tail = cfg.bTail;
  {   // v0.9.15: стоп с задержкой, чтобы не мигал от лёгкого газа; L1/обратный курок — сразу
    // накопитель: короткие всплески не сбивают отсчёт, переключаем, когда набралось brkOn / brkOff
    static bool show = false; static uint32_t acc = 0, prev = 0;
    uint32_t dtm = now - prev; prev = now; if (dtm > 200) dtm = 200;
    bool want = brakeLamp;
    if (want && brakeHard) { show = true; acc = 0; }
    else if (want == show) acc = acc > dtm ? acc - dtm : 0;
    else if ((acc += dtm) >= (want ? cfg.brkOn : cfg.brkOff) * 100UL) { show = want; acc = 0; }
    if (show && (l & LT_DRL)) tail = cfg.bBrake;    // стоп только при включённых ДХО
    if (l & LT_HIGH) tail = show ? 100 : cfg.bTailHi;
  }
  bool blink = (now / HAZ_HALF_MS) % 2 == 0;
  for (int r = 0; r < 4; r++) {
    bool o = l & (1 << r);
    if (r == 1) o = o && blink;                  // поворотники — только мигают (аварийка)
    if (r == 2) { lw(r, duty * tail / 100); continue; }
    if (r == 3) o = o || highFlash;              // R1 — моргнуть дальним
    if (r == 0) { lw(r, o ? duty * cfg.bDrl / 100 : 0); continue; }
    if (r == 1) { lw(r, o ? duty * cfg.bHaz / 100 : 0); continue; }
    if (r == 3) { lw(r, o ? duty * cfg.bHigh / 100 : 0); continue; }
    lw(r, o ? duty : 0);
  }
}

// Кнопка крестовины: коротко (сработает при отпускании) или подержать LIGHT_HOLD_MS (сработает сразу).
struct HoldKey {
  uint32_t downAt = 0;
  bool done = true;
  int step(bool now, bool was, uint32_t holdMs) {   // 0 — ничего, 1 — коротко, 2 — подержали
    if (now && !was) { downAt = millis(); done = false; }
    if (now && !done && millis() - downAt >= holdMs) { done = true; return 2; }
    if (!now && was && !done) { done = true; return 1; }
    return 0;
  }
};

void buzz(int n, bool longOne) {   // вибро-ответ на свет: n коротких или 1 длинная
  if (!pad) return;
  if (longOne) { pad->playDualRumble(0, 450, 0x80, 0x00); return; }
  for (int i = 0; i < n; i++) pad->playDualRumble(i * 220, 120, 0x80, 0x00);
}

void handleLightKeys(uint8_t dp, uint8_t prevDp) {   // → ДХО вкл/выкл; ← аварийка, держать 1 с — весь свет выкл
  static HoldKey left;
  bool rP = (dp & DPAD_RIGHT) && !(prevDp & DPAD_RIGHT);
  int d = left.step(dp & DPAD_LEFT, prevDp & DPAD_LEFT, LIGHT_HOLD_MS);
  uint8_t l = lightsOn;
  if (rP) { l ^= LT_DRL; buzz(l & LT_DRL ? 1 : 0, !(l & LT_DRL)); }
  if (d == 1) {
    if (autoHaz) { hazCancel = true; buzz(0, true); }            // горит сама (стоим) — погасить
    else { l ^= LT_HAZ; buzz(l & LT_HAZ ? 1 : 0, !(l & LT_HAZ)); }
  }
  if (d == 2) { l = 0; hazCancel = true; buzz(0, true); }       // весь свет выкл
  lightsOn = l;
}

float trig(int raw) {          // курок 0..1023 -> 0..1 с мёртвой зоной
  float v = raw / 1023.0f;
  return v < TRIG_DEAD ? 0 : (v - TRIG_DEAD) / (1 - TRIG_DEAD);
}

void handlePad() {
  static uint16_t prevBtn = 0, prevMisc = 0;
  static uint8_t prevDpad = 0;
  static uint32_t lastLed = 0;
  static uint32_t lastColor = 0xFFFFFFFF;
  static uint8_t lastLeds = 0xFF;
  static bool lowWarned = false;
  static bool prevQuiet = false;
#ifndef DISPLAY_LINK
  static uint32_t sqDownAt = 0;                // когда нажали □
  static bool sqDone = false;                  // переключение по этому нажатию уже сделано
#endif
  static uint32_t flashUntil = 0;              // фиолетовая вспышка после переключения Wi-Fi
  static uint32_t r1DownAt = 0;                // когда нажали R1
  static bool r1Done = false;                  // SUPER по этому нажатию уже переключён

  if (pairRequest) {           // телефон попросил привязать новый геймпад
    pairRequest = false;
    if (cfg.ctl) {             // v1.2.27: привязываем геймпад — значит, управление с геймпада (машинка уже в СТОПе)
      xSemaphoreTake(lock, portMAX_DELAY); cfg.ctl = 0; cfgDirty = true; cfgChangedAt = millis(); xSemaphoreGive(lock);
    }
    havePadAddr = false;
    savePadAddr(false);
    if (pad) pad->disconnect();
    BP32.forgetBluetoothKeys();          // старые ключи мешают новому геймпаду (обрыв на привязке)
    BP32.enableNewBluetoothConnections(true);
    Serial.println("Геймпад: жду новый");
  }

  // Страница обновления: геймпад отключаем, новых не пускаем, чтобы Wi-Fi работал быстро
  if (otaQuiet && !updating && millis() - otaQuietAt > OTA_QUIET_MS) otaQuiet = false;
  if (otaQuiet != prevQuiet) {
    prevQuiet = otaQuiet;
    if (otaQuiet) {
      BP32.enableNewBluetoothConnections(false);
      if (pad) pad->disconnect();
      Serial.println("Обновление: геймпад отключён");
    } else if (!pad && !cfg.ctl) {
      BP32.enableNewBluetoothConnections(true);
    }
  }

  // v1.2.27: переключили на телефон — геймпад отключаем и больше не ищем (он сам погаснет); обратно на геймпад — снова ищем
  static uint8_t prevCtl = 255;
  if (cfg.ctl != prevCtl && !otaQuiet) {
    prevCtl = cfg.ctl;
    if (cfg.ctl) {
      BP32.enableNewBluetoothConnections(false);
      if (pad) pad->disconnect();
      Serial.println("Геймпад: не нужен, ведёт телефон");
    } else if (!pad) {
      BP32.enableNewBluetoothConnections(true);
      Serial.println("Геймпад: ищу");
    }
  }
#ifndef DISPLAY_LINK
  if (cfg.ctl && !wifiWant) wifiWant = true;   // ведёт телефон — без Wi-Fi ехать нечем
#endif

  // Геймпада нет 30 с (или он ещё не привязан) — Wi-Fi включается сам, чтобы можно было зайти с телефона
  if (!pad && !wifiAutoDone && (!havePadAddr || millis() - padGoneAt > WIFI_AUTO_MS)) {
    wifiAutoDone = true;
    wifiWant = true;
  }

  if (!pad || !pad->isConnected()) return;

  if (pad->hasData()) {
    uint16_t btn = pad->buttons(), misc = pad->miscButtons();
    uint16_t pressed = btn & ~prevBtn, miscPressed = misc & ~prevMisc;
    prevBtn = btn; prevMisc = misc;
    uint8_t dp = pad->dpad();
    handleLightKeys(dp, prevDpad);               // свет — работает всегда, даже в СТОПе

    // ↑ коротко — ПОДЪЁМ, ↑ держать 3 с — SUPER SPEED, ↓ — СПУСК. Вкл — 2 коротких вибро, выкл (и сам по таймеру) — 1 длинная.
    {
      static uint32_t upDownAt = 0;
      static bool upDone = true;
      bool upNow = dp & DPAD_UP, upWas = prevDpad & DPAD_UP;
      bool dnP = (dp & DPAD_DOWN) && !(prevDpad & DPAD_DOWN);
      int buzzOn = -1;
      if (upNow && !upWas) { upDownAt = millis(); upDone = false; }
      if (upNow && !upDone && millis() - upDownAt >= SUPER_HOLD_MS) {
        upDone = true;
        bool on = pickMode(M_SUPER);
        if (on) { pad->playDualRumble(0, 100, 0xFF, 0xFF); pad->playDualRumble(180, 100, 0xFF, 0xFF); pad->playDualRumble(360, 100, 0xFF, 0xFF); }  // 3 сильных — вкл
        else    pad->playDualRumble(0, 700, 0x80, 0x00);
        lastColor = 0xFFFFFFFF;
      }
      if (!upNow && upWas && !upDone) { upDone = true; buzzOn = pickMode(M_CLIMB); }
      if (dnP) buzzOn = pickMode(M_DESC);
      xSemaphoreTake(lock, portMAX_DELAY);
      if (buzzOn < 0 && hill && (int32_t)(millis() - hillUntil) > 0) { hill = 0; buzzOn = 0; }
      if (buzzOn < 0 && autoMode && cfg.auT && (int32_t)(millis() - hillUntil) > 0) { autoMode = false; buzzOn = 0; }
      xSemaphoreGive(lock);
      if (buzzOn == 1) buzz(2, false);
      if (buzzOn == 0) buzz(0, true);
      if (buzzOn >= 0) lastColor = 0xFFFFFFFF;
    }
    prevDpad = dp;

    // ○ — свободна (v0.9.13). СТОП — Options.
    if (pressed & BUTTON_A) {                          // ✕ в СТОПе — отпустить тормоз (катать руками)
      xSemaphoreTake(lock, portMAX_DELAY);
      bool st = estop, held = brakeHeld();
      xSemaphoreGive(lock);
      if (st && held) { releaseBrake(); pad->playDualRumble(0, 80, 0x40, 0x00); pad->playDualRumble(160, 80, 0x40, 0x00); }
    }
    if (miscPressed & MISC_BUTTON_START) {             // Options: СТОП -> СТАРТ; режим -> обычный СТАРТ; СТАРТ -> СТОП
      xSemaphoreTake(lock, portMAX_DELAY);
      bool st = estop, any = autoMode || hill || superMode;
      autoMode = false; hill = 0; superMode = false;
      xSemaphoreGive(lock);
      if (st)       { doArm(); pad->playDualRumble(0, 120, 0x60, 0x00); }
      else if (any) { pad->playDualRumble(0, 120, 0x60, 0x00); }
      else          { doStop(EV_STOP_PAD); pad->playDualRumble(0, 300, 0xFF, 0xFF); }
      lastColor = 0xFFFFFFFF;
    }
#ifndef DISPLAY_LINK
    if (btn & BUTTON_X) {                              // □ держат 2 с — Wi-Fi вкл/выкл
      if (pressed & BUTTON_X) { sqDownAt = millis(); sqDone = false; }
      if (!sqDone && millis() - sqDownAt >= WIFI_HOLD_MS) {
        sqDone = true;
        bool on = !wifiWant;
        wifiWant = on;
        flashUntil = millis() + 1500;
        lastColor = 0xFFFFFFFF;                        // после вспышки вернуть обычный цвет
        pad->setColorLED(0x9B, 0x30, 0xFF);
        if (on) { pad->playDualRumble(0, 120, 0x80, 0x00); pad->playDualRumble(250, 120, 0x80, 0x00); }  // 2 коротких — вкл
        else    pad->playDualRumble(0, 500, 0x80, 0x00);                                                // 1 длинная — выкл
      }
    }
#endif

    {                                                  // R1: нажал — дальний моргает, пока держишь; держать 2 с — дальний вкл/выкл
      bool r1 = btn & BUTTON_SHOULDER_R;
      if (pressed & BUTTON_SHOULDER_R) { r1DownAt = millis(); r1Done = false; }
      if (r1 && !r1Done && millis() - r1DownAt >= HIGH_HOLD_MS) {
        r1Done = true;
        uint8_t l = lightsOn ^ LT_HIGH;
        lightsOn = l;
        buzz(l & LT_HIGH ? 3 : 0, !(l & LT_HIGH));
      }
      highFlash = r1 && !r1Done;
    }

    if (pressed & BUTTON_Y) {                          // △ — автопилот (из любого режима, из СТОПа — сразу СТАРТ)
      bool on = pickMode(M_AUTO);
      pad->playDualRumble(0, 100, 0x40, 0x00);
      if (on) pad->playDualRumble(150, 100, 0x40, 0x00);
      lastColor = 0xFFFFFFFF;
    }

    float r2 = trig(pad->throttle()), l2 = trig(pad->brake());
    float sx = constrain(pad->axisX() / 512.0f, -1.0f, 1.0f);
    float dz = constrain(cfg.sDz, 5, 30) / 100.0f;
    float s = fabsf(sx) < dz ? 0 : (sx > 0 ? 1 : -1) * (fabsf(sx) - dz) / (1 - dz);
    if (r2 > 0.05f || l2 > 0.05f || s != 0 || btn || misc || dp) lastTouch = millis();   // для авто-аварийки

    xSemaphoreTake(lock, portMAX_DELAY);
    lastPad = millis();
    padOk = true;
    if (!cfg.ctl) driveInput(r2, l2, s, (btn & BUTTON_SHOULDER_L) != 0);   // ведёт телефон — с геймпада только СТОП и свет
    bool st = estop, au = autoMode, su = superMode;
    uint8_t hl = hill;
    xSemaphoreGive(lock);

    // Подсветка и лампочки — не чаще 5 раз в секунду (в SUPER — 20, для мигания) и только если что-то поменялось
    if (millis() - lastLed > (su ? 50u : 200u) && millis() > flashUntil) {
      lastLed = millis();
      uint32_t color = st ? 0xFF0000 : (au ? 0x0050FF : 0x00FF3C);
      // СПУСК — мигает зелёным, ПОДЪЁМ — мигает красным (в СТОПе — ровный красный)
      bool hOn = (millis() / 400) % 2 == 0;
      if (!st && hl == 1) color = hOn ? 0x00FF3C : 0x000000;
      if (!st && hl == 2) color = hOn ? 0xFF0000 : 0x000000;
      // Wi-Fi включён: раз в 2 с короткая фиолетовая вспышка (полоса у DualSense одноцветная,
      // поэтому режим и Wi-Fi показываем по очереди, режим — большую часть времени)
      if (wifiActive && !su && millis() % 2000 < 400) color = 0x9B30FF;
      // SUPER: часто мигает (зелёным, в СТОПе — красным)
      if (su && (millis() / 150) % 2) color = 0x000000;
      if (color != lastColor) { pad->setColorLED(color >> 16, (color >> 8) & 0xFF, color & 0xFF); lastColor = color; }
      uint8_t n = vbatPct < 0 ? 0 : (vbatPct == 0 ? 1 : (vbatPct + 19) / 20);   // 0..5 лампочек
      uint8_t leds = (1 << n) - 1;
      if (leds != lastLeds) { pad->setPlayerLEDs(leds); lastLeds = leds; }
      if (vbatPct >= 0 && vbatPct <= LOW_BAT_PCT && !lowWarned) { pad->playDualRumble(0, 600, 0xFF, 0x80); lowWarned = true; }
      if (vbatPct > LOW_BAT_PCT + 5) lowWarned = false;
      int b = pad->battery();                          // 0 = неизвестно, 1..255
      padBat = b == 0 ? -1 : (int)roundf((b - 1) / 254.0f * 100);
    }
  }
}

// ================== ВЕБ ==================
void sendStatus() {
  xSemaphoreTake(lock, portMAX_DELAY);
  bool stopped = estop, au = autoMode, ok = padOk, upd = updating, su = superMode;
  bool brk = estop && brakeHeld();
  char tw = (testWheel && millis() < testUntil) ? testWheel : '0';
  float thr = curThr, steer = steerOut, lo = leftOut, ro = rightOut;
  uint8_t hl = hill;
  long ht = (hill || (autoMode && cfg.auT)) ? max(0L, (long)(hillUntil - millis()) / 1000) : 0;
  long idleS = (millis() - lastTouch) / 1000;
  int rl0 = roleOut[0], rl1 = roleOut[1], rl2 = roleOut[2], rl3 = roleOut[3];
  Config c = cfg;
  xSemaphoreGive(lock);
  int padState = ok ? 1 : (havePadAddr ? 0 : 2);   // 1 подключён, 0 нет, 2 жду новый

  static char buf[2000];   // v1.2.31: больше настроек (одна веб-задача — static можно)
  snprintf(buf, sizeof(buf),
    "{\"e\":%d,\"a\":%d,\"upd\":%d,\"thr\":%d,\"str\":%d,\"kmh\":%.1f,\"v\":%.1f,\"pct\":%d,\"pad\":%d,\"pb\":%d,"
    "\"up\":%lu,\"rr\":\"%s\",\"bad\":%d,\"lb\":\"%s\",\"run\":%d,\"sup\":%d,\"tw\":\"%c\","
    "\"ver\":\"" VERSION "\",\"h\":%d,\"ht\":%ld,\"lo\":%d,\"ro\":%d,\"brk\":%d,\"id\":%ld,\"rl\":[%d,%d,%d,%d],"
    "\"cfg\":{\"max\":%d,\"cru\":%d,\"rev\":%d,\"str\":%d,\"ast\":%d,\"acc\":%d,\"cst\":%d,\"sht\":%d,\"shp\":%d,\"kck\":%d,"
    "\"ldr\":%d,\"ltl\":%d,\"lbr\":%d,\"lth\":%d,\"lhi\":%d,\"lhz\":%d,\"hzm\":%d,\"lbn\":%d,\"lbo\":%d,"
    "\"clP\":%d,\"clA\":%d,\"clT\":%d,\"clH\":%d,\"dsP\":%d,\"dsA\":%d,\"dsS\":%d,\"dsB\":%d,\"dsT\":%d,\"dsH\":%d,"
    "\"suP\":%d,\"suA\":%d,\"suS\":%d,\"auT\":%d,\"ctl\":%d,\"lmp\":%d,\"w0\":%d,\"w1\":%d,\"w2\":%d,\"w3\":%d,\"w4\":%d,\"w5\":%d,\"srk\":%d,\"sst\":%d,\"smn\":%d,\"sdz\":%d,"
    "\"cSt\":%d,\"cRk\":%d,\"cAs\":%d,\"dSt\":%d,\"dRk\":%d,\"dAs\":%d,\"uSt\":%d,\"uRk\":%d,\"aSt\":%d,\"aRk\":%d,\"aAs\":%d,\"hHc\":%d,\"hHd\":%d,\"hHt\":%d}}",
    stopped, au, upd, (int)roundf(thr * 100), (int)roundf(steer * 100), fabsf(thr) * FULL_SPEED_KMH, vbat, vbatPct,
    otaQuiet && !ok ? 3 : padState, padBat, (unsigned long)(millis() / 1000), resetWhy, badResets, lastBad,
    (int)lightsOn, (int)su, tw,
    (int)hl, ht, (int)roundf(lo * 100), (int)roundf(ro * 100), (int)brk, idleS, rl0, rl1, rl2, rl3,
    c.maxSpd, c.cruise, c.rev, c.steer, c.assist, c.accel, c.coast, c.holdT, c.holdP, c.kick,
    c.bDrl, c.bTail, c.bBrake, c.bTailHi, c.bHigh, c.bHaz, c.hazMin, c.brkOn, c.brkOff,
    c.clP, c.clA, c.clT, c.clH, c.dsP, c.dsA, c.dsS, c.dsB, c.dsT, c.dsH, c.suP, c.suA, c.suS, c.auT, c.ctl,
    c.lMap, c.wLF, c.wLR, c.wRF, c.wRR, c.wSR, c.wSL, c.sRk, c.sSt, c.sMn, c.sDz,
    c.cSt, c.cRk, c.cAs, c.dSt, c.dRk, c.dAs, c.uSt, c.uRk, c.aSt, c.aRk, c.aAs, c.hHc, c.hHd, c.hHt);
  server.send(200, "application/json", buf);
}

// ---- калибровки: одна страница без перезагрузок, кнопки шлют fetch ----
const char CAL_CSS[] = "body{font-family:sans-serif;background:#0b0f1a;color:#eef2ff;margin:12px;font-size:17px}"
  ".c{background:#151a2b;border-radius:14px;padding:12px;margin:10px 0}h3{margin:2px 0 6px;font-size:21px}"
  "button{font:inherit;border:0;border-radius:12px;color:#fff;cursor:pointer}"
  ".go{width:100%;padding:16px;font-size:19px;font-weight:700;background:#2d3a7a;margin-top:8px}.go.on{background:#c77d10}"
  ".g{display:grid;grid-template-columns:1fr 1fr;gap:6px;margin-top:8px}.a{padding:14px 4px;background:#2a2f45;font-size:15px}"
  ".a.sel{background:#1f7a52;outline:2px solid #4e4}.a.no.sel{background:#7a1f2f;outline:2px solid #f66}"
  ".sv{width:100%;padding:18px;font-size:20px;font-weight:800;background:#1f7a52;margin-top:8px}.sv:disabled{background:#333;color:#888}"
  ".ok{color:#4e4}.bad{color:#f66}.warn{color:#fc4}.s{color:#99a;font-size:14px}a{color:#7c8cff}";

const char MOTORS_PAGE[] = R"HTML(<!DOCTYPE html><html lang=ru><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>
<title>BabyCar — калибровка управления</title><link rel=stylesheet href='/cal.css'></head><body>
<h2>Калибровка управления</h2>
<p class=warn>Подними машинку: колёса не должны касаться пола!</p>
<p class=s>Жми «Крутить» — крутится только этот провод, 1.5 с. Сразу жми ответ под ним.</p>
<div id=L></div>
<button class=sv id=sv disabled>СОХРАНИТЬ</button>
<p id=msg></p><p><a href='/'>← На главную</a></p>
<script>
const W=['D26','D25','D33','D32','D14','D27'];
const A=['Руль вправо','Руль влево','Левое вперёд','Левое назад','Правое вперёд','Правое назад','Ничего'];
const AOR=[2,3,4,5,0,1];
let ans=[-1,-1,-1,-1,-1,-1],cur=null;
const $=id=>document.getElementById(id);
function say(t,c){$('msg').innerHTML='<span class='+c+'>'+t+'</span>';}
function now(k){if(!cur)return'?';for(let r=0;r<6;r++)if(cur[r]==k)return A[AOR[r]];return'?';}
function build(){let h='';for(let k=0;k<6;k++){
 h+=`<div class=c><h3>Провод ${W[k]}</h3><div class=s id=n${k}>Сейчас записано: ${now(k)}</div><button class=go id=s${k} onclick="spin(${k})">Крутить ${W[k]}</button><div class=g>`;
 for(let a=0;a<7;a++)h+=`<button class="a${a==6?' no':''}" id=a${k}_${a} onclick="pick(${k},${a})">${A[a]}</button>`;
 h+='</div></div>';}
 $('L').innerHTML=h;upd();}
function upd(){for(let k=0;k<6;k++){$('n'+k).textContent='Сейчас записано: '+now(k);for(let a=0;a<7;a++)$('a'+k+'_'+a).classList.toggle('sel',ans[k]==a);}
 const n=ans.filter(x=>x>=0).length;$('sv').disabled=n==0;$('sv').textContent='СОХРАНИТЬ (отвечено '+n+' из 6)';}
function spin(k){const b=$('s'+k);b.classList.add('on');b.textContent='Крутится…';
 fetch('/mspin?k='+k).then(r=>r.text()).then(t=>{if(t!='ok')say(t,'bad');}).catch(()=>say('Нет связи с машинкой','bad'));
 setTimeout(()=>{b.classList.remove('on');b.textContent='Крутить '+W[k];},1600);}
function pick(k,a){ans[k]=a;upd();}
$('sv').onclick=()=>{fetch('/msave?a='+ans.join(',')).then(r=>r.json()).then(j=>{say(j.msg,j.ok?'ok':'bad');if(j.ok){cur=j.w;ans=[-1,-1,-1,-1,-1,-1];upd();}}).catch(()=>say('Нет связи с машинкой','bad'));};
build();
fetch('/mstate').then(r=>r.json()).then(j=>{cur=j.w;upd();}).catch(()=>{});
</script></body></html>)HTML";

const char DIAG_PAGE[] = R"HTML(<!DOCTYPE html><html lang=ru><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>
<title>BabyCar — диагностика</title><link rel=stylesheet href='/cal.css'>
<style>.pin{padding:8px 0;border-bottom:1px solid #263}.pin b{display:block}.res{margin-top:8px;font-size:16px}.g3{display:grid;grid-template-columns:1fr 1fr;gap:6px}</style></head><body>
<h2>Диагностика</h2>
<div class=c id=info>Загрузка…</div>
<div class=c><h3>1. Провода от ESP</h3><div id=pins>Проверяю…</div><div id=pairs></div>
<button class=go onclick="pins()">Проверить ещё раз</button></div>
<div class=c><h3>2. Каждый провод мотора — 1.5 с</h3><p class=warn>Подними машинку!</p>
<div class=g3 id=wires></div><div class=res id=rw></div></div>
<div class=c><h3>3. Моторы по ролям — 1.5 с</h3><p class=s>По калибровке управления. Не туда — пройди её заново.</p>
<div class=g3 id=roles></div><div class=res id=rr></div></div>
<div class=c><h3>4. Свет — горит 1 с, потом мигает</h3><div class=g3 id=lights></div><div class=res id=rl></div></div>
<div class=c><h3>5. Для мультиметра</h3><button class=go onclick="en(1)">EN = 3.3 В на 30 с</button><button class=go onclick="en(0)">Выключить</button><div class=res id=re></div></div>
<p><a href='/'>← На главную</a></p>
<script>
const $=id=>document.getElementById(id);
const W=['D26','D25','D33','D32','D14','D27'];
const R=[['s','Руль вправо'],['S','Руль влево'],['l','Левое вперёд'],['L','Левое назад'],['r','Правое вперёд'],['R','Правое назад']];
const LO=['1 — D23','2 — D19','3 — D21','4 — D22'];
let busy=false;
function out(id,j){$(id).innerHTML='<span class='+j.c+'>'+j.msg+'</span>';}
function run(btn,url,id,txt){if(busy)return;busy=true;const t=btn.textContent;btn.classList.add('on');btn.textContent=txt;$(id).innerHTML='';
 fetch(url).then(r=>r.json()).then(j=>out(id,j)).catch(()=>out(id,{c:'bad',msg:'Нет связи с машинкой'})).finally(()=>{busy=false;btn.classList.remove('on');btn.textContent=t;});}
let h='';W.forEach((w,k)=>h+=`<button class=go onclick="run(this,'/dspin?m=${'abcdef'[k]}','rw','Крутится…')">Провод ${w}</button>`);$('wires').innerHTML=h;
h='';R.forEach(r=>h+=`<button class=go onclick="run(this,'/dspin?m=${r[0]}','rr','Крутится…')">${r[1]}</button>`);$('roles').innerHTML=h;
h='';LO.forEach((l,k)=>h+=`<button class=go onclick="run(this,'/dlight?k=${k}','rl','Горит…')">Выход ${l}</button>`);$('lights').innerHTML=h;
function en(on){fetch('/den?on='+on).then(r=>r.json()).then(j=>out('re',j)).catch(()=>out('re',{c:'bad',msg:'Нет связи'}));}
function pins(){$('pins').textContent='Проверяю…';$('pairs').innerHTML='';
 fetch('/dpins').then(r=>r.json()).then(j=>{
  let i='АКБ: <b>'+j.v.toFixed(1)+' В</b> ('+(j.pct<0?'?':j.pct+'%')+')';
  if(j.v<6)i+=' <span class=bad>— делитель D34 не подключён</span>';else if(j.v<10.5)i+=' <span class=warn>— разряжена</span>';
  i+='<br>Геймпад: '+(j.pad?'<b class=ok>подключён</b>':'<b class=warn>не подключён</b>');
  i+='<br>Последний запуск: <b>'+j.rst+'</b>, сбоев: '+j.badr+(j.badr?' (последний: '+j.last+')':'');
  $('info').innerHTML=i;
  if(!j.p){$('pins').innerHTML='<span class=warn>Идёт обновление прошивки</span>';return;}
  $('pins').innerHTML=j.p.pins.map(x=>`<div class=pin><b>${x.n}</b><span class=${x.c}>${x.v}</span></div>`).join('');
  let p=j.p.pairs.map(x=>`<div class=bad>Замкнуты: ${x}</div>`).join('');
  p+=j.p.bad?'<p class=bad>Есть проблема (красное). Сними провод с этого пина и проверь ещё раз: стало OK — виноват провод/драйвер, осталось красным — сгорел пин ESP.</p>':'<p class=ok>Провода от ESP в порядке.</p>';
  $('pairs').innerHTML=p;
 }).catch(()=>{$('pins').innerHTML='<span class=bad>Нет связи с машинкой</span>';});}
pins();
</script></body></html>)HTML";

const char LIGHTS_PAGE[] = R"HTML(<!DOCTYPE html><html lang=ru><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>
<title>BabyCar — калибровка света</title><link rel=stylesheet href='/cal.css'></head><body>
<h2>Калибровка света</h2>
<p class=s>Жми «Мигнуть» — мигает только этот выход, 4 с. Сразу жми, что мигает. Где модуля нет — «Ничего не горит».</p>
<div id=L></div>
<button class=sv id=sv disabled>СОХРАНИТЬ</button>
<p id=msg></p><p><a href='/'>← На главную</a></p>
<script>
const O=['Выход 1 — D23','Выход 2 — D19','Выход 3 — D21','Выход 4 — D22'];
const A=['ДХО','Поворотники / аварийка','Фары + задние','Дальний','Ничего не горит'];
let ans=[-1,-1,-1,-1],cur=null;
const $=id=>document.getElementById(id);
function say(t,c){$('msg').innerHTML='<span class='+c+'>'+t+'</span>';}
function now(o){if(cur==null)return'?';for(let r=0;r<4;r++)if(((cur>>(2*r))&3)==o)return A[r];return'?';}
function build(){let h='';for(let o=0;o<4;o++){
 h+=`<div class=c><h3>${O[o]}</h3><div class=s id=n${o}></div><button class=go id=s${o} onclick="blink(${o})">Мигнуть</button><div class=g>`;
 for(let a=0;a<5;a++)h+=`<button class="a${a==4?' no':''}" id=a${o}_${a} onclick="pick(${o},${a})">${A[a]}</button>`;
 h+='</div></div>';}
 $('L').innerHTML=h;upd();}
function upd(){for(let o=0;o<4;o++){$('n'+o).textContent='Сейчас записано: '+now(o);for(let a=0;a<5;a++)$('a'+o+'_'+a).classList.toggle('sel',ans[o]==a);}
 const n=ans.filter(x=>x>=0).length;$('sv').disabled=n==0;$('sv').textContent='СОХРАНИТЬ (отвечено '+n+' из 4)';}
function blink(o){const b=$('s'+o);b.classList.add('on');b.textContent='Мигает…';
 fetch('/lblink?k='+o).catch(()=>say('Нет связи с машинкой','bad'));
 setTimeout(()=>{b.classList.remove('on');b.textContent='Мигнуть';},4000);}
function pick(o,a){ans[o]=a;upd();}
$('sv').onclick=()=>{fetch('/lsave?a='+ans.join(',')).then(r=>r.json()).then(j=>{say(j.msg,j.ok?'ok':'bad');if(j.ok){cur=j.m;ans=[-1,-1,-1,-1];upd();}}).catch(()=>say('Нет связи с машинкой','bad'));};
build();
fetch('/lstate').then(r=>r.json()).then(j=>{cur=j.m;upd();}).catch(()=>{});
</script></body></html>)HTML";


void handleSet() {             // /set?max=40 — можно несколько параметров сразу
  bool ok = false;
  xSemaphoreTake(lock, portMAX_DELAY);
  for (const Range& r : RANGES) {
    if (!server.hasArg(r.key)) continue;
    bool dir = r.key[0] == 'w';
    if (dir && !estop) continue;           // направление моторов — только в СТОПе
    if (!strcmp(r.key, "ctl") && server.arg(r.key).toInt() != cfg.ctl) stopLocked(0);   // сменили, чем управлять, — СТОП
    cfg.*(r.field) = constrain(server.arg(r.key).toInt(), r.lo, r.hi);
    ok = true;
  }
  if (ok) { cfgDirty = true; cfgChangedAt = millis(); }
  xSemaphoreGive(lock);
  if (ok) sendStatus(); else server.send(400, "text/plain", "bad");
}

// ---- обновление прошивки по Wi-Fi ----
bool otaOk = false;
String otaMsg;

bool otaAuth() {
  if (server.authenticate(OTA_USER, OTA_PASS)) return true;
  server.requestAuthentication(BASIC_AUTH, "BabyCar", "Нужен пароль");
  return false;
}

void handleUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    otaOk = false;
    if (!server.authenticate(OTA_USER, OTA_PASS)) { otaMsg = "Неверный пароль"; return; }
    xSemaphoreTake(lock, portMAX_DELAY);
    bool stopped = estop;
    if (stopped) updating = true;
    xSemaphoreGive(lock);
    if (!stopped) { otaMsg = "Машинка не в режиме СТОП. Нажми СТОП и попробуй снова."; return; }
    doStop(0);
    otaQuiet = true; otaQuietAt = millis();
    esp_coex_preference_set(ESP_COEX_PREFER_WIFI);   // геймпада нет — весь эфир Wi-Fi
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) { otaMsg = String("Ошибка: ") + Update.errorString(); updating = false; return; }
    fwReset();
    otaOk = true;
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (otaOk) fwFeed(up.buf, up.currentSize);
    if (otaOk && Update.write(up.buf, up.currentSize) != up.currentSize) {
      otaMsg = String("Ошибка записи: ") + Update.errorString();
      Update.abort(); otaOk = false; updating = false;
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (otaOk && fwCheck()) { Update.abort(); otaOk = false; updating = false; otaMsg = fwErr; }
    if (otaOk) {
      if (Update.end(true)) otaMsg = "Готово! Машинка перезагружается. Через 10 секунд подключись к Wi-Fi BabyCar.";
      else { otaMsg = String("Ошибка: ") + Update.errorString(); otaOk = false; updating = false; }
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (otaOk) Update.abort();
    otaMsg = "Загрузка прервалась, прошивка не изменилась.";
    otaOk = false; updating = false;
  }
}

void handleUpdateDone() {
  if (!otaAuth()) return;
  server.send(otaOk ? 200 : 409, "text/plain; charset=utf-8", otaMsg);
  if (otaOk) { delay(500); ESP.restart(); }
  updating = false;
  esp_coex_preference_set(ESP_COEX_PREFER_BALANCE);
  otaQuiet = false;            // не получилось — геймпад сразу снова можно подключить
}

void handleUpdatePage() {
  if (!otaAuth()) return;
  doStop(0);                    // открыл страницу обновления -> машинка в СТОП
  // Геймпад НЕ отключаем: только на время самой заливки (handleUpload), иначе страница блокировала привязку.
  String page = FPSTR(UPDATE_PAGE);
  page.replace("%VER%", VERSION);
  server.send(200, "text/html", page);
}

#ifdef DISPLAY_LINK
// ================== СВЯЗЬ С ДИСПЛЕЕМ ==================
// Строки "$текст*XX" (XX — XOR байтов текста): H<id>,/путь — запрос как к сайту; V,<сотые В> — АКБ с дисплея;
// UPD,<размер>,<md5> — заливка прошивки блоками (как в линии v1).
uint16_t crc16(const uint8_t* d, size_t n, uint16_t crc = 0xFFFF) {   // CRC-16/CCITT-FALSE
  while (n--) {
    crc ^= (uint16_t)(*d++) << 8;
    for (int i = 0; i < 8; i++) crc = crc & 0x8000 ? (crc << 1) ^ 0x1021 : crc << 1;
  }
  return crc;
}
void linkSendRaw(const char* payload) {
  uint8_t cs = 0;
  for (const char* p = payload; *p; p++) cs ^= (uint8_t)*p;
  char b[120];
  snprintf(b, sizeof(b), "$%s*%02X\n", payload, cs);
  Link.print(b);
}
bool upMode = false;
uint16_t upSeq = 0;
uint32_t upLastByte = 0;
void upExit(bool ok) {
  if (!ok) { Update.abort(); Serial.println("Обновление: ошибка, прошивка не изменилась"); }
  Link.flush();
  delay(20);
  Link.updateBaudRate(LINK_BAUD);
  upMode = false;
  xSemaphoreTake(lock, portMAX_DELAY);
  updating = false;
  xSemaphoreGive(lock);
}
void startUpdate(uint32_t size, const char* md5) {
  xSemaphoreTake(lock, portMAX_DELAY);
  bool stopped = estop;
  if (stopped) updating = true;
  xSemaphoreGive(lock);
  if (!stopped) { linkSendRaw("UR,0,Сначала СТОП"); return; }
  doStop(0);
  if (!Update.begin(size ? size : UPDATE_SIZE_UNKNOWN)) {
    char b[80]; snprintf(b, sizeof(b), "UR,0,%s", Update.errorString());
    linkSendRaw(b);
    xSemaphoreTake(lock, portMAX_DELAY); updating = false; xSemaphoreGive(lock);
    return;
  }
  if (md5 && strlen(md5) == 32) Update.setMD5(md5);
  fwReset();
  linkSendRaw("UR,1");
  Link.flush();
  delay(30);
  Link.updateBaudRate(LINK_FAST);
  upMode = true; upSeq = 0; upLastByte = millis();
  Serial.printf("Обновление: начато, %u байт\n", (unsigned)size);
}
// Блоки: A5 seq(2) len(2) data[len] crc16(2), little-endian. len = 0 — конец. Ответ K / N / D / F.
void upPoll() {
  static uint8_t buf[1024 + 7];
  static size_t got = 0;
  static uint32_t blockStart = 0;
  while (Link.available()) {
    int c = Link.read();
    upLastByte = millis();
    if (got == 0) { if (c != 0xA5) continue; blockStart = millis(); }
    buf[got++] = (uint8_t)c;
    if (got < 5) continue;
    uint16_t len = buf[3] | (buf[4] << 8);
    if (len > 1024) { got = 0; Link.write('N'); continue; }
    if (got < (size_t)len + 7) continue;
    got = 0;
    uint16_t seq = buf[1] | (buf[2] << 8);
    uint16_t crc = buf[5 + len] | (buf[6 + len] << 8);
    if (crc16(buf + 1, 4 + len) != crc) { Link.write('N'); continue; }
    if (seq == (uint16_t)(upSeq - 1)) { Link.write('K'); continue; }   // повтор — подтверждение потерялось
    if (seq != upSeq) { Link.write('N'); continue; }
    if (len == 0) {
      if (fwCheck()) {                                 // чужая или не новее — не записываем
        Serial.printf("Обновление: %s\n", fwErr);
        Update.abort(); Link.write('F'); upExit(false); return;
      }
      if (Update.end(true)) {
        Serial.println("Обновление: готово, перезапуск");
        Link.write('D'); Link.flush();
        delay(200);
        ESP.restart();
      }
      Serial.printf("Обновление: %s\n", Update.errorString());
      Link.write('F');
      upExit(false);
      return;
    }
    fwFeed(buf + 5, len);
    if (Update.write(buf + 5, len) != len) { Link.write('F'); upExit(false); return; }
    upSeq++;
    Link.write('K');
  }
  if (got && millis() - blockStart > 300) got = 0;     // недособранный блок — дисплей повторит
  if (millis() - upLastByte > 5000) upExit(false);     // дисплей пропал
}
void linkLine(char* s) {
  linkSeenAt = millis();
  if (s[0] == 'H') {
    char* c = strchr(s, ',');
    if (c) server.dispatch(atoi(s + 1), c + 1);
  } else if (s[0] == 'V' && s[1] == ',') {
    dispV = atoi(s + 2) / 100.0f;
    char* c = strchr(s + 2, ',');
    dispPct = c ? constrain(atoi(c + 1), -1, 100) : -1;   // v1.2.22: дисплей шлёт и свой %
    dispVAt = millis();
  } else if (!strncmp(s, "UPD,", 4)) {
    char* a = s + 4;
    char* c = strchr(a, ',');
    if (c) *c = 0;
    startUpdate(strtoul(a, nullptr, 10), c ? c + 1 : nullptr);
  }
}
void linkPoll() {
  static char line[600];
  static size_t n = 0;
  if (upMode) { upPoll(); return; }
  while (Link.available()) {
    char c = Link.read();
    if (c == '$') { n = 0; line[n++] = c; continue; }
    if (c == '\n' || c == '\r') {
      line[n] = 0;
      char* star = strrchr(line, '*');
      if (n > 4 && line[0] == '$' && star && strlen(star) == 3) {
        uint8_t cs = 0;
        for (char* p = line + 1; p < star; p++) cs ^= (uint8_t)*p;
        if (cs == strtoul(star + 1, nullptr, 16)) { *star = 0; linkLine(line + 1); if (upMode) { n = 0; return; } }
      }
      n = 0;
      continue;
    }
    if (n && n < sizeof(line) - 1) line[n++] = c;
  }
}
#endif

// Веб-сервер в своей задаче: если телефон подвиснет на плохой связи,
// геймпад и моторы продолжают работать.
uint32_t rebootAt = 0;
#ifdef DISPLAY_LINK
// v1.2.21: «выключить» с дисплея — глубокий сон. Раз в SLEEP_POLL_S просыпаемся на миг и слушаем провод:
// дисплей шлёт WAKE — запускаемся как обычно (в СТОПе). Ног для пробуждения нет, поэтому так.
uint32_t sleepAt = 0;
RTC_DATA_ATTR uint8_t rtcSleep = 0;
const uint32_t SLEEP_POLL_S = 3;
void flushLog();
void goDeepSleep() {
  flushLog();                                      // журнал — во флеш до сна
  digitalWrite(PIN_EN, LOW);                       // драйверы выкл (и резистор 10к держит EN внизу во сне)
  for (int ch = 0; ch < 6; ch++) ledcWrite(ch, 0);
  for (int r = 0; r < 4; r++) ledcWrite(LIGHT_CH0 + r, 0);
  Serial.println("Сон");
  Link.flush();
  rtcSleep = 1;
  esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_POLL_S * 1000000ULL);
  esp_deep_sleep_start();
}
void sleepCheck() {                                // самое начало setup: спали — ждём WAKE 60 мс, иначе снова спать
  if (!rtcSleep || esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_TIMER) { rtcSleep = 0; return; }
  Link.begin(LINK_BAUD, SERIAL_8N1, LINK_RX, LINK_TX);
  const char* w = "WAKE"; int st = 0;
  uint32_t t0 = millis();
  while (millis() - t0 < 60) {
    while (Link.available()) {
      char c = Link.read();
      st = c == w[st] ? st + 1 : (c == 'W' ? 1 : 0);
      if (st == 4) { rtcSleep = 0; Link.end(); return; }
    }
    delay(1);
  }
  esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_POLL_S * 1000000ULL);
  esp_deep_sleep_start();
}
#endif

void webTask(void*) {
  server.collectHeaders(nullptr, 0);   // без этого сервер не видит пароль (заголовок Authorization)
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });   // прямо из флеша, без копии в память
  server.on("/s", sendStatus);
  server.on("/set", handleSet);
  server.on("/stop", [] { doStop(server.hasArg("s") ? 0 : EV_STOP_WEB); sendStatus(); });   // v1.2.31: ?s=1 — открыли Калибровку/Сервис, в журнал не пишем
  server.on("/brake", [] { releaseBrake(); sendStatus(); });   // отпустить тормоз (только в СТОПе)
  server.on("/log", sendLog);
  server.on("/logclr", [] { clearLog(); sendLog(); });
  server.on("/arm", [] {
    if (cfg.ctl && millis() - lastPhone > PHONE_STOP_MS) { server.send(409, "text/plain; charset=utf-8", "Открой управление на телефоне"); return; }
    doArm(); sendStatus();
  });
  // v1.2.26: /drv?c=<телефон>&t=-100..100&s=-100..100 — газ и руль с телефона, 10 раз в секунду
  server.on("/drv", [] {
    if (!cfg.ctl) { server.send(409, "text/plain; charset=utf-8", "Управление — с геймпада"); return; }
    uint32_t id = strtoul(server.arg("c").c_str(), nullptr, 10), now = millis();
    float t = constrain(server.arg("t").toInt(), -100, 100) / 100.0f, s = constrain(server.arg("s").toInt(), -100, 100) / 100.0f;
    const char* r = "ok";
    xSemaphoreTake(lock, portMAX_DELAY);
    if (id != phoneId && !estop && now - lastPhone < PHONE_STOP_MS) r = "busy";   // уже ведёт другой телефон
    else {
      phoneId = id; lastPhone = now; superMode = false; autoMode = false;
      if (hill && (int32_t)(now - hillUntil) > 0) hill = 0;                        // горка сама выключается по времени
      driveInput(t > 0 ? t : 0, t < 0 ? -t : 0, s, false);
      if (t != 0 || s != 0) lastTouch = now;
    }
    xSemaphoreGive(lock);
#ifdef DISPLAY_LINK
    server.send(r[0] == 'o' ? 200 : 423, "text/plain", r);
#else                                         // без дисплея состояние отдаём сами
    char b[128];
    snprintf(b, sizeof(b), "{\"on\":1,\"e\":%d,\"ctl\":1,\"thr\":%d,\"h\":%d,\"lt\":%d,\"kmh\":%.1f,\"pct\":%d}",
             (int)estop, (int)roundf(curThr * 100), (int)hill, (int)lightsOn, fabsf(curThr) * FULL_SPEED_KMH, vbatPct);
    server.send(r[0] == 'o' ? 200 : 423, "application/json", b);
#endif
  });
  server.on("/mode", [] {                    // /mode?m=2 подъём, 3 спуск (ещё раз — выкл), 0 — обычная езда; только с телефона и не из СТОПа
    if (!cfg.ctl || estop) { server.send(409, "text/plain; charset=utf-8", "Сначала СТАРТ"); return; }
    int m = server.arg("m").toInt();
    if (m == M_CLIMB || m == M_DESC) pickMode(m);
    else { xSemaphoreTake(lock, portMAX_DELAY); hill = 0; xSemaphoreGive(lock); }
    sendStatus();
  });
  server.on("/test", [] {      // /test?w=L или R — крутить колесо, пока шлют запросы (только в СТОПе); w=0 — стоп
    String w = server.arg("w");
    const char* msg;
    xSemaphoreTake(lock, portMAX_DELAY);
    if (w == "0") { testUntil = 0; msg = "ok"; }
    else if (!estop) msg = "Сначала СТОП";
    else if (updating) msg = "Идёт обновление";
    else if (w == "L" || w == "R") { testWheel = w[0]; testUntil = millis() + TEST_MS; msg = "ok"; }
    else msg = "?";
    xSemaphoreGive(lock);
    server.send(200, "text/plain; charset=utf-8", msg);
  });
  server.on("/pair", [] { doStop(0); pairRequest = true; sendStatus(); });
#ifndef DISPLAY_LINK
  server.on("/i18n.js", [] { server.send_P(200, "text/javascript; charset=utf-8", I18N_JS); });
  server.on("/lang.json", [] {               // язык выбирают на сайте, помнит телефон
    String l = server.arg("l");
    server.send_P(200, "application/json; charset=utf-8", l == "uk" ? LANG_UK : l == "en" ? LANG_EN : l == "es" ? LANG_ES : "{\"l\":\"ru\"}");
  });
#endif
  server.on("/cal.css", [] { server.sendHeader("Cache-Control", "max-age=600"); server.send(200, "text/css", CAL_CSS); });
  server.on("/motors", [] { doStop(0); server.send(200, "text/html", MOTORS_PAGE); });
  server.on("/mstate", [] {
    xSemaphoreTake(lock, portMAX_DELAY);
    int w[6] = {cfg.wLF, cfg.wLR, cfg.wRF, cfg.wRR, cfg.wSR, cfg.wSL};
    xSemaphoreGive(lock);
    if (!wireMapValid(w)) for (int i = 0; i < 6; i++) w[i] = i;
    bool ident = true;
    for (int i = 0; i < 6; i++) if (w[i] != i) ident = false;
    char b[70]; snprintf(b, sizeof(b), "{\"w\":[%d,%d,%d,%d,%d,%d],\"c\":%d}", w[0], w[1], w[2], w[3], w[4], w[5], (wCalDone || !ident) ? 1 : 0);
    server.send(200, "application/json", b);
  });
  server.on("/mspin", [] {     // крутить ОДИН провод 1.5 с (моторы крутит своя задача), ответ сразу
    doStop(0);
    int k = constrain(server.arg("k").toInt(), 0, 5);
    xSemaphoreTake(lock, portMAX_DELAY);
    bool ok = !updating;
    bool steerWire = server.hasArg("r") && (k == cfg.wSR || k == cfg.wSL);   // проверка части: руль — с силой езды
    if (ok) { diagPw = steerWire ? cfg.steer / 100.0f : 0.40f; diagBase = diagVolts(); diagSum = 0; diagN = 0; diagStart = millis(); diagUntil = diagStart + 1500; diagEnUntil = 0; diagM = 'a' + k; }
    xSemaphoreGive(lock);
    server.send(200, "text/plain", ok ? "ok" : "Идёт обновление прошивки");
  });
  server.on("/msave", [] {     // a=6 ответов через запятую (0 руль вправо … 5 правое назад, 6 ничего)
    static const char* ANS[7] = {"Руль вправо", "Руль влево", "Левое вперёд", "Левое назад", "Правое вперёд", "Правое назад", "Ничего"};
    static const int ROLE_OF[6] = {4, 5, 0, 1, 2, 3};
    int a[6] = {-1, -1, -1, -1, -1, -1};
    String q = server.arg("a");
    for (int k = 0, pos = 0; k < 6 && pos <= (int)q.length(); k++) {
      int c = q.indexOf(',', pos); if (c < 0) c = q.length();
      a[k] = q.substring(pos, c).toInt(); pos = c + 1;
    }
    static const char* ROLE_NAME[6] = {"Левое вперёд", "Левое назад", "Правое вперёд", "Правое назад", "Руль вправо", "Руль влево"};
    int w[6] = {-1, -1, -1, -1, -1, -1};
    bool used[6] = {false, false, false, false, false, false};
    String why;
    for (int k = 0; k < 6; k++) {
      if (a[k] < 0 || a[k] > 5) continue;                // без ответа или «ничего» — провод свободен
      int r = ROLE_OF[a[k]];
      if (w[r] >= 0) { why += String("«") + ANS[a[k]] + "» на двух проводах (D" + MP[w[r]] + " и D" + MP[k] + "), взял D" + MP[w[r]] + ". "; continue; }
      w[r] = k; used[k] = true;
    }
    String miss;
    for (int r = 0; r < 6; r++) if (w[r] < 0) {           // не найдено — даём любой свободный провод, чтобы карта была целой
      if (miss.length()) miss += ", ";
      miss += ROLE_NAME[r];
      for (int k = 0; k < 6; k++) if (!used[k]) { w[r] = k; used[k] = true; break; }
    }
    if (miss.length()) why += "Не найдено: " + miss + ". Подключишь — пройди эти провода ещё раз. ";
    bool ok = wireMapValid(w);
    xSemaphoreTake(lock, portMAX_DELAY);
    if (ok && !estop) { ok = false; why = "Нажми СТОП. "; }
    if (ok) { cfg.wLF = w[0]; cfg.wLR = w[1]; cfg.wRF = w[2]; cfg.wRR = w[3]; cfg.wSR = w[4]; cfg.wSL = w[5]; cfgDirty = true; cfgChangedAt = millis(); }
    bool firstCal = ok && !wCalDone;
    if (ok) wCalDone = true;
    int c[6] = {cfg.wLF, cfg.wLR, cfg.wRF, cfg.wRR, cfg.wSR, cfg.wSL};
    xSemaphoreGive(lock);
    if (firstCal) { Preferences p; p.begin("babycar", false); p.putBool("wcal", true); p.end(); }
    String j = String("{\"ok\":") + (ok ? "true" : "false") + ",\"msg\":\""
      + (ok ? "Сохранено! " + why + "Проверь с геймпада: R2 — оба колеса вперёд, стик влево — руль влево." : "Не сохранено: " + why)
      + "\",\"w\":[" + c[0] + "," + c[1] + "," + c[2] + "," + c[3] + "," + c[4] + "," + c[5] + "]}";
    server.send(200, "application/json", j);
  });
  server.on("/lights", [] { server.send(200, "text/html", LIGHTS_PAGE); });
  server.on("/lstate", [] { server.send(200, "application/json", String("{\"m\":") + cfg.lMap + "}"); });
  server.on("/lblink", [] {    // мигать одним выходом 4 с
    int k = constrain(server.arg("k").toInt(), 0, 3);
    lxSteadyUntil = millis(); lxUntil = millis() + 4000; lxOut = k;
    server.send(200, "text/plain", "ok");
  });
  server.on("/lsave", [] {     // a=4 ответа (0 ДХО, 1 поворотники, 2 фары, 3 дальний, 4 ничего, -1 нет ответа)
    int a[4] = {-1, -1, -1, -1};
    String q = server.arg("a");
    for (int k = 0, pos = 0; k < 4 && pos <= (int)q.length(); k++) {
      int c = q.indexOf(',', pos); if (c < 0) c = q.length();
      a[k] = q.substring(pos, c).toInt(); pos = c + 1;
    }
    int ph[4] = {-1, -1, -1, -1};
    bool used[4] = {false, false, false, false}, bad = false;
    for (int o = 0; o < 4; o++) {
      if (a[o] < 0 || a[o] > 3) continue;
      if (ph[a[o]] >= 0) bad = true;
      ph[a[o]] = o; used[o] = true;
    }
    int mm = cfg.lMap;
    if (!bad) {
      for (int r = 0; r < 4; r++) if (ph[r] < 0) for (int o = 0; o < 4; o++) if (!used[o]) { ph[r] = o; used[o] = true; break; }
      mm = 0; for (int r = 0; r < 4; r++) mm |= ph[r] << (2 * r);
      xSemaphoreTake(lock, portMAX_DELAY);
      cfg.lMap = mm; cfgDirty = true; cfgChangedAt = millis();
      xSemaphoreGive(lock);
    }
    String j = String("{\"ok\":") + (bad ? "false" : "true") + ",\"msg\":\""
      + (bad ? "Не сохранено: одна и та же роль на двух выходах." : "Сохранено! Проверь с геймпада: → — ДХО, → ещё раз — фары, ← — аварийка, → 1 с — дальний.")
      + "\",\"m\":" + mm + "}";
    server.send(200, "application/json", j);
  });
  server.on("/diag", [] { doStop(0); server.send(200, "text/html", DIAG_PAGE); });
  server.on("/dpins", [] {     // проверка проводов + общее состояние
    doStop(0);
    xSemaphoreTake(lock, portMAX_DELAY);
    bool busy = updating;
    // v0.9.12: пока тормоз держит колёса, провода не проверяем (проверка на миг отпустила бы тормоз)
    String pj = busy ? String("null") : brakeHeld() ? String("\"brk\"") : diagPinsJson();
    float v = vbat; int pct = vbatPct; bool ok = padOk;
    xSemaphoreGive(lock);
    char b[300];
    snprintf(b, sizeof(b), "{\"v\":%.1f,\"pct\":%d,\"pad\":%d,\"busy\":%d,\"rst\":\"%s\",\"badr\":%d,\"last\":\"%s\",\"p\":",
             v, pct, ok ? 1 : 0, busy ? 1 : 0, resetWhy, badResets, lastBad);
    server.send(200, "application/json", String(b) + pj + "}");
  });
  server.on("/dspin", [] {     // m = l L r R s S (по ролям) или a..f (один провод); ждём 1.8 с, отвечаем результатом
    doStop(0);
    String m = server.arg("m");
    if (m.length() != 1 || !strchr("lLrRsSabcdef", m[0])) { server.send(200, "application/json", "{\"c\":\"bad\",\"msg\":\"?\"}"); return; }
    xSemaphoreTake(lock, portMAX_DELAY);
    bool ok = !updating;
    if (ok) { diagBase = diagVolts(); diagSum = 0; diagN = 0; diagStart = millis(); diagM = m[0]; diagUntil = diagStart + 1500; diagEnUntil = 0; }
    xSemaphoreGive(lock);
    if (!ok) { server.send(200, "application/json", "{\"c\":\"warn\",\"msg\":\"Идёт обновление прошивки\"}"); return; }
    vTaskDelay(pdMS_TO_TICKS(1800));
    xSemaphoreTake(lock, portMAX_DELAY);
    float base = diagBase, avg = diagN ? diagSum / diagN : 0;
    xSemaphoreGive(lock);
    float drop = base - avg;
    char b[300]; const char* c = "bad";
    if (base < 6) { snprintf(b, sizeof(b), "Ток не измерить: делитель АКБ (D34) не подключён. Смотри глазами."); c = "warn"; }
    else if (drop > 0.08f) { snprintf(b, sizeof(b), "Ток пошёл: АКБ %.2f → %.2f В (−%.2f). Драйвер и мотор работают.", base, avg, drop); c = "ok"; }
    else snprintf(b, sizeof(b), "Ток не пошёл (АКБ %.2f → %.2f В). Нет EN, нет 12 В на B+/B−, обрыв провода мотора или драйвер мёртв. Если колесо всё же крутилось — мотор просто лёгкий.", base, avg);
    server.send(200, "application/json", String("{\"c\":\"") + c + "\",\"msg\":\"" + b + "\"}");
  });
  server.on("/dlight", [] {    // k = 0..3: выход горит 1 с (замер тока), потом мигает 2 с
    int k = constrain(server.arg("k").toInt(), 0, 3);
    float base = 0; for (int i = 0; i < 4; i++) base += diagVolts(); base /= 4;
    lxSteadyUntil = millis() + 1100; lxUntil = millis() + 3100; lxOut = k;
    vTaskDelay(pdMS_TO_TICKS(350));
    float sum = 0; int n = 0;
    while ((int32_t)(lxSteadyUntil - millis()) > 50) { sum += diagVolts(); n++; vTaskDelay(pdMS_TO_TICKS(10)); }
    float avg = n ? sum / n : 0, drop = base - avg;
    char b[320]; const char* c = "warn";
    if (base < 6) snprintf(b, sizeof(b), "Ток не измерить: делитель АКБ (D34) не подключён. Смотри глазами — загорелось?");
    else if (drop > 0.015f) { snprintf(b, sizeof(b), "Свет потянул ток: %.3f → %.3f В (−%.0f мВ). Модуль и лента работают.", base, avg, drop * 1000); c = "ok"; }
    else snprintf(b, sizeof(b), "Тока почти нет (%.3f → %.3f В). Не загорелось — нет 12 В на DC+/DC−, лента не на OUT, не тот провод или модуль мёртв. Загорелось — лента слабая, всё ок.", base, avg);
    server.send(200, "application/json", String("{\"c\":\"") + c + "\",\"msg\":\"" + b + "\"}");
  });
  server.on("/den", [] {       // EN = 3.3 В на 30 с (для мультиметра) или выкл
    doStop(0);
    bool on = server.arg("on") == "1";
    xSemaphoreTake(lock, portMAX_DELAY);
    if (on) { diagEnUntil = millis() + 30000; diagM = 0; } else { diagEnUntil = 0; diagUntil = 0; }
    xSemaphoreGive(lock);
    server.send(200, "application/json", on ? "{\"c\":\"ok\",\"msg\":\"EN = 3.3 В на 30 с. Меряй на R_EN / L_EN.\"}" : "{\"c\":\"ok\",\"msg\":\"Выключено.\"}");
  });
  server.on("/update", HTTP_GET, handleUpdatePage);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpload);
  server.on("/wifioff", [] { server.send(200, "text/plain", "ok"); wifiWant = false; });
  server.on("/ltest", [] {                   // /ltest?n=0..5 — заставка; ?off=1 — оборвать; без n (старый дисплей) — прежняя проверка света
    if (server.hasArg("off")) { ltestAt = 0; sendStatus(); return; }
    bool has = server.hasArg("n");
    ltestAt = 0;
    ltestN = has ? constrain(server.arg("n").toInt(), 0, INTRO_N - 1) : INTRO_OLD;
    ltestAt = max(1UL, millis() - (has ? 0 : INTRO_OLD_T0));
    sendStatus();
  });
  server.on("/reboot", [] { doStop(0); rebootAt = millis() + 400; sendStatus(); });
  server.on("/cfgreset", [] {   // настройки по умолчанию; калибровки (провода, свет) остаются. ?all=1 — стереть всё, как новая
    if (server.arg("all") == "1") {
      if (!estop) { server.send(409, "text/plain; charset=utf-8", "Сначала СТОП"); return; }
      doStop(0);
      pairRequest = true;                    // отвязать геймпад и забыть его ключи
      xSemaphoreTake(lock, portMAX_DELAY);
      cfg = Config(); cfgDirty = false; wCalDone = false;
      xSemaphoreGive(lock);
      sendStatus();
      delay(700);                            // задача геймпада успеет забыть ключи
      clearLog();
      { Preferences p; p.begin("babycar", false); p.clear(); p.end(); }
      rebootAt = millis() + 300;
      return;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    Config d;
    d.wLF = cfg.wLF; d.wLR = cfg.wLR; d.wRF = cfg.wRF; d.wRR = cfg.wRR; d.wSR = cfg.wSR; d.wSL = cfg.wSL;
    d.lMap = cfg.lMap;
    cfg = d; cfgDirty = true; cfgChangedAt = millis();
    xSemaphoreGive(lock);
    sendStatus();
  });
#ifdef DISPLAY_LINK
  server.on("/off", [] { xSemaphoreTake(lock, portMAX_DELAY); addEventLocked(EV_OFF); xSemaphoreGive(lock);
                         doStop(0); lightsOn = 0; hazCancel = true; sleepAt = millis() + 400; sendStatus(); });
#endif
  server.on("/light", [] {     // /light?t=0..3 — переключить свет (0 ДХО, 1 аварийка, 2 всё выкл, 3 дальний); run=0 — всё выкл
    if (server.hasArg("t")) { int t = constrain(server.arg("t").toInt(), 0, 3);
      if (t == 2) { lightsOn = 0; hazCancel = true; } else lightsOn ^= 1 << t; }   // 2 — всё выкл
    if (server.hasArg("run")) lightsOn = server.arg("run").toInt() ? LT_DRL : 0;
    sendStatus();
  });
  for (;;) {
#ifdef DISPLAY_LINK
    linkPoll();
#else
    // во время заливки Wi-Fi не выключаем
    if (wifiWant != wifiActive && !(updating && !wifiWant)) applyWifi(wifiWant);
    if (wifiActive) server.handleClient();
#endif
    // настройки пишем во флеш через 1 с после последнего изменения, чтобы не изнашивать
    if (cfgDirty && millis() - cfgChangedAt > 1000) saveConfig();
    if (rebootAt && (int32_t)(millis() - rebootAt) > 0) { if (cfgDirty) saveConfig(); ESP.restart(); }
#ifdef DISPLAY_LINK
    // v1.2.22: дисплея нет на связи 60 с, а машинка в СТОПе — спать самой (дисплей разбудит, когда вернётся)
    static uint32_t bootAt = millis();
    uint32_t seen = linkSeenAt ? linkSeenAt : bootAt;
    if (!sleepAt && estop && !updating && millis() - seen > 60000) {
      Serial.println("Дисплея нет 60 с — сплю");
      xSemaphoreTake(lock, portMAX_DELAY); addEventLocked(EV_SLEEP); xSemaphoreGive(lock);
      doStop(0); lightsOn = 0; hazCancel = true; sleepAt = millis() + 100;
    }
    if (sleepAt && (int32_t)(millis() - sleepAt) > 0) { if (cfgDirty) saveConfig(); goDeepSleep(); }
#endif
    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

// ================== ПОЧЕМУ ПЕРЕЗАГРУЗИЛАСЬ ==================
// Просадка питания или зависание запоминаются во флеше и видны внизу страницы.
void checkResetReason() {
  static char lastBuf[48];
  esp_reset_reason_t r = esp_reset_reason();
  bool bad = false;
  switch (r) {
    case ESP_RST_POWERON:  resetWhy = "включение"; break;
    case ESP_RST_SW:       resetWhy = "перезапуск"; break;
    case ESP_RST_BROWNOUT: resetWhy = "ПРОСАДКА ПИТАНИЯ"; bad = true; break;
    case ESP_RST_PANIC:    resetWhy = "СБОЙ ПРОГРАММЫ"; bad = true; break;
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT:
                           resetWhy = "ЗАВИСЛА"; bad = true; break;
    case ESP_RST_EXT:      resetWhy = "кнопка RST"; break;
    default:               resetWhy = "другое"; break;
  }
  Preferences p;
  p.begin("babycar", false);
  badResets = p.getInt("bad", 0);
  if (bad) { badResets++; p.putInt("bad", badResets); p.putString("lastbad", resetWhy); }
  String lb = p.getString("lastbad", "нет");
  p.end();
  strlcpy(lastBuf, lb.c_str(), sizeof(lastBuf));
  lastBad = lastBuf;
  badBoot = bad;

  // журнал: номер запуска, старые события
  p.begin("babylog", false);
  bootNo = p.getUInt("boot", 0) + 1;
  p.putUInt("boot", bootNo);
  evCount = constrain((int)p.getInt("n3", 0), 0, EV_N);
  if (evCount) p.getBytes("ev3", evLog, sizeof(Ev) * evCount);
  p.remove("ev"); p.remove("n");          // журнал до v1.2.23 — другой формат
  crashTxt = p.getString("crash", "");
  p.end();

  // сбой/просадка/зависание — в журнал, с тем, что было за мгновение до него (снимок из RTC)
  if (bad) {
    Ev e = {};
    e.cnt = 1;
    e.boot = bootNo - 1; e.type = r == ESP_RST_PANIC ? EV_PANIC : r == ESP_RST_BROWNOUT ? EV_BROWNOUT : EV_WDT;
    if (snap.magic == SNAP_MAGIC) {
      e.upS = snap.upMs / 1000; e.thr = snap.thr; e.hill = snap.hill; e.pad = snap.pad; e.v10 = snap.v10; e.vmin10 = snap.vmin10;
    }
    evPend[evPendN++] = e;
  } else {
    Ev e = {}; e.boot = bootNo; e.type = EV_ON; e.cnt = 1; e.pad = 0;
    evPend[evPendN++] = e;
  }
  snap.magic = 0;

  // разбор сбоя программы: ESP при сбое сама пишет во флеш, где упала (core dump).
  // Достаём задачу, адрес и цепочку вызовов — по ним и файлу .elf видно строчку кода.
  size_t addr = 0, sz = 0;
  if (esp_core_dump_image_get(&addr, &sz) == ESP_OK) {
    esp_core_dump_summary_t* s = (esp_core_dump_summary_t*)malloc(sizeof(esp_core_dump_summary_t));
    if (s && esp_core_dump_get_summary(s) == ESP_OK) {
      char b[420];
      int n = snprintf(b, sizeof(b), "запуск %u · задача %.16s · причина %u · адрес 0x%08x · прошивка %.8s · цепочка:",
                       (unsigned)(bootNo - 1), s->exc_task, (unsigned)s->ex_info.exc_cause, (unsigned)s->exc_pc,
                       (const char*)s->app_elf_sha256);
      for (uint32_t i = 0; i < s->exc_bt_info.depth && i < 16 && n < (int)sizeof(b) - 12; i++)
        n += snprintf(b + n, sizeof(b) - n, " %08x", (unsigned)s->exc_bt_info.bt[i]);
      if (s->exc_bt_info.corrupted && n < (int)sizeof(b) - 12) snprintf(b + n, sizeof(b) - n, " (обрыв)");
      crashTxt = b;
      p.begin("babylog", false); p.putString("crash", crashTxt); p.end();
    }
    free(s);
    esp_core_dump_image_erase();          // следующий сбой запишется заново
  }
}

// ================== ЖУРНАЛ: флеш и страница ==================
const char* evName(uint8_t t) {
  switch (t) {
    case EV_STOP_PAD:   return "СТОП кнопкой Options";
    case EV_STOP_WEB:   return "СТОП с телефона";
    case EV_PAD_GONE:   return "ГЕЙМПАД ОТКЛЮЧИЛСЯ на ходу";
    case EV_PAD_SILENT: return "ГЕЙМПАД ЗАМОЛЧАЛ на ходу (0.5 с)";
    case EV_PANIC:      return "СБОЙ ПРОГРАММЫ, ESP перезагрузилась";
    case EV_WDT:        return "ESP ЗАВИСЛА и перезагрузилась";
    case EV_BROWNOUT:   return "ПРОСАДКА ПИТАНИЯ ESP, перезагрузилась";
    case EV_LOWBAT:     return "АКБ просела ниже 9.5 В на ходу";
    case EV_START:      return "СТАРТ";
    case EV_ON:         return "Машинка включилась";
    case EV_OFF:        return "Машинку заглушили";
    case EV_SLEEP:      return "Уснула сама (дисплея нет)";
    case EV_M_CLIMB:    return "Режим ПОДЪЁМ";
    case EV_M_DESC:     return "Режим СПУСК";
    case EV_M_SUPER:    return "Режим SUPER";
    case EV_M_AUTO:     return "Режим АВТО";
    case EV_PAD_ON:     return "Геймпад подключился";
    case EV_PAD_OFF:    return "Геймпад отключился";
    case EV_PHONE_GONE: return "ТЕЛЕФОН ПРОПАЛ на ходу";
  }
  return "?";
}

void flushLog() {              // из loop(): переносим новые события во флеш
  Ev copy[EV_N]; int cnt;
  xSemaphoreTake(lock, portMAX_DELAY);
  int n = evPendN;
  bool dirty = evDirty; evDirty = false;
  for (int i = 0; i < n; i++) {
    if (evCount == EV_N) { memmove(evLog, evLog + 1, sizeof(Ev) * (EV_N - 1)); evCount--; }
    evLog[evCount++] = evPend[i];
  }
  evPendN = 0;
  cnt = evCount; memcpy(copy, evLog, sizeof(Ev) * cnt);
  xSemaphoreGive(lock);
  if (!n && !dirty) return;
  for (int i = cnt - n; i < cnt; i++) if (i >= 0) Serial.printf("Журнал: %s\n", evName(copy[i].type));
  Preferences p; p.begin("babylog", false);
  p.putBytes("ev3", copy, sizeof(Ev) * cnt); p.putInt("n3", cnt);
  p.end();
}

void clearLog() {
  xSemaphoreTake(lock, portMAX_DELAY);
  evCount = 0; evPendN = 0;
  xSemaphoreGive(lock);
  Preferences p;
  p.begin("babylog", false); p.remove("ev3"); p.remove("n3"); p.remove("crash"); p.end();
  lowLastS = 0;
  p.begin("babycar", false); p.remove("bad"); p.remove("lastbad"); p.end();
  crashTxt = ""; badResets = 0; lastBad = "нет";
}

void sendLog() {               // {"boot":N,"crash":"...","ev":[[boot,upS,type,"имя",thr,hill,pad,cnt,vd10,v10,vmin10],...]} — новые первыми
  Ev copy[EV_N]; int cnt;
  xSemaphoreTake(lock, portMAX_DELAY);
  cnt = evCount; memcpy(copy, evLog, sizeof(Ev) * cnt);
  xSemaphoreGive(lock);
  String j = String("{\"boot\":") + bootNo + ",\"crash\":\"" + crashTxt + "\",\"ev\":[";
  for (int i = cnt - 1; i >= 0; i--) {
    const Ev& e = copy[i];
    char b[160];
    snprintf(b, sizeof(b), "%s[%u,%u,%u,\"%s\",%d,%u,%u,%u,%u,%u,%u]", i == cnt - 1 ? "" : ",",
             (unsigned)e.boot, (unsigned)e.upS, e.type, evName(e.type), e.thr, e.hill, e.pad, e.cnt, e.vd10, e.v10, e.vmin10);
    j += b;
  }
  server.send(200, "application/json", j + "]}");
}

// ================== SETUP / LOOP ==================
void setup() {
  pinMode(PIN_EN, OUTPUT);
  digitalWrite(PIN_EN, LOW);   // драйверы выключены, пока не нажат СТАРТ
#ifdef DISPLAY_LINK
  sleepCheck();                // выключили с дисплея — спим дальше, пока дисплей не позовёт
#endif

  for (int ch = 0; ch < 6; ch++) { ledcSetup(ch, PWM_FREQ, PWM_RES); ledcAttachPin(PWM_PINS[ch], ch); ledcWrite(ch, 0); }
  for (int r = 0; r < 4; r++) { ledcSetup(LIGHT_CH0 + r, LIGHT_FREQ, 8); ledcAttachPin(LPIN[r], LIGHT_CH0 + r); ledcWrite(LIGHT_CH0 + r, 0); }

  Serial.begin(115200);
  lock = xSemaphoreCreateMutex();
  checkResetReason();
  // v0.9.12: перезагрузилась от сбоя/просадки/зависания — машинка могла быть на ходу или на горке.
  // Сразу ставим тормоз моторами (оба входа ШИМ = 0, EN = 1: мотор замкнут на себя, НЕ едет), держим 10 мин.
  if (badBoot) { brakeUntil = millis() + BRAKE_HOLD_MS; digitalWrite(PIN_EN, HIGH); }
  loadConfig();
  xTaskCreatePinnedToCore(motorTask, "motors", 4096, nullptr, 3, nullptr, 1);

  Serial.println(FW_TAG);
  Serial.printf("BabyCar " VERSION "  запуск: %s  сбоев всего: %d (последний: %s)\n", resetWhy, badResets, lastBad);

#ifdef DISPLAY_LINK
  Link.setRxBufferSize(4096);
  Link.setTxBufferSize(2048);
  Link.begin(LINK_BAUD, SERIAL_8N1, LINK_RX, LINK_TX);
  esp_coex_preference_set(ESP_COEX_PREFER_BT);   // Wi-Fi нет — весь эфир геймпаду
#else
  WiFi.persistent(false);              // Wi-Fi включит веб-задача, когда попросят
  wifiWant = !havePadAddr;             // геймпад не привязан — сразу Wi-Fi, чтобы можно было зайти с телефона
  // Как в v0.4 (там привязка точно работала): если Wi-Fi нужен сразу — поднимаем его ДО Bluetooth.
  if (wifiWant) { WiFi.mode(WIFI_AP); WiFi.softAP(AP_SSID, AP_PASS, AP_CHANNEL); }
#endif

  BP32.setup(&onConnected, &onDisconnected);
  BP32.enableVirtualDevice(false);     // тачпад не нужен как мышь
  if (!havePadAddr) BP32.forgetBluetoothKeys();   // не привязан — чистим старые ключи Bluetooth
  BP32.enableNewBluetoothConnections(true);
  Serial.printf("Геймпад: %s\n", havePadAddr ? "привязан, жду" : "не привязан, зажми Create + PS");

  xTaskCreatePinnedToCore(webTask, "web", 8192, nullptr, 1, nullptr, 1);
}

void loop() {
  BP32.update();
  handlePad();
  lightsStep();
  readBattery();
  flushLog();
  // для проверки с компа по USB: 'w' — Wi-Fi вкл/выкл, 'c' — обнулить счётчик сбоев и журнал
  if (Serial.available()) {
    int ch = Serial.read();
#ifndef DISPLAY_LINK
    if (ch == 'w') wifiWant = !wifiWant;
#endif
    if (ch == 'c') {
      clearLog();
      Serial.println("Счётчик сбоев и журнал обнулены");
    }
  }
  delay(5);
}
