# Шрифты для экрана дисплея: TTF -> VLW (сглаженный, LovyanGFX loadFont) -> C-массив.
# python tools/mkfont.py  ->  firmware/BabyCarDisplay/fonts_ru.h
import io, struct, os
from PIL import ImageFont

# Шрифты открытые (SIL OFL 1.1 и лицензия DejaVu), лежат рядом вместе с лицензиями.
FD = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fonts')
MAIN, SYMB = os.path.join(FD, 'Roboto[wdth,wght].ttf'), os.path.join(FD, 'DejaVuSans.ttf')
def font(size, weight, width):         # ширина 75 (узкий) .. 100; тот же шрифт берёт i18n_fit.py
    f = ImageFont.truetype(MAIN, size)
    ax = {'Weight': weight, 'Width': width}
    f.set_variation_by_axes([ax[a['name'].decode() if isinstance(a['name'], bytes) else a['name']] for a in f.get_variation_axes()]); return f
OUT = os.path.join(os.path.dirname(__file__), '..', 'firmware', 'BabyCarDisplay', 'fonts_ru.h')

TEXT = ''.join(chr(c) for c in range(0x20, 0x7F)) + 'ЁЁ' + ''.join(chr(c) for c in range(0x410, 0x450)) + 'ёІЇЄҐіїєґÁÉÍÓÚÜÑáéíóúüñ¿¡º°·—«»…–№←↑→↓▲▼●■△○□✕⌫✓'
NAME = ' -!¡\'ÁÉÍÓÚÜÑ0123456789' + ''.join(chr(c) for c in range(0x41, 0x5B)) + ''.join(chr(c) for c in range(0x410, 0x430)) + 'ЁІЇЄҐ'   # что можно в имени (own.h)
DIGITS = ' 0123456789.,%-:+/В'

FONTS = [  # имя, размер, жирность, ширина, символы
    ('FONT_S', 12, 600, 78, TEXT),
    ('FONT_M', 16, 600, 80, TEXT),
    ('FONT_L', 20, 700, 80, TEXT),
    ('FONT_N', 27, 700, 90, DIGITS),
    ('FONT_XL', 42, 700, 90, DIGITS),
    ('FONT_B', 36, 800, 85, NAME),     # имя и заставки (крупнее нельзя: LovyanGFX держит букву в стеке)
]

def vlw(size, weight, width, chars):
    f = font(size, weight, width)
    asc, desc = f.getmetrics()
    miss = f.getmask2('\ue000', mode='L', anchor='ls')
    missb = (miss[0].size, bytes(miss[0]))
    glyphs = []
    for ch in sorted(set(chars), key=ord):
        adv = int(round(f.getlength(ch)))
        if ch == ' ':
            glyphs.append((32, 0, 0, adv, 0, 0, b'')); continue
        m, off = f.getmask2(ch, mode='L', anchor='ls')
        w, h = m.size
        data = bytes(m)
        if (m.size, data) == missb:   # нет в Roboto — берём из DejaVu Sans (стрелки, ▲ ● ✕ ⌫)
            fb = ImageFont.truetype(SYMB, size)
            m, off = fb.getmask2(ch, mode='L', anchor='ls'); w, h = m.size; data = bytes(m); adv = int(round(fb.getlength(ch)))
        glyphs.append((ord(ch), h, w, adv, -off[1], off[0], data))
    out = struct.pack('>6i', len(glyphs), 11, size, 0, asc, desc)
    for u, h, w, adv, dy, dx, _ in glyphs:
        out += struct.pack('>7i', u, h, w, adv, dy, dx, 0)
    for g in glyphs: out += g[6]
    return out

if __name__ == '__main__':
  with io.open(OUT, 'w', encoding='utf-8', newline='\n') as o:
      o.write('// Сгенерировано tools/mkfont.py из Roboto (SIL OFL 1.1) и DejaVu Sans — не править руками\n#pragma once\n#include <stdint.h>\n')
      for name, size, weight, width, chars in FONTS:
          b = vlw(size, weight, width, chars)
          o.write('const uint8_t %s[%d] = {\n' % (name, len(b)))
          for i in range(0, len(b), 32):
              o.write(','.join(str(x) for x in b[i:i + 32]) + ',\n')
          o.write('};\n')
          print(name, len(b), 'байт')
