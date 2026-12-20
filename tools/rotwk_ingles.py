#!/usr/bin/env python3
"""Textos en ingles del Rey Brujo 2.02: las etiquetas de spanishpatch202.big (original) con el ingles del Rey Brujo (English.big de AotR)
o del BFME2 1.05; lo que el 2.02 agrega y solo esta en espanol se traduce con el modelo local.
  rotwk_ingles.py URL  -> bfme_idiomas/RotWK/lang/englishpatch202.big"""
import sys, re, json, os
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, '/mnt/f/gow2port/herramientas/bfme')
from aotr_textos import de_big, leer_str
import aotr_traducir as T, bfme_latino as B
C = T.T + 'a_ingles.jsonl'
SIS = '''You translate short interface texts of a Lord of the Rings strategy game (The Battle for Middle-earth II: The Rise of the Witch-king) from Spanish to English.
- Return exactly one line per line received, with the same number: "1| text". Nothing else.
- Use Tolkien's original English names. Keep numbers, signs and marks like %d and %s. If a line is already in English, return it unchanged.
- No double quotes, no explanations.'''
n = 'data\\lotr.str'; d = de_big(B.ORIG + 'spanishpatch202.big', 'data/lotr.str'); t, L = leer_str(d); e = B.en_ingles()
en = dict(e['BFME2']); en.update(e['RotWK'])
g = {}
for a, b in T.glosario(T.enteros()).items():
    if len(b) > 3: g.setdefault(b, a)
def ya():
    return dict(json.loads(l) for l in open(C, encoding='utf-8')) if os.path.exists(C) else {}
falta = [(x[0], x[1]) for x in L if x[1] and x[0].lower() not in en]
# el mismo texto en espanol con otra etiqueta ya dice como era en ingles
igual = {}
for x in L:
    if x[1] and x[0].lower() in en: igual.setdefault(x[1], en[x[0].lower()])
P = sorted(set(B.sin(p)[1] for _, x in falta if x not in igual for p in B.sueltos(x) if T.hay(p) and not T.ingles(p) and not B.suelto_en(p)) - set(ya()))
print('sin ingles', len(falta), 'mismo texto', sum(x in igual for _, x in falta), 'renglones a traducir', len(P), flush=True)
f = open(C, 'a', encoding='utf-8'); mal = []
def uno(l):
    for tam, temp in ((10, 0.1), (1, 0.2), (1, 0.6)):
        sig = []
        for i in range(0, len(l), tam):
            q = l[i:i + tam]
            try: o = T.pedir(sys.argv[1], q, g, temp, SIS)
            except Exception: o = {}
            for k, s in enumerate(q):
                b = o.get(k + 1) if len(o) == len(q) else None
                num = lambda z: sorted(re.findall(r'\d+|%l?[ds]', z))
                if b and num(b) == num(s) and not re.search(r'[¡¿|\\]', b): f.write(json.dumps([s, b], ensure_ascii=False) + '\n'); f.flush()
                else: sig.append(s)
        l = sig
    mal.extend(l)
with ThreadPoolExecutor(4) as ex: list(ex.map(uno, [P[i:i + 10] for i in range(0, len(P), 10)]))
print('sin poder', len(mal), mal[:20]); c = ya()
def pasa(x):
    p = B.SEP.split(x)
    for i in range(0, len(p), 2):
        q = B.k(p[i]); s = p[i]
        if T.hay(q) and B.sin(q)[1] in c: p[i] = s[:len(s) - len(s.lstrip())] + B.poner(q, c[B.sin(q)[1]]) + s[len(s.rstrip()):]
    return ''.join(p)
o = []; q = 0
for et, x, pos in L:
    if not x: continue
    u = en.get(et.lower()) or igual.get(x) or pasa(x)
    u = u.replace('\r', '').replace('\n', '\\n').replace('"', "'")
    if u != x: o += [d[q:pos[0]], u.encode('cp1252', 'replace')]; q = pos[1]
r = b''.join(o) + d[q:]
assert [x[0] for x in leer_str(r)[1]] == [x[0] for x in L]
B.big('/mnt/f/gow2port/bfme_idiomas/RotWK/lang/englishpatch202.big', n, r); R = B.textos(r, n)
print('listo', len(R), 'con acentos', sum(bool(re.search('[ñ¡¿]|ción', v)) for v in R.values()))
for a, b in falta[::max(1, len(falta) // 40)]: print('  ', b[:110], '=>', R[a.lower()][:120])
