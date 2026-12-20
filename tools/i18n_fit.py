# Влезают ли переводы на экран 320x240: разбирает вызовы рисования в ui.h и меряет ширину настоящим шрифтом.
#   python -X utf8 tools/i18n_fit.py
import io, os, re, sys
sys.path.insert(0, os.path.dirname(__file__)); import i18n
import mkfont
F = {{'FONT_S': 'FT_S', 'FONT_M': 'FM', 'FONT_L': 'FL', 'FONT_B': 'FB'}[n]: mkfont.font(z, w, k) for n, z, w, k, _ in mkfont.FONTS if n in ('FONT_S', 'FONT_M', 'FONT_L', 'FONT_B')}
W = lambda t, f: F[f].getlength(t.replace('%%', '%').replace('%s', '████').replace('%d', '00').replace('%.1f', '0.0').replace('%.2f', '00.00').replace('%lu', '00').replace('%02lu', '00').replace('%ld', '00').replace('%u', '000'))
d = i18n.load(); D = {**d['both'], **d['disp']}; LA = ['ru'] + i18n.LANGS
def all_(k): return dict(zip(LA, [k] + D.get(k, [k] * 3)))
s = io.open('firmware/BabyCarDisplay/ui.h', encoding='utf-8').read()
bad = 0
def chk(k, f, room, what, line):
    global bad
    for l, t in all_(k).items():
        w = W(t, f)
        if w > room + 0.5: print('стр. %d %-8s %s: %3d > %3d  %s' % (line, what, l, w, room, t)); bad += 1
STR = r'"((?:[^"\\]|\\.)*[А-Яа-яЁё](?:[^"\\]|\\.)*)"'
num = lambda e: eval(e, {'__builtins__': {}}, {'w': 0, 'y': 0}) if re.fullmatch(r'[\d+\-*/ ()]+', e) else None
for n, l in enumerate(s.split('\n'), 1):
    if 'Serial' in l: continue
    for m in re.finditer(r'cv\.text\(([^;]*?), ([\d]+), ([^,;]+), (FT_S|FM|FL|FB), [^;]*?(, TD_M[CR])?\);', l):
        x = int(m.group(2)); da = m.group(5) or ''
        room = 2 * min(x, 320 - x) - 4 if 'MC' in da else x - 4 if 'MR' in da else 318 - x
        for k in re.findall(STR, m.group(1)): chk(k, m.group(4), room, 'text', n)
    for m in re.finditer(r'\bhelp\([^,]+, ' + STR + r'(?:, (\d+))?\)', l): chk(m.group(1), 'FT_S', 318 - int(m.group(2) or 8), 'help', n)
    for m in re.finditer(r'\bslRow\([^,]+, \w+, ' + STR + r', ([^;]*)\);', l):
        a = [x.strip() for x in m.group(2).split(',')]; lab = int(a[7]) if len(a) > 7 else 128
        chk(m.group(1), 'FT_S', lab - 6, 'ползунок', n)
    for m in re.finditer(r'\btogRow\([^,]+, \w+, ' + STR, l): chk(m.group(1), 'FT_S', 256, 'выкл-ль', n)
    for m in re.finditer(r'\bhdr\(([^;]*)\);', l):
        for k in re.findall(STR, m.group(1)): chk(k, 'FM', 270, 'шапка', n)
    for m in re.finditer(r'\b(btn|holdBtn)\(([^,]+), [^,]+, (\d+), \d+, ([^;]*)', l):
        for k in re.findall(STR, m.group(4).split(', A_')[0]): chk(k, 'FT_S', int(m.group(3)) - 6, 'кнопка', n)
# плитки настроек: 74 px
i = s.index('void drawSettings() {'); j = s.index('for (int i = 0; i < 8; i++)', i); ln = s.count('\n', 0, i)
for k in re.findall(STR, s[i:j]):
    if k == 'НАСТРОЙКИ': continue
    chk(k, 'FT_S', 69, 'плитка', ln)
print('не влезает:', bad); sys.exit(1 if bad else 0)
