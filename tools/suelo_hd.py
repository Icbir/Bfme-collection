#!/usr/bin/env python3
"""Baldosas HD del suelo del BFME1 (las usa bfme_fix\\bfme1_suelo.inc).
  suelo_hd.py preparar <trabajo> [filtro]   terrain.big (+ art/terrain del 2.22) -> in/*.png   (despues: Real-ESRGAN 4x a out/)
  suelo_hd.py terminar <trabajo>            -> tga/*.tga  (filas en el orden de la textura del juego; despues texconv BC1 a dds/)
  suelo_hd.py empacar <trabajo> <salida>    -> bfme_suelo_hd.dat
Muchos pastos originales estan pasados de enfoque (puntos blancos y negros de un pixel): agrandarlos tal cual da el mismo
granulado mas grande. Se mide ese ruido y se suaviza en proporcion antes de agrandar.
"""
import concurrent.futures as cf, json, os, struct, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from big import entries
B = '/mnt/c/BFME/BFME1/'
BORDE = 16


def borrar(a, s):
    """gauss separable con bordes repetidos (la baldosa se repite)"""
    r = max(1, int(3 * s + 0.5))
    k = np.exp(-np.arange(-r, r + 1) ** 2 / (2 * s * s)); k /= k.sum()
    for ax in (0, 1):
        a = sum(np.roll(a, i - r, ax) * k[i] for i in range(2 * r + 1))
    return a


def ruido(a):
    """energia de 1 pixel contra la de 2-3 pixeles, en luminancia: ~0.6 en una foto normal, >1 si esta pasada de enfoque"""
    y = a @ np.array([.11, .59, .30])
    b1, b2 = borrar(y, .7), borrar(y, 1.6)
    return float(np.std(y - b1) / (np.std(b1 - b2) + .5)), float(np.std(y - b1))


def leer():
    vistos = {}
    for b in ('_patch222textures.big', 'terrain.big'):
        with open(B + b, 'rb') as f:
            for n, o, s in entries(B + b):
                if n.startswith('art/terrain/') and n.endswith('.tga') and n not in vistos:
                    f.seek(o); d = f.read(s)
                    w, h, bpp = *struct.unpack('<HH', d[12:16]), d[16] // 8
                    if d[2] != 2 or bpp not in (3, 4) or w > 1024 or h < 64 or w < 64:
                        continue
                    ini = 18  # el juego no mira el largo del id ni el origen: filas en orden de archivo
                    m = np.frombuffer(d, np.uint8, w * h * bpp, ini).reshape(h, w, bpp)[:, :, :3]
                    vistos[n] = m
    return vistos


def preparar(w, filtro=''):
    os.makedirs(w + '/in', exist_ok=True)
    info = {}
    for n, m in leer().items():
        base = os.path.basename(n)[:-4]
        if filtro and not any(x in base for x in filtro.split(',')):
            continue
        a = m.astype(np.float64)
        r, e = ruido(a)
        s = 0.0 if e < 6 else float(np.clip((r - 0.75) * 1.1, 0, 0.95))
        if s > 0.25:
            a = borrar(a, s)
        info[base] = dict(n=n, w=m.shape[1], h=m.shape[0], r=round(r, 2), e=round(e, 1), s=round(s, 2))
        img = np.clip(a + .5, 0, 255).astype(np.uint8)[::-1, :, ::-1]  # derecho y RGB para la red
        Image.fromarray(np.pad(img, ((BORDE,) * 2, (BORDE,) * 2, (0, 0)), 'wrap')).save(f'{w}/in/{base}.png', compress_level=1)
    json.dump(info, open(w + '/info.json', 'w'))
    ss = [v['s'] for v in info.values()]
    print(len(info), 'texturas; suavizadas', sum(x > .25 for x in ss), 'mucho (>0.7):', sum(x > .7 for x in ss))


