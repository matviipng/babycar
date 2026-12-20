# Вшивает веб-страницу в прошивку: web/index.html -> <скетч>/web_page.h (const char PAGE[])
# python tools/embed.py web/index.html firmware/BabyCar/web_page.h
import sys
src, dst = sys.argv[1], sys.argv[2]
html = open(src, encoding='utf-8').read()
assert ')rawliteral"' not in html
open(dst, 'w', encoding='utf-8', newline='\n').write(
    '// СГЕНЕРИРОВАНО из ' + src + ' (tools/embed.py). Правь index.html, а не этот файл.\n'
    '#pragma once\nconst char PAGE[] PROGMEM = R"rawliteral(' + html + ')rawliteral";\n')
print('->', dst, len(html.encode('utf-8')), 'байт')
