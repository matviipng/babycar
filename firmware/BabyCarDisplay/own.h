// ===================== СВОЁ: ИМЯ И ПАРОЛИ (v1.3.27) =====================
// В коде их нет: живут в памяти дисплея (NVS "own"), сброс настроек и обновления их не трогают.
// Имя и пароль Wi-Fi меняются на сайте (Сервис → Дисплей). Новый дисплей сам придумывает пароль и показывает его на экране.
// private.h (не публикуется) — только чтобы один раз занести прежние значения в дисплей, где их ещё нет.
#pragma once
#if !defined(PUBLIC_BUILD) && __has_include("private.h")
#include "private.h"
#endif
#ifndef MY_NAME
#define MY_NAME "BABY CAR"
#endif
#ifndef MY_AP_PASS
#define MY_AP_PASS ""
#endif
#ifndef MY_OTA_PASS
#define MY_OTA_PASS ""
#endif
const int NAME_MAX_CH = 10;                  // букв в имени: больше на экран не влезает
char ownName[NAME_MAX_CH * 2 + 1] = MY_NAME;  // UTF-8, кириллица — по 2 байта
char apName[33] = "BabyCar";                 // имя сети Wi-Fi машинки
char apPass[33] = "", otaPass[33] = "";

// Имя: латиница (и испанские Á É Í Ó Ú Ü Ñ), русские и украинские буквы, цифры, пробел, дефис; до 10 знаков; делаем заглавными. false — не подходит.
bool nameClean(const String& in, char* out, size_t n) {
  String o; int cnt = 0;
  const uint8_t* p = (const uint8_t*)in.c_str();
  while (*p) {
    uint32_t c = *p++;
    if (c >= 0x80) { if ((c & 0xE0) != 0xC0 || (*p & 0xC0) != 0x80) return false; c = (c & 0x1F) << 6 | (*p++ & 0x3F); }
    if (c >= 'a' && c <= 'z') c -= 32;
    else if (c >= 0x430 && c <= 0x44F) c -= 0x20;                    // а..я
    else if (c >= 0x450 && c <= 0x45F) c -= 0x50;                    // ё, є, і, ї
    else if (c == 0x491) c = 0x490;                                  // ґ
    else if (c >= 0xE0 && c <= 0xFE && c != 0xF7) c -= 0x20;         // á, é, ñ...
    bool ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' ||
              (c >= 0x410 && c <= 0x42F) || c == 0x401 || c == 0x404 || c == 0x406 || c == 0x407 || c == 0x490 ||
              c == 0xC1 || c == 0xC9 || c == 0xCD || c == 0xD3 || c == 0xDA || c == 0xDC || c == 0xD1;
    if (!ok) return false;
    if (c == ' ' && (!o.length() || o.endsWith(" "))) continue;      // пробелы в начале и двойные — выкинуть
    if (++cnt > NAME_MAX_CH) return false;
    if (c < 0x80) o += (char)c; else { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 0x3F)); }
  }
  o.trim();
  if (!o.length() || o.length() >= n) return false;
  strlcpy(out, o.c_str(), n);
  return true;
}
bool passClean(const String& p) {            // пароль Wi-Fi: 8..32 печатных латинских
  if (p.length() < 8 || p.length() > 32) return false;
  for (char c : p) if (c < 33 || c > 126) return false;
  return true;
}
void ownLoad() {
  prefs.begin("own", false);
  if (prefs.isKey("ss")) prefs.getString("ss", apName, sizeof(apName));
  if (prefs.isKey("n")) prefs.getString("n", ownName, sizeof(ownName)); else prefs.putString("n", ownName);
  if (prefs.isKey("ap")) prefs.getString("ap", apPass, sizeof(apPass));
  if (strlen(apPass) < 8) {
    strlcpy(apPass, MY_AP_PASS, sizeof(apPass));
    if (strlen(apPass) < 8) snprintf(apPass, sizeof(apPass), "%08lu", (unsigned long)(esp_random() % 100000000UL));
    prefs.putString("ap", apPass);
  }
  if (prefs.isKey("ota")) prefs.getString("ota", otaPass, sizeof(otaPass));
  if (!otaPass[0]) { strlcpy(otaPass, MY_OTA_PASS[0] ? MY_OTA_PASS : apPass, sizeof(otaPass)); prefs.putString("ota", otaPass); }
  prefs.end();
}
void ownSave(const char* key, const char* val) { prefs.begin("own", false); prefs.putString(key, val); prefs.end(); }
bool ssidClean(const String& in, char* out) {  // имя сети: 1..32 печатных латинских, без пробелов по краям
  String q = in; q.trim();
  if (!q.length() || q.length() > 32) return false;
  for (char c : q) if (c < 32 || c > 126) return false;
  strlcpy(out, q.c_str(), 33); return true;
}
void apSave(const char* ss, const char* pw) {  // логин страницы обновления был такой же, как пароль сети, — меняем вместе
  bool same = !strcmp(otaPass, apPass);
  strlcpy(apName, ss, sizeof(apName)); strlcpy(apPass, pw, sizeof(apPass));
  ownSave("ss", apName); ownSave("ap", apPass);
  if (same) { strlcpy(otaPass, apPass, sizeof(otaPass)); ownSave("ota", otaPass); }
}
void ownReset() {                            // полный сброс: без имени, с новым паролем
  snprintf(apPass, sizeof(apPass), "%08lu", (unsigned long)(esp_random() % 100000000UL));
  ownSave("n", "BABY CAR"); ownSave("ss", "BabyCar"); ownSave("ap", apPass); ownSave("ota", apPass);
}