def una(t):
    w, base, v, m = t
    o = f'{w}/out/{base}.png'
    if not os.path.exists(o):
        return base
    W, H = v['w'], v['h']
    x = np.asarray(Image.open(o).convert('RGB').crop((BORDE * 4, BORDE * 4, (BORDE + W) * 4, (BORDE + H) * 4))).astype(np.float32)
    a = m[::-1, :, ::-1].astype(np.float64)
    # mismo color que el original, sin devolverle el granulado: solo se corrige lo ancho (3 pixeles)
    dif = borrar(a - x.reshape(H, 4, W, 4, 3).mean((1, 3)), 3.0).astype(np.float32)
    for c in range(3):
        d = Image.fromarray(np.pad(dif[:, :, c], 2, 'wrap')).resize(((W + 4) * 4, (H + 4) * 4), Image.BILINEAR).crop((8, 8, (W + 2) * 4, (H + 2) * 4))
        x[:, :, c] += np.asarray(d)
    if v['s'] > .25:
        # lo suavizado queda liso: se le devuelve grano en luminancia, un poco del original a su tamanio y, 4 veces mas fino,
        # el mismo dibujo repetido (pasto chico en vez de puntos de un pixel)
        q = v['s'] / .95
        y = a @ np.array([.30, .59, .11]); alto = y - borrar(y, 1.2)
        alto = np.clip(alto / (alto.std() + .5), -2.2, 2.2)
        grueso = np.asarray(Image.fromarray(np.pad(alto, 4, 'wrap').astype(np.float32)).resize(((W + 8) * 4, (H + 8) * 4), Image.BICUBIC).crop((16, 16, (W + 4) * 4, (H + 4) * 4)))
        fino = np.tile(alto, (4, 4)).astype(np.float32)
        luz = np.clip(x.mean(2) / 90.0, .25, 1.3)
        x += ((grueso * 5.0 + fino * 9.0) * q * luz)[:, :, None]
    Image.fromarray(np.clip(x + .5, 0, 255).astype(np.uint8)).save(f'{w}/tga/{base}.tga')


def terminar(w):
    os.makedirs(w + '/tga', exist_ok=True)
    info = json.load(open(w + '/info.json')); src = leer()
    with cf.ProcessPoolExecutor(14) as ex:
        mal = [r for r in ex.map(una, [(w, b, v, src[v['n']]) for b, v in info.items()]) if r]
    print('terminadas', len(info) - len(mal), 'mal', mal[:5])


def empacar(w, sal):
    info = json.load(open(w + '/info.json')); src = leer()
    tiles, hs = [], []
    for b, v in info.items():
        m = src[v['n']]
        for ty in range(v['h'] // 64):
            for tx in range(v['w'] // 64):
                tiles.append((b, tx, ty)); hs.append(m[ty * 64:ty * 64 + 64, tx * 64:tx * 64 + 64].reshape(-1, 3))
    P = np.stack(hs).astype(np.uint64)
    P = P[:, :, 0] | (P[:, :, 1] << np.uint64(8)) | (P[:, :, 2] << np.uint64(16))
    h = np.full(len(tiles), 0xCBF29CE484222325, np.uint64)
    with np.errstate(over='ignore'):
        for i in range(4096):
            h = (h ^ P[:, i]) * np.uint64(0x100000001B3)
    unicos = {}
    for i, x in enumerate(h.tolist()):
        unicos.setdefault(x, i)
    orden = sorted(unicos)
    with open(sal, 'wb') as f:
        f.write(struct.pack('<4I', 0x31445348, len(orden), 32768 + 8192 + 2048, len(orden)))
        # los datos van agrupados por textura; el indice, ordenado por hash
        pos = {x: k for k, x in enumerate(sorted(orden, key=lambda x: unicos[x]))}
        for x in orden:
            f.write(struct.pack('<QII', x, pos[x], 0))
        cb = cm = None
        for x in sorted(orden, key=lambda x: unicos[x]):
            b, tx, ty = tiles[unicos[x]]
            if b != cb:
                d = open(f'{w}/dds/{b}.dds', 'rb').read(); cb = b
                W, H = info[b]['w'] * 4, info[b]['h'] * 4; o = 128; cm = []
                assert struct.unpack('<II', d[12:20]) == (H, W) and d[84:88] == b'DXT1', b
                for k in range(3):
                    bw, bh = (W >> k) // 4, (H >> k) // 4
                    cm.append(np.frombuffer(d, np.uint8, bw * bh * 8, o).reshape(bh, bw, 8)); o += bw * bh * 8
            for k, m in enumerate(cm):
                q = 64 >> k  # bloques por baldosa
                y1 = m.shape[0] - ty * q  # la fila 0 de la memoria es la de abajo
                f.write(m[y1 - q:y1, tx * q:tx * q + q].tobytes())
    print(len(tiles), 'baldosas,', len(orden), 'distintas,', os.path.getsize(sal) >> 20, 'MB')


if __name__ == '__main__':
    globals()[sys.argv[1]](*sys.argv[2:])
