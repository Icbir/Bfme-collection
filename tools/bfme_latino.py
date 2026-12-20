#!/usr/bin/env python3
"""Textos de BFME1 (2.22), BFME2 y Rey Brujo (2.02) en espanol latino neutro. Comparte modelo, cache y NEUTRO con aotr_traducir.py.
  bfme_latino.py lista | traducir URL | armar   -> bfme_trabajo/latino/<juego>/<archivo>.big
Trabaja por renglon: lo que tiene formas de Espana se corrige y lo que EA o el parche dejaron en ingles se traduce."""
import sys, re, os, struct, json, threading
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, '/mnt/f/gow2port/herramientas/bfme')
from aotr_textos import de_big, csf, leer_str
import aotr_traducir as T
O = '/mnt/f/BFME Coleccion/_origen/'
SAL = '/mnt/f/gow2port/bfme_trabajo/latino/'
ORIG = SAL + 'original/'   # copias de los .big de antes del cambio (siempre se parte de ellas)
J = [('BFME1', '!!bfme_espanol_222.big', 'data\\lotr.str'), ('BFME2', 'spanishpatch105.big', 'lotr.csf'), ('RotWK', 'spanishpatch202.big', 'data\\lotr.str')]
SEP = re.compile(r'(\r?\n|\\n)')
MAPAS = [('BFME1', '/mnt/c/BFME/BFME1/_patch222maps.big'), ('RotWK', '/mnt/c/BFME/RotWK/maps.big'), ('RotWK', '/mnt/c/BFME/RotWK/__patch202.big')]

def datos(j, b, n): return de_big(ORIG + b, n.replace('\\', '/'))
def textos(d, n):
    if n.endswith('.csf'): return csf(d)
    return {e.lower(): x for e, x, _ in leer_str(d)[1] if x}
def en_ingles():
    r = {'BFME1': textos(de_big('/mnt/c/BFME/BFME1/_patch222.big', 'data/lotr.str'), '.str'),
         'BFME2': textos(de_big('/mnt/f/gow2port/bfme_idiomas/BFME2/lang/englishpatch105.big', 'data/lotr.str'), '.str')}
    r['RotWK'] = textos(de_big('/mnt/c/AgeoftheRing/rotwk/lang/English.big', 'data/lotr.str'), '.str')
    return r
def k(p): return T.junta(p).replace('\x85', '...').replace('…', '...')
def sueltos(x): return [k(p) for p in SEP.split(x)[::2]]
def suelto_en(p):
    w = re.findall(r"[^\W\d_]+", p.lower())
    return not set(w) & set('de la el los las que en y un una con por para no se del al su es a lo te tu sin más'.split()) and not re.search('[áéíóúñ¡¿]', p.lower()) and \
        bool(set(w) & set('the and of is are by can given with for damage armor armour enemy enemies increases required gains seconds minutes arrows units we you they have been when range delay repair radius bow vision amount modifier type debuff buff build time max maximum reload requires level allows passive ability active attack attacks speed health summons summon weapon weapons unit hero heroes cost build recruit upgrade upgrades immune deals gain against their its this that will all only more less resources duration cooldown left click icon target building buildings structure structures cavalry infantry battalion battalions horde hordes tower towers from while nearby'.split())) and len(w) > 1
def extras(j, n):
    """textos de los map.str que no estan en el lotr.str y no cambian de un mapa a otro: el motor busca primero en el lotr.str, asi
    que alcanza con agregarlos ahi y los mapas no se tocan (en red tienen que ser iguales en todas las PC)"""
    if n.endswith('.csf'): return {}
    ya = textos(datos(*[q for q in J if q[0] == j][0]), n); o = {}; no = set()
    for jj, p in MAPAS:
        if jj != j: continue
        f = open(p, 'rb'); h = f.read(16); b = f.read(struct.unpack('>I', h[12:16])[0]); i = 0
        for _ in range(struct.unpack('>I', h[8:12])[0]):
            z = b.index(b'\0', i + 8); a = b[i + 8:z].decode('latin1').lower(); of, s = struct.unpack('>II', b[i:i + 8]); i = z + 1
            if not a.endswith('map.str'): continue
            f.seek(of)
            for e, x, _x in leer_str(f.read(s))[1]:
                if not x or '"' in x or e.lower() in ya or not re.match(r'[\w-]+:\S+$', e): continue
                if e.lower() in o and o[e.lower()] != x: no.add(e.lower())
                o[e.lower()] = x
    return {e: x for e, x in o.items() if e not in no}
def listas():
    en = en_ingles(); ing = {}; esp = {}
    for j, b, n in J:
        for e, x in textos(datos(j, b, n), n).items():
            igual = en[j].get(e, '') ; igual = set(sueltos(igual))
            for p in sueltos(x):
                if not T.hay(p): continue
                if T.ingles(p) or suelto_en(p) or (p in igual and ' ' in p and (not e.startswith('map:') or e.endswith('/desc')) and re.search(r'[a-z]{3}', p)): ing.setdefault(p, j + ' ' + e)
                elif T.espana(sin(p)[1]): esp.setdefault(p, j + ' ' + e)
        for e, x in extras(j, n).items():
            for p in sueltos(x):
                if T.hay(p) and p not in esp: ing.setdefault(p, j + ' mapa ' + e)
    return ing, esp

def sin(p):
    """saca el * del principio y la tecla rapida, que se vuelven a poner igual"""
    a = '*' if p.startswith('*') else ''
    t, q = T.tecla(p[len(a):])
    return a, T.junta(t).replace('"', "'"), q
