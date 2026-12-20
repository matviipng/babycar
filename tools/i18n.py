# Переводы: tools/i18n/strings.txt -> lang.h (экран) и lang_web.h (сайт) в прошивки, lang-*.json рядом с сайтом (для просмотра на компе).
#   python -X utf8 tools/i18n.py          — проверить и сгенерировать
#   python -X utf8 tools/i18n.py widths   — надписи экрана, которые шире русских
import io, os, re, sys, json
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..')); os.chdir(ROOT); sys.path.insert(0, 'tools')
DISPDIR, CARDIR, WEB = 'firmware/BabyCarDisplay', 'firmware/BabyCar', 'web'
LANGS = ['uk', 'en', 'es']
FMT = re.compile(r'%%|%[-0-9.]*l?[dufsx]')

def load():
    sec, out, bad = None, {'disp': {}, 'web': {}, 'both': {}}, 0
    for n, l in enumerate(io.open('tools/i18n/strings.txt', encoding='utf-8'), 1):
        l = l.rstrip('\n')
        if l.startswith('#') or not l: continue
        m = re.fullmatch(r'\[(\w+)\]', l)
        if m: sec = m.group(1); continue
        p = l.split('|')
        if len(p) == 2: p = [p[0], p[1], p[1], p[1]]                        # новое между крупными обновлениями: только английский
        if len(p) == 4 and p[2]: p = [p[0], p[1] or p[2], p[2], p[3] or p[2]]   # нет перевода — по-английски
        if len(p) != 4: print('строка %d: частей %d, надо 4: %s' % (n, len(p), l[:60])); bad += 1; continue
        ru = p[0]; tr = [ru if x == '=' else x for x in p[1:]]
        for k, t in zip(LANGS, tr):
            if FMT.findall(t) != FMT.findall(ru): print('строка %d, %s: вставки %%… не совпадают' % (n, k)); bad += 1
            if t.count('{}') != ru.count('{}'): print('строка %d, %s: вставки {} не совпадают' % (n, k)); bad += 1
            if not t: print('строка %d, %s: пусто' % (n, k)); bad += 1
            if k != 'uk' and re.search('[А-Яа-яЁёІіЇїЄє]', t): print('строка %d, %s: осталась кириллица: %s' % (n, k, t)); bad += 1
            if k == 'uk' and re.search('[ЫыЭэЁёъЪ]', t): print('строка %d, uk: русская буква: %s' % (n, t)); bad += 1
            if ru[:1] == ' ' and t[:1] not in (' ', ','): print('строка %d, %s: пробел в начале' % (n, k)); bad += 1
        if ru in out[sec] and out[sec][ru] != tr: print('строка %d: повтор с другим переводом: %s' % (n, ru)); bad += 1
        out[sec][ru] = tr
    if bad: sys.exit('ошибок: %d' % bad)
    return out

def fnv(units):
    h = 2166136261
    for u in units: h = ((h ^ u) * 16777619) & 0xFFFFFFFF
    return h
def b36(n):
    s = ''
    while n: s = '0123456789abcdefghijklmnopqrstuvwxyz'[n % 36] + s; n //= 36
    return s or '0'
def c(s): return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'

def gen():
    d = load(); disp = {**d['both'], **d['disp']}; web = {**d['both'], **d['web']}
    # экран: всё, что встречается в коде, должно быть переведено
    from i18n_scan import DISP, c_strings
    skip = re.compile(r'Serial|\\n$')
    src = {}
    for p in DISP:
        lines = io.open(p, encoding='utf-8').read().split('\n')
        for l, t in c_strings(p):
            if 'Serial.' in lines[l - 1] or t.endswith('\\n'): continue
            src.setdefault(t, p + ':%d' % l)
    fmt_web = lambda t: re.sub(r'%%', '%', re.sub(r'%[-0-9.]*l?[dufsx]', '{}', t))
    miss = [(w, t) for t, w in src.items() if t not in disp and t not in web and fmt_web(t) not in web and fmt_web(t) not in disp]
    for w, t in miss: print('нет перевода', w, t)
    ex = {k: v for k, v in disp.items() if '{}' not in k}; pat = [(k, v) for k, v in disp.items() if '{}' in k]
    hs = sorted((fnv(k.encode()), v) for k, v in ex.items())
    assert len({h for h, _ in hs}) == len(hs), 'совпали хеши'
    o = '// СГЕНЕРИРОВАНО tools/i18n.py из tools/i18n/strings.txt — руками не править.\n#pragma once\n#include <stdint.h>\n'
    o += 'struct LangE { uint32_t h; const char* t[3]; };   // хеш русской строки -> украинский, английский, испанский\n'
    o += 'const LangE LANG_E[] = {\n' + ''.join('{0x%08xu,{%s}},\n' % (h, ','.join(map(c, v))) for h, v in hs) + '};\n'
    o += 'struct LangP { const char* k; const char* t[3]; };   // с вставками {}\n'
    o += 'const LangP LANG_P[] = {\n' + ''.join('{%s,{%s}},\n' % (c(k), ','.join(map(c, v))) for k, v in sorted(pat, key=lambda x: -len(x[0]))) + '};\n'
    io.open(DISPDIR + '/lang.h', 'w', encoding='utf-8', newline='\n').write(o)
    # сайт
    w = '// СГЕНЕРИРОВАНО tools/i18n.py — руками не править.\n#pragma once\n'
    w += 'const char I18N_JS[] PROGMEM = R"i18n(' + io.open(WEB + '/i18n.js', encoding='utf-8').read() + ')i18n";\n'
    size = []
    for i, l in enumerate(LANGS):
        u16 = lambda s: [x for ch in s for x in ([ord(ch)] if ord(ch) < 65536 else [0xD800 + ((ord(ch) - 65536) >> 10), 0xDC00 + ((ord(ch) - 65536) & 1023)])]
        e = {b36(fnv(u16(k))): v[i] for k, v in web.items() if '{}' not in k and v[i] != k}
        assert len({b36(fnv(u16(k))) for k in web}) == len(web)
        js = json.dumps({'l': l, 'e': e, 'p': [[k, v[i]] for k, v in sorted(web.items(), key=lambda x: -len(x[0])) if '{}' in k]}, ensure_ascii=False, separators=(',', ':'))
        assert ')i18n"' not in js
        io.open(WEB + '/lang-%s.json' % l, 'w', encoding='utf-8', newline='\n').write(js)
        w += 'const char LANG_%s[] PROGMEM = R"i18n(%s)i18n";\n' % (l.upper(), js); size.append(len(js.encode()))
    for d_ in (DISPDIR, CARDIR): io.open(d_ + '/lang_web.h', 'w', encoding='utf-8', newline='\n').write(w)
    print('экран: %d строк, сайт: %d строк, %s байт; без перевода: %d' % (len(disp), len(web), size, len(miss)))
    return len(miss)

def widths():
    import mkfont
    d = load(); disp = {**d['both'], **d['disp']}
    f = mkfont.font(16, 600, 80)
    for k, v in disp.items():
        if '{}' in k: continue
        w0 = f.getlength(k)
        for l, t in zip(LANGS, v):
            w = f.getlength(t)
            if w > w0 * 1.12 and w > w0 + 6: print('%4d -> %4d  %s  %s  |  %s' % (w0, w, l, k, t))
if __name__ == '__main__':
    if sys.argv[1:] == ['widths']: widths()
    else: sys.exit(1 if gen() else 0)
