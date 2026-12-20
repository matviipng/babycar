# Прошивки для автообновления (дисплей v1.3.27+ сам скачивает и спрашивает «Обновить?»).
#   python -X utf8 tools/release.py key                    — один раз: пара ключей
#   python -X utf8 tools/release.py pack CAR.bin DISP.bin  — подписать и сложить в build/ota (никуда не отправляет)
# Закрытый ключ лежит ВНЕ проекта: ~/.babycar/ota_private.pem. Не выкладывать и не терять: без него дисплеи не примут новые прошивки.
# Открытый — firmware/BabyCarDisplay/ota_pub.h. Прошивки для раздачи собирать с -DPUBLIC_BUILD (без private.h).
import sys, os, re, hashlib, io, glob
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives import hashes, serialization as ser
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
PUB = os.path.join(ROOT, 'firmware', 'BabyCarDisplay', 'ota_pub.h')
PRIV = os.path.join(os.path.expanduser('~'), '.babycar', 'ota_private.pem')
OUT = os.path.join(ROOT, 'build', 'ota')

def key():
    if os.path.exists(PRIV): sys.exit('ключ уже есть: новый отрежет дисплеи от обновлений')
    k = ec.generate_private_key(ec.SECP256R1())
    os.makedirs(os.path.dirname(PRIV), exist_ok=True)
    with open(PRIV, 'wb') as f: f.write(k.private_bytes(ser.Encoding.PEM, ser.PrivateFormat.PKCS8, ser.NoEncryption()))
    pub(k)
    print('закрытый ключ:', PRIV)

def pub(k):
    d = k.public_key().public_bytes(ser.Encoding.DER, ser.PublicFormat.SubjectPublicKeyInfo)
    with io.open(PUB, 'w', encoding='utf-8', newline='\n') as f:
        f.write('// Открытый ключ автообновления (tools/release.py key): им дисплей проверяет, что прошивка от автора.\n#pragma once\n#include <stdint.h>\n')
        f.write('const uint8_t OTA_PUB[%d] = {%s};\n' % (len(d), ','.join('0x%02x' % x for x in d)))

def load(): return ser.load_pem_private_key(open(PRIV, 'rb').read(), None)

def tag(d, who):
    m = re.search(b'BCFW\\|' + who.encode() + b'\\|(v[0-9.]+)\\|', d)
    if not m: sys.exit('нет подписи BCFW|%s| — не та прошивка' % who)
    return m.group(1).decode()

def private_strings():
    """Личное, чего в открытых файлах быть не должно: всё из private.h, имя пользователя и его папки."""
    w = [os.path.basename(os.path.expanduser('~'))]
    for p in glob.glob(os.path.join(ROOT, '*', '*', 'private.h')):
        w += re.findall(r'#define MY_\w+ "([^"]+)"', io.open(p, encoding='utf-8').read())
    return sorted(set(w))

def pack(car, disp):
    os.makedirs(OUT, exist_ok=True)
    files, t = [], 'BCOTA1\n'
    for who, p in (('car', car), ('disp', disp)):
        d = open(p, 'rb').read(); v = tag(d, who)
        leak = [w for w in private_strings() if w.encode() in d]
        if leak: sys.exit('%s: внутри личное (%d шт.) — собери с -DPUBLIC_BUILD' % (os.path.basename(p), len(leak)))
        files.append(('%s-%s.bin' % (who, v), d))
        t += '%s %s %d %s\n' % (who, v, len(d), hashlib.sha256(d).hexdigest())
    t += 'sig ' + load().sign(t.encode(), ec.ECDSA(hashes.SHA256())).hex() + '\n'
    for f in glob.glob(os.path.join(OUT, '*.bin')): os.remove(f)
    for n, d in files: open(os.path.join(OUT, n), 'wb').write(d)
    io.open(os.path.join(OUT, 'latest.txt'), 'w', newline='\n').write(t)
    check(); print('готово:', OUT)

def check():   # прочитать так же, как дисплей: ключ — из ota_pub.h
    pk = ser.load_der_public_key(bytes(int(x, 16) for x in re.findall(r'0x([0-9a-f]{2})', io.open(PUB, encoding='utf-8').read())))
    t = open(os.path.join(OUT, 'latest.txt'), 'rb').read(); i = t.rindex(b'\nsig ')
    pk.verify(bytes.fromhex(t[i + 5:].decode().strip()), t[:i + 1], ec.ECDSA(hashes.SHA256()))
    for l in t[:i].decode().splitlines()[1:]:
        who, v, n, sha = l.split(); d = open(os.path.join(OUT, '%s-%s.bin' % (who, v)), 'rb').read()
        assert len(d) == int(n) and hashlib.sha256(d).hexdigest() == sha and tag(d, who) == v, who
        print('проверено:', who, v)

if __name__ == '__main__':
    {'key': key, 'pack': pack, 'check': check}[sys.argv[1]](*sys.argv[2:])
