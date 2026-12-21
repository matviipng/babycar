// ===================== АВТООБНОВЛЕНИЕ ЧЕРЕЗ ИНТЕРНЕТ (v1.3.27) =====================
// Завели машинку → дисплей подключается к домашнему Wi-Fi, читает latest.txt на GitHub, новое качает на карту памяти.
// Ставит только человек: окно «Обновить?» на главном. Всё идёт отдельной задачей — экран, СТОП и связь с машинкой работают.
// Пока проверяет, своя сеть BabyCar выключена (проверка важнее), потом раздача включается.
// Нет карты памяти: проверка только узнаёт, что вышло новое, а качает по кнопке «ОБНОВИТЬ» — сразу во флеш дисплея, в свободную половину (OTA).
// Прошивка дисплея там и остаётся (перезапуск), прошивка машинки полежит, сверится и уйдёт по проводу.
// latest.txt подписан (ECDSA P-256), в нём sha256 файлов: чужое не примет, поэтому сертификат сайта не проверяем.
// Ключ для проверки — ota_pub.h (открытый). Выкладка — tools/release.py.
#pragma once
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <esp_ota_ops.h>
#include <esp_sntp.h>
#include "mbedtls/md.h"
#include "mbedtls/pk.h"
#include "ota_pub.h"
#define OTA_URL "https://raw.githubusercontent.com/matviipng/babycar/main/ota/"

extern SPIClass sdSPI;
extern bool sdReady;
long verNum(const char* v);

char homeSsid[33] = "", homePass[65] = "";
volatile uint8_t homeSt = 0;                   // домашний Wi-Fi: 0 не проверяли, 1 подключается, 2 пароль не подошёл, 3 сеть не найдена, 4 не вышло
volatile int staReason = 0; volatile int staFails = 0;
uint32_t homeTestAt = 0;                       // вписали сеть — проверить её в это время
bool netKeepAp = false;                        // проверяем сеть, не выключая раздачу
bool netQuiet = false;                         // ночная проверка: без звука и экрана
bool netPend = false, netManual = false;       // ждём момента, чтобы проверить; нажал человек
uint32_t netPendAt = 0;
volatile bool netRun = false, netDone = false;
volatile int netPct = -1;                      // сколько скачали, % (-1 — ещё не качаем)
volatile bool netGot = false;                  // скачали новое
char netMsg[160] = "";                          // чем кончилась последняя проверка
char netCar[16] = "", netDisp[16] = "";        // что уже есть (на машинке или на карте) — качаем только новее
uint32_t apWant = 0;                           // раздачу просили, пока шла проверка: на сколько мс включить потом
int httpCode = 0;
int netJob = 0;                                // 0 — проверить (и скачать на карту), 1 — поставить из интернета без карты
RTC_DATA_ATTR char onCar[16] = "", onDisp[16] = "";   // новое есть в интернете, а карты нет: версии (переживают сон)
volatile uint32_t flashCar = 0;                // прошивка машинки лежит во флеше дисплея: размер
volatile bool netReboot = false;               // прошивка дисплея записана — перезапуск

