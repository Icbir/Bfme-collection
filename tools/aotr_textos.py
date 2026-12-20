#!/usr/bin/env python3
"""Textos de Age of the Ring en espanol.
Cada etiqueta cuyo texto en ingles es igual al del Rey Brujo (English.big del mod) toma el texto del Rey Brujo en
espanol; tambien sirve el mismo texto en ingles con otra etiqueta (nombres repetidos). --informe cuenta lo que falta."""
import re, struct, sys, collections
sys.path.insert(0, '/mnt/f/gow2port/herramientas/bfme')

A = '/mnt/c/AgeoftheRing'
R = '/mnt/c/BFME/RotWK/lang'
B2 = '/mnt/c/BFME/BFME2/lang'


def de_big(p, nombre):
    with open(p, 'rb') as f:
        h = f.read(16); n = struct.unpack('>I', h[8:12])[0]
        for _ in range(n):
            o, s = struct.unpack('>II', f.read(8)); b = b''
            while (c := f.read(1)) != b'\0': b += c
            if b.decode('latin-1').lower().replace('\\', '/') == nombre:
                f.seek(o); return f.read(s)


def csf(d):
    n = struct.unpack('<5I', d[4:24])[1]; p = 24; out = {}
    for _ in range(n):
        cnt, ln = struct.unpack('<II', d[p + 4:p + 12]); p += 12
        nom = d[p:p + ln].decode('latin-1').lower(); p += ln
        for i in range(cnt):
            tag = d[p:p + 4]; m = struct.unpack('<I', d[p + 4:p + 8])[0]; p += 8
            t = bytes((~b) & 255 for b in d[p:p + m * 2]).decode('utf-16-le'); p += m * 2
            if tag == b'WRTS': p += 4 + struct.unpack('<I', d[p:p + 4])[0]
            if i == 0: out[nom] = t.replace('\r', '').replace('\n', '\\n')
    return out


def leer_str(d):
    """lista de (etiqueta, texto o None, (inicio, fin) del texto en el archivo)"""
    t = d.decode('cp1252', 'replace'); out = []; et = None; tx = None; pos = None
    p = 0
    for l in t.splitlines(True):
        s = l.strip()
        if s and not s.startswith('//'):
            if et is None: et = s.split('//')[0].strip()
            elif s.upper().split('//')[0].strip() == 'END':
                out.append((et, tx, pos)); et = tx = pos = None
            elif tx is None:
                i = l.find('"'); j = l.rfind('"')
                if i >= 0 and j > i: tx = l[i + 1:j]; pos = (p + i + 1, p + j)
        p += len(l)
    return t, out


def norm(s): return re.sub(r'\s+', ' ', s.replace('\\n', ' ')).strip().lower()


def base():
    """(ingles por etiqueta, espanol por etiqueta)"""
    en = {e.lower(): x for e, x, _ in leer_str(de_big(A + '/rotwk/lang/English.big', 'data/lotr.str'))[1] if x}
    es = csf(de_big(B2 + '/spanishpatch105.big', 'lotr.csf'))
    es.update(csf(de_big(R + '/spanish.big', 'lotr.csf')))
    return en, es


if __name__ == '__main__':
    en, es = base()
    d = open(A + '/aotr/data/lotr.str', 'rb').read()
    t, ent = leer_str(d)
    por_texto = {}
    for k, x in en.items():
        if k in es and norm(x): por_texto.setdefault(norm(x), es[k])
    c = collections.Counter(); faltan = {}; letras = collections.Counter()
    for e, x, _ in ent:
        if not x or not re.search('[a-zA-Z]{2}', x): q = 'sin texto'
        elif e.lower() in es and e.lower() in en and norm(en[e.lower()]) == norm(x): q = 'igual etiqueta'
        elif norm(x) in por_texto: q = 'igual texto'
        else:
            q = 'falta'; faltan[norm(x)] = (e, x)
        c[q] += 1; letras[q] += len(x or '')
    print('entradas', len(ent), dict(c), 'letras', dict(letras))
    print('faltan distintos', len(faltan), 'letras', sum(len(x) for _, x in faltan.values()))
    print(collections.Counter(e.split(':')[0].lower() for e, _ in faltan.values()).most_common(25))
    s2 = de_big(R + '/spanishpatch202.big', 'data/lotr.str')
    print('spanishpatch202:', [x for x in leer_str(s2)[1]][2000:2006])
