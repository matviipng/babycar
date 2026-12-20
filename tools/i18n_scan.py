# Все русские строки проекта (для перевода): python -X utf8 tools/i18n_scan.py disp|car|web
import re, io, sys
CYR = re.compile('[А-Яа-яЁё]')
def c_strings(path):
    """строковые литералы C++ вне комментариев; соседние литералы склеиваются"""
    s = io.open(path, encoding='utf-8').read(); out = []; i = 0; n = len(s); last_end = None
    while i < n:
        if s.startswith('//', i): i = s.find('\n', i); i = n if i < 0 else i; continue
        if s.startswith('/*', i): i = s.find('*/', i) + 2; continue
        if s.startswith('R"rawliteral(', i): i = s.find(')rawliteral"', i) + 12; last_end = None; continue
        c = s[i]
        if c == "'":
            j = i + 1
            while s[j] != "'": j += 2 if s[j] == '\\' else 1
            i = j + 1; last_end = None; continue
        if c == '"':
            j = i + 1
            while s[j] != '"': j += 2 if s[j] == '\\' else 1
            t = s[i + 1:j]
            if last_end is not None and s[last_end:i].strip() == '' and out: out[-1] = (out[-1][0], out[-1][1] + t)
            else: out.append((s.count('\n', 0, i) + 1, t))
            i = last_end = j + 1; continue
        if not c.isspace(): last_end = None
        i += 1
    skip = re.compile(r'^ЙЦУ|^РУС$|^УКР$|^Русский$|^Українська$|^Язык · Мова')           # раскладки и названия языков
    return [(l, t) for l, t in out if CYR.search(t) and not skip.search(t)]
DISP = ['firmware/BabyCarDisplay/' + f for f in ('ui.h', 'BabyCarDisplay.ino', 'net.h', 'own.h', 'intro.h', 'fwsig.h')]
CAR = ['firmware/BabyCar/BabyCar.ino', 'firmware/BabyCar/link_server.h']
if __name__ == '__main__':
    for p in {'disp': DISP, 'car': CAR}[sys.argv[1]]:
        print('##', p)
        for l, t in c_strings(p): print(l, t)