void homeLoad() {
  prefs.begin("net", true);
  prefs.getString("s", homeSsid, sizeof(homeSsid)); prefs.getString("p", homePass, sizeof(homePass)); homeSt = prefs.getUChar("st", 0);
  prefs.end();
}
void homeSave(const String& s, const String& p) {
  homeSt = 0; homeTestAt = s.length() ? millis() + 700 : 0;
  strlcpy(homeSsid, s.c_str(), sizeof(homeSsid)); strlcpy(homePass, p.c_str(), sizeof(homePass));
  prefs.begin("net", false);
  if (homeSsid[0]) { prefs.putString("s", homeSsid); prefs.putString("p", homePass); prefs.putUChar("st", 0); } else prefs.clear();
  prefs.end();
}
// подпись — последняя строка "sig <hex>", считается по всему, что до неё
bool manifestOk(const String& m) {
  int i = m.lastIndexOf("\nsig ");
  if (!m.startsWith("BCOTA1\n") || i < 0) return false;
  const char* p = m.c_str() + i + 5;
  uint8_t sg[80], h[32]; size_t n = 0;
  while (n < sizeof(sg) && isxdigit((uint8_t)p[0]) && isxdigit((uint8_t)p[1])) { char t[3] = {p[0], p[1], 0}; sg[n++] = strtoul(t, nullptr, 16); p += 2; }
  if (n < 60 || isxdigit((uint8_t)p[0])) return false;
  if (mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), (const uint8_t*)m.c_str(), i + 1, h)) return false;
  mbedtls_pk_context pk; mbedtls_pk_init(&pk);
  bool ok = mbedtls_pk_parse_public_key(&pk, (const uint8_t*)OTA_PUB, sizeof(OTA_PUB)) == 0 &&
            mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, h, 32, sg, n) == 0;
  mbedtls_pk_free(&pk);
  return ok;
}
bool manifestGet(const String& m, const char* who, char* ver, uint32_t& size, char* sha) {   // ver[16], sha[65]
  int a = m.indexOf(String("\n") + who + " ");
  if (a < 0) return false;
  char w[8]; unsigned long sz = 0;
  if (sscanf(m.c_str() + a + 1, "%7s %15s %lu %64s", w, ver, &sz, sha) != 4) return false;
  size = sz;
  return strlen(sha) == 64 && size > 100000 && size < 1966080;
}
bool httpGet(HTTPClient& h, NetworkClientSecure& c, const String& url) {
  h.setConnectTimeout(8000); h.setTimeout(8000); h.setReuse(false);
  if (!h.begin(c, url)) return false;
  httpCode = h.GET();
  if (httpCode == 200) return true;
  Serial.printf("Обновление: ответ %d\n", httpCode);
  h.end(); return false;
}
// скачать и сверить sha256. bin != nullptr — на карту (и только потом положить на место), иначе — в свободную половину флеша.
// v1.3.34: связь в гараже слабая — оборвалось, докачиваем с того же места (Range), до 8 заходов; причину — на экран и в /logs/net.txt
void netSay(const char* t);
const char* tr(const char* s);             // перевод — в ui.h
char netWhy[160] = "";
uint32_t netLastGot = 0; int netLastTries = 0;     // для журнала на карте
void netLog(const char* who, const char* ver, uint32_t got, uint32_t size, int tries) {
  Serial.printf("Обновление: %s %s %u/%u, заходов %d, ответ %d, сигнал %d, память %u: %s\n", who, ver, (unsigned)got, (unsigned)size, tries, httpCode, (int)WiFi.RSSI(), (unsigned)ESP.getFreeHeap(), netWhy);
  if (!SD.exists("/logs")) SD.mkdir("/logs");
  File f = SD.open("/logs/net.txt", FILE_APPEND);
  if (!f) return;
  if (f.size() > 200000) { f.close(); SD.remove("/logs/net.txt"); f = SD.open("/logs/net.txt", FILE_APPEND); if (!f) return; }
  f.printf("%lu;%s;%s;%u;%u;%d;%d;%d;%u;%s\n", (unsigned long)time(nullptr), who, ver, (unsigned)got, (unsigned)size, tries, httpCode, (int)WiFi.RSSI(), (unsigned)ESP.getFreeHeap(), netWhy[0] ? netWhy : "ok");
  f.close();
}
bool netFetch(const char* who, const char* ver, uint32_t size, const char* sha, const char* bin, const char* verf) {
  static uint8_t in[2048];
  netWhy[0] = 0;
  const esp_partition_t* part = bin ? nullptr : esp_ota_get_next_update_partition(nullptr);
  if (!bin && (!part || size > part->size)) { strlcpy(netWhy, tr("Не докачал: нет места во флеше"), sizeof(netWhy)); return false; }
  String url = String(OTA_URL) + who + "-" + ver + ".bin";
  File f;
  if (bin) { SD.remove("/net.tmp"); f = SD.open("/net.tmp", FILE_WRITE); if (!f) { strlcpy(netWhy, tr("Не докачал: карта памяти не пишет"), sizeof(netWhy)); return false; } }
  mbedtls_md_context_t md; mbedtls_md_init(&md);
  mbedtls_md_setup(&md, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0); mbedtls_md_starts(&md);
  uint32_t got = 0, erased = 0;
  bool ok = true; int tries = 0;
  netPct = 0;
  while (ok && got < size && tries < 8) {
    tries++;
    if (WiFi.status() != WL_CONNECTED) {                               // Wi-Fi отвалился — подключиться заново
      WiFi.reconnect();
      for (int i = 0; i < 200 && WiFi.status() != WL_CONNECTED; i++) delay(50);
      if (WiFi.status() != WL_CONNECTED) { snprintf(netWhy, sizeof(netWhy), tr("Не докачал: пропал Wi-Fi на %d%%"), netPct); delay(2000); continue; }
    }
    NetworkClientSecure c; c.setInsecure();
    HTTPClient h;
    h.setConnectTimeout(10000); h.setTimeout(10000); h.setReuse(false);
    if (!h.begin(c, url)) { delay(1000); continue; }
    if (got) h.addHeader("Range", "bytes=" + String(got) + "-");
    httpCode = h.GET();
    if (got && httpCode == 200) {                                      // сервер не умеет докачивать — начать сначала
      got = erased = 0; mbedtls_md_starts(&md);
      if (bin) { f.close(); SD.remove("/net.tmp"); f = SD.open("/net.tmp", FILE_WRITE); if (!f) { strlcpy(netWhy, tr("Не докачал: карта памяти не пишет"), sizeof(netWhy)); ok = false; h.end(); break; } }
    }
    if (httpCode < 0) {                                                // v1.3.38: до сервера не достучались — почему (код TLS) и сколько памяти
      char e[64]; int ec = c.lastError(e, sizeof(e));
      snprintf(netWhy, sizeof(netWhy), tr("Не докачал: нет связи с сервером (%d, TLS %d, память %u/%u КБ)"), httpCode, ec,
               (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMaxAllocHeap() / 1024));
      h.end(); delay(2000); continue;
    }
    if (httpCode != (got ? 206 : 200)) {
      snprintf(netWhy, sizeof(netWhy), tr("Не докачал: сервер ответил %d"), httpCode);
      h.end(); if (httpCode == 404) { ok = false; break; }
      delay(2000); continue;
    }
    if (h.getSize() != (int)(size - got)) { snprintf(netWhy, sizeof(netWhy), tr("Не докачал: не тот размер файла")); ok = false; h.end(); break; }
    NetworkClient* st = h.getStreamPtr();
    uint32_t t0 = millis();
    while (ok && got < size) {
      int n = st->available();
      if (n <= 0) { if (!st->connected() || millis() - t0 > 20000) break; delay(5); continue; }
      n = st->read(in, min<uint32_t>(min<int>(n, sizeof(in)), size - got));
      if (n <= 0) { if (millis() - t0 > 20000) break; delay(5); continue; }
      t0 = millis();
      mbedtls_md_update(&md, in, n);
      if (bin) { if (f.write(in, n) != (size_t)n) { strlcpy(netWhy, tr("Не докачал: карта памяти не пишет"), sizeof(netWhy)); ok = false; } }
      else {
        while (ok && erased < got + n) { ok = esp_partition_erase_range(part, erased, 4096) == ESP_OK; erased += 4096; }
        if (ok) ok = esp_partition_write(part, got, in, n) == ESP_OK;
        if (!ok) strlcpy(netWhy, tr("Не докачал: флеш не пишется"), sizeof(netWhy));
      }
      if (ok) { got += n; netPct = got * 100ULL / size; }
      delay(1);
    }
    h.end();
    if (ok && got < size) { snprintf(netWhy, sizeof(netWhy), tr("Не докачал: связь оборвалась на %d%%"), netPct); delay(1500); }
  }
  if (got < size) ok = false;
  netLastGot = got; netLastTries = tries;
  uint8_t d[32]; char hx[65];
  mbedtls_md_finish(&md, d); mbedtls_md_free(&md);
  for (int i = 0; i < 32; i++) snprintf(hx + 2 * i, 3, "%02x", d[i]);
  if (f) f.close();
  if (ok && strcasecmp(hx, sha)) { ok = false; strlcpy(netWhy, tr("Не докачал: файл пришёл битый"), sizeof(netWhy)); }
  if (ok) netWhy[0] = 0;
  if (bin) netLog(who, ver, got, size, tries);
  else Serial.printf("Обновление: %s %u/%u, заходов %d: %s\n", who, (unsigned)got, (unsigned)size, tries, netWhy);
  if (!bin) return ok;                           // во флеше: запускать или отправлять — решит тот, кто звал
  if (ok) {
    SD.remove(verf); SD.remove(bin);             // сначала убрать версию: оборвётся посередине — старое не предложим как новое
    ok = SD.rename("/net.tmp", bin);
    if (ok) { File v = SD.open(verf, FILE_WRITE); ok = (bool)v; if (v) { v.println(ver); v.close(); } }
    if (!ok) strlcpy(netWhy, tr("Не докачал: карта памяти не пишет"), sizeof(netWhy));
  } else SD.remove("/net.tmp");
  return ok;
}
void netSay(const char* t) { strlcpy(netMsg, t, sizeof(netMsg)); }
// v1.3.38: скачанное во флеш (свободная половина) — на карту. Пока качаем, карта отпущена: защищённому соединению нужна память.
bool netToSd(bool fetched, const char* who, const char* ver, uint32_t size, const char* bin, const char* verf) {
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  if (!SD.begin(SD_CS, sdSPI, 10000000)) { if (fetched) strlcpy(netWhy, tr("Не докачал: карта памяти не пишет"), sizeof(netWhy)); return false; }
  bool ok = fetched;
  if (ok) {
    const esp_partition_t* part = esp_ota_get_next_update_partition(nullptr);
    static uint8_t b[2048];
    SD.remove("/net.tmp");
    File f = SD.open("/net.tmp", FILE_WRITE);
    ok = part && (bool)f;
    for (uint32_t a = 0; ok && a < size; a += sizeof(b)) {
      size_t n = min<uint32_t>(sizeof(b), size - a);
      ok = esp_partition_read(part, a, b, n) == ESP_OK && f.write(b, n) == n;
    }
    if (f) f.close();
    if (ok) { SD.remove(verf); SD.remove(bin); ok = SD.rename("/net.tmp", bin); }   // сначала убрать версию: оборвётся — старое не предложим как новое
    if (ok) { File v = SD.open(verf, FILE_WRITE); ok = (bool)v; if (v) { v.println(ver); v.close(); } }
    if (!ok) { SD.remove("/net.tmp"); strlcpy(netWhy, tr("Не докачал: карта памяти не пишет"), sizeof(netWhy)); }
  }
  netLog(who, ver, netLastGot, size, netLastTries);
  SD.end();
  return ok;
}
bool homeConnect() {                            // подключиться к домашнему Wi-Fi и понять, почему не вышло
  static bool hooked = false;
  if (!hooked) { hooked = true; WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t e) { staReason = e.wifi_sta_disconnected.reason; staFails++; }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED); }
  staReason = 0; staFails = 0;
  WiFi.persistent(false);
  WiFi.mode(netKeepAp ? WIFI_AP_STA : WIFI_STA);
  WiFi.begin(homeSsid, homePass);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000 && !(staFails >= 3 && millis() - t0 > 6000)) delay(50);
  if (WiFi.status() == WL_CONNECTED) { homeSt = 1; return true; }
  int r = staReason;
  homeSt = r == WIFI_REASON_NO_AP_FOUND ? 3 : r == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || r == WIFI_REASON_AUTH_FAIL || r == WIFI_REASON_HANDSHAKE_TIMEOUT || r == WIFI_REASON_MIC_FAILURE ? 2 : 4;
  netSay(homeSt == 3 ? "Домашний Wi-Fi не найден" : homeSt == 2 ? "Пароль домашнего Wi-Fi не подошёл" : "Домашний Wi-Fi не подключился");
  return false;
}
void netBody() {                                 // вся проверка; итог — netMsg и netGot
  if (!homeConnect()) return;
  if (netJob == 2) { netSay("Домашний Wi-Fi работает"); return; }
  configTime(0, 0, "pool.ntp.org", "time.google.com");   // часы — из интернета (UTC), пояс знает телефон
  String m;
  for (int i = 0; i < 2 && !m.length(); i++) {
    NetworkClientSecure c; c.setInsecure(); HTTPClient h;
    if (httpGet(h, c, String(OTA_URL) + "latest.txt")) { if (h.getSize() > 0 && h.getSize() < 2000) m = h.getString(); h.end(); }
    else if (httpCode == 404) { netSay("Обновлений пока нет"); return; }
    else delay(500);
  }
  if (!m.length()) { netSay("Интернет не отвечает"); return; }
  if (!manifestOk(m)) { netSay("Подпись не наша, не беру"); return; }
  char vc[16] = "", vd[16] = "", sc[65], sd[65]; uint32_t nc = 0, nd = 0;
  bool gc = manifestGet(m, "car", vc, nc, sc) && verNum(vc) > verNum(netCar);
  bool gd = manifestGet(m, "disp", vd, nd, sd) && verNum(vd) > verNum(netDisp);
  m = String();
  onCar[0] = onDisp[0] = 0;
  if (!gc && !gd) { netSay("Всё свежее"); return; }
  if (netJob == 1) {                             // ставим без карты: сначала машинка, дисплей — следующим заходом
    if (gc) {
      flashCar = 0;
      if (netFetch("car", vc, nc, sc, nullptr, nullptr)) flashCar = nc; else netSay(netWhy[0] ? netWhy : "Не докачал, попробуй ещё раз");
      return;
    }
    if (netFetch("disp", vd, nd, sd, nullptr, nullptr) && esp_ota_set_boot_partition(esp_ota_get_next_update_partition(nullptr)) == ESP_OK) netReboot = true;
    else netSay(netWhy[0] ? netWhy : "Не докачал, попробуй ещё раз");
    return;
  }
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  bool card = SD.begin(SD_CS, sdSPI, 10000000);
  SD.end();                                      // v1.3.38: качаем во флеш, карту на это время отпускаем
  if (!card) {                                   // карты нет — только сказать, что есть новое; качать будем по кнопке
    if (gc) strlcpy(onCar, vc, sizeof(onCar));
    if (gd) strlcpy(onDisp, vd, sizeof(onDisp));
    netGot = true; netSay("Есть новая версия");
    return;
  }
  bool ok = true;
  if (gc) { ok = netToSd(netFetch("car", vc, nc, sc, nullptr, nullptr), "car", vc, nc, "/babycar.bin", "/babycar.ver"); if (ok) netGot = true; }
  if (ok && gd) { ok = netToSd(netFetch("disp", vd, nd, sd, nullptr, nullptr), "disp", vd, nd, "/display.bin", "/display.ver"); if (ok) netGot = true; }
  netSay(ok ? "Новое скачано" : netWhy[0] ? netWhy : "Не докачал, попробую потом");
}
void netTask(void*) {
  netBody();
  for (int i = 0; i < 30 && WiFi.status() == WL_CONNECTED && !timeOk(); i++) delay(100);
  esp_sntp_stop();
  Serial.printf("Обновление: %s, свободно %u, минимум %u, стек %u\n", netMsg, (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getMinFreeHeap(), (unsigned)uxTaskGetStackHighWaterMark(nullptr));
  if (netKeepAp) { WiFi.disconnect(); WiFi.mode(WIFI_AP); } else { WiFi.disconnect(true); WiFi.mode(WIFI_OFF); }
  netDone = true;                                // дальше — netTick в главном цикле
  vTaskDelete(nullptr);
}
void netAsk(bool manual) { netPend = true; netManual = manual; netPendAt = millis(); }   // попросить проверить, как будет можно
String jsonStr(const char* s) {
  String o = "\"";
  for (; *s; s++) { if (*s == '"' || *s == '\\') o += '\\'; if ((uint8_t)*s >= 32) o += *s; }
  return o + "\"";
}
