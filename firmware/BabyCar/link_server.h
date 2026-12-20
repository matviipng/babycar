// Машинка с дисплеем (сборка с DISPLAY_LINK): вместо Wi-Fi сервера — «сервер по проводу».
// Дисплей присылает запрос "$H<id>,/путь?a=1&b=2*XX", машинка вызывает тот же обработчик, что и в 0.9,
// и отвечает "$R<id>,<код>,<тело>*XX". Так все страницы и кнопки 0.9 работают через дисплей без переделки.
#pragma once
#include <functional>
#include <vector>

HardwareSerial& Link = Serial2;

class LinkServer {
  struct Route { String path; std::function<void(void)> fn; };
  std::vector<Route> routes;
  String an[16], av[16];
  int argc = 0, curId = -1;
  bool replied = false;

  static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
  static String decode(const char* s, size_t n) {
    String o; o.reserve(n);
    for (size_t i = 0; i < n; i++) {
      char c = s[i];
      if (c == '+') c = ' ';
      else if (c == '%' && i + 2 < n && hexv(s[i + 1]) >= 0 && hexv(s[i + 2]) >= 0) { c = (char)(hexv(s[i + 1]) * 16 + hexv(s[i + 2])); i += 2; }
      o += c;
    }
    return o;
  }
  void reply(int code, const char* body) {
    if (curId < 0 || replied) return;
    replied = true;
    char head[24];
    snprintf(head, sizeof(head), "R%d,%d,", curId, code);
    uint8_t cs = 0;
    for (const char* p = head; *p; p++) cs ^= (uint8_t)*p;
    Link.write('$');
    Link.print(head);
    // тело одной строкой: переводы строк и служебные $ * заменяем
    char buf[128];
    size_t k = 0;
    for (const char* p = body; *p; p++) {
      char c = *p;
      if (c == '\n' || c == '\r' || c == '$' || c == '*') c = ' ';
      cs ^= (uint8_t)c;
      buf[k++] = c;
      if (k == sizeof(buf)) { Link.write((const uint8_t*)buf, k); k = 0; }
    }
    if (k) Link.write((const uint8_t*)buf, k);
    char tail[8];
    snprintf(tail, sizeof(tail), "*%02X\n", cs);
    Link.print(tail);
  }

public:
  void on(const String& p, std::function<void(void)> f) { routes.push_back({p, f}); }
  void on(const String& p, HTTPMethod m, std::function<void(void)> f) { if (m != HTTP_POST) on(p, f); }
  void on(const String&, HTTPMethod, std::function<void(void)>, std::function<void(void)>) {}   // заливку принимает дисплей
  bool hasArg(const String& n) { for (int i = 0; i < argc; i++) if (an[i] == n) return true; return false; }
  String arg(const String& n) { for (int i = 0; i < argc; i++) if (an[i] == n) return av[i]; return String(); }
  void send(int code, const char*, const String& body) { reply(code, body.c_str()); }
  void send(int code, const char*, const char* body) { reply(code, body); }
  void send_P(int code, PGM_P, PGM_P) { reply(code, "page"); }
  void sendHeader(const String&, const String&, bool = false) {}
  bool authenticate(const char*, const char*) { return true; }
  void requestAuthentication(HTTPAuthMethod, const char* = nullptr, const String& = String("")) {}
  void collectHeaders(const char**, size_t) {}
  void begin() {}
  void stop() {}
  void handleClient() {}
  HTTPUpload& upload() { static HTTPUpload u; return u; }

  // req = "/путь?a=1&b=2"
  void dispatch(int id, const char* req) {
    curId = id; replied = false; argc = 0;
    const char* q = strchr(req, '?');
    String path = q ? String(req).substring(0, q - req) : String(req);
    if (q) {
      const char* p = q + 1;
      while (*p && argc < 16) {
        const char* amp = strchr(p, '&');
        size_t len = amp ? (size_t)(amp - p) : strlen(p);
        const char* eq = (const char*)memchr(p, '=', len);
        if (eq) { an[argc] = decode(p, eq - p); av[argc] = decode(eq + 1, len - (eq - p) - 1); }
        else { an[argc] = decode(p, len); av[argc] = ""; }
        argc++;
        if (!amp) break;
        p = amp + 1;
      }
    }
    for (auto& r : routes) if (r.path == path) { r.fn(); break; }
    if (!replied) reply(404, "not found");
    curId = -1;
  }
};