def poner(p, t):
    a, _, q = sin(p)
    if q:
        m = re.search(r'\(\s*&\w\s*\)', p)
        i = -1 if m else t.lower().find(q.lower())
        t = t + ' (&' + q + ')' if i < 0 else t[:i] + '&' + t[i:]
    return a + t

def traducir(url):
    ing, esp = listas(); g = T.glosario(T.enteros()); lk = threading.Lock(); mal = []
    def corre(L, arch, gl, sis, ok, tam0):
        f = open(arch, 'a', encoding='utf-8')
        def uno(l):
            for tam, temp in ((tam0, 0.1), (1, 0.2), (1, 0.6), (1, 0.8)):
                sig = []
                for i in range(0, len(l), tam):
                    q = l[i:i + tam]
                    try: o = T.pedir(url, q, gl, temp, sis)
                    except Exception: o = {}
                    for n, s in enumerate(q):
                        b = o.get(n + 1) if len(o) == len(q) else None
                        if b and ok(s, b):
                            with lk: f.write(json.dumps([s, b], ensure_ascii=False) + '\n'); f.flush()
                        else: sig.append(s)
                l = sig
            mal.extend(l)
        with ThreadPoolExecutor(4) as ex: list(ex.map(uno, [L[i:i + tam0] for i in range(0, len(L), tam0)]))
    c = T.cache(); L = sorted(set(sin(p)[1] for p in ing) - set(c)); print('del ingles', len(L), flush=True)
    corre(L, T.CACHE, g, T.SIS, T.vale, 12)
    c = T.cache(); nn = T.neutros()
    L = sorted(s for s in set(sin(p)[1] for p in esp) | set(c[s] for s in set(sin(p)[1] for p in ing) if s in c and T.espana(c[s])) if s not in nn)
    print('de Espana', len(L), flush=True)
    corre(L, T.NEUTRO, {}, T.SIS_N, lambda s, b: T.vale(s, b) and not T.espana(b) and 0.6 < len(b) / len(s) < 1.6, 8)
    print('FIN sin poder', len(mal)); print('\n'.join(mal))

def big(sal, nombre, d):
    n = nombre.encode() + b'\0'; ini = 16 + 8 + len(n)
    os.makedirs(os.path.dirname(sal), exist_ok=True)
    open(sal, 'wb').write(b'BIG4' + struct.pack('<I', ini + len(d)) + struct.pack('>II', 1, ini) + struct.pack('>II', ini, len(d)) + n + d)
def armar():
    ing, esp = listas(); c = T.cache(); nn = T.neutros()
    def cambia(x):
        p = SEP.split(x)
        for i in range(0, len(p), 2):
            q = k(p[i])
            if q in ing: t = c.get(sin(q)[1]); t = nn.get(t, t)
            elif q in esp: t = nn.get(sin(q)[1])
            else: continue
            if t: s = p[i]; p[i] = s[:len(s) - len(s.lstrip())] + poner(q, t) + s[len(s.rstrip()):]
        return T.lexico(''.join(p))
    for j, b, n in J:
        d = datos(j, b, n); tot = 0
        if n.endswith('.csf'):
            o = bytearray(d[:24]); p = 24; N = struct.unpack('<5I', d[4:24])[1]
            for _ in range(N):
                cnt, ln = struct.unpack('<II', d[p + 4:p + 12]); o += d[p:p + 12 + ln]; p += 12 + ln
                for _ in range(cnt):
                    tag = d[p:p + 4]; m = struct.unpack('<I', d[p + 4:p + 8])[0]; p += 8
                    t = bytes((~z) & 255 for z in d[p:p + m * 2]).decode('utf-16-le'); p += m * 2
                    u = cambia(t); tot += u != t; w = u.encode('utf-16-le')
                    o += tag + struct.pack('<I', len(w) // 2) + bytes((~z) & 255 for z in w)
                    if tag == b'WRTS': z = 4 + struct.unpack('<I', d[p:p + 4])[0]; o += d[p:p + z]; p += z
            o += d[p:]; r = bytes(o)
        else:
            t, L = leer_str(d); o = []; q = 0
            for e, x, pos in L:
                if not x: continue
                u = cambia(x)
                if u != x: o += [d[q:pos[0]], u.encode('cp1252')]; q = pos[1]; tot += 1
            ex = extras(j, n); r = b''.join(o) + d[q:]
            r += ''.join('\r\n%s\r\n"%s"\r\nEND\r\n' % (e, cambia(x)) for e, x in ex.items()).encode('cp1252', 'replace'); print(j, 'de mapas', len(ex))
        assert list(textos(r, n))[:len(textos(d, n))] == list(textos(d, n))
        big(SAL + j + '/' + b, n, r); print(j, 'textos cambiados', tot, 'bytes', len(d), len(r))

if __name__ == '__main__':
    os.makedirs(ORIG, exist_ok=True)
    for j, b, n in J:
        if not os.path.exists(ORIG + b):
            import shutil; shutil.copyfile('/mnt/c/BFME/' + j + '/' + ('' if j == 'BFME1' else 'lang/') + b, ORIG + b)
    q = sys.argv[1]
    if q == 'lista':
        ing, esp = listas(); print('ingles', len(ing), 'Espana', len(esp))
        for L in (ing, esp):
            z = sorted(L.items()); print('\n'.join('%s  [%s]' % (a[:110], e) for a, e in z[::max(1, len(z) // 35)]))
    elif q == 'traducir': traducir(sys.argv[2])
    elif q == 'armar': armar()
