#!/usr/bin/env python3
"""Texturas HD de los juegos SAGE, en dos pasos (en el medio corre Real-ESRGAN; ver hd_sage.ps1).
  hd_sage.py preparar <BFME1|BFME2|RotWK> <trabajo>   lee los .big de C:\\BFME y deja <trabajo>/in/*.png (RGB con borde repetido)
  hd_sage.py terminar <BFME1|BFME2|RotWK> <trabajo>   toma <trabajo>/out/*.png (4x) y deja dds_*/ (para texconv) y raiz/ (jpg/png/tga)
El color de salida se corrige para que, achicado, sea IGUAL al original (el 07/12/2026 se vio que el paquete viejo estaba
oscurecido por texconv: PNG con marca sRGB -> lineal. Por eso aca a texconv le llegan TGA, sin marca, y con --ignore-srgb).
"""
import concurrent.futures as cf, io, json, os, re, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from big import entries

R = '/mnt/c/BFME/'
BORDE = 16


def bigs(j):
    return [R + j + '/' + b for b in sorted(os.listdir(R + j), key=str.lower) if b.lower().endswith('.big') and 'bfme_' not in b]


def leer(p, o, s):
    with open(p, 'rb') as f:
        f.seek(o)
        return f.read(s)


def preparar(j, w):
    os.makedirs(w + '/in', exist_ok=True)
    pack = [x for x in os.listdir(R + j) if x.endswith('bfme_texturas_hd.big')][0]
    viejo = {os.path.splitext(n)[0] for n, o, s in entries(R + j + '/' + pack)}
    src = {}
    for b in (bigs(j) + (bigs('BFME2') if j == 'RotWK' else [])):
        for n, o, s in entries(b):
            k, e = os.path.splitext(n)
            if k.startswith('art/') and 'textures/' in k and e in ('.dds', '.tga', '.jpg', '.png'):
                src.setdefault(k, {}).setdefault(e, (b, o, s))
    ui = set()
    for b in bigs(j):
        for n, o, s in entries(b):
            if 'mappedimages' in n and n.endswith('.ini'):
                ui |= {os.path.splitext(x.lower())[0] for x in re.findall(r'(?im)^\s*Texture\s*=\s*(\S+)', leer(b, o, s).decode('latin-1'))}
    tareas = []
    for k, v in src.items():
        base = k.rsplit('/', 1)[1]
        hc = base.startswith('hc_')
        e = next((x for x in ('.dds', '.tga', '.jpg') if x in v), None)  # orden en que busca el motor
        if not e:
            continue
        if k not in viejo:
            # lo que el paquete viejo no tenia: color de equipo (hc_*.tga y pares .jpg + .png) del BFME1
            if j != 'BFME1' or base in ui or base.startswith('apt') or not (hc or (e == '.jpg' and '.png' in v)):
                continue
        tareas.append((k, e, v, hc))
    plan = []

    def uno(t):
        k, e, v, hc = t
        try:
            im = Image.open(io.BytesIO(leer(*v[e])))
            im.load()
        except Exception as x:
            return ('error', k, repr(x))
        W, H = im.size
        if (W & (W - 1)) or (H & (H - 1)) or max(W, H) > 512 or min(W, H) < 16:
            return ('salteada', k, f'{W}x{H}')
        fmt = {'DXT1': 'BC1_UNORM', 'DXT3': 'BC2_UNORM', 'DXT5': 'BC3_UNORM'}.get(str(im.info.get('compression') or leer(v[e][0], v[e][1], 128)[84:88].decode('latin-1')) if e == '.dds' else '', None)
        rgba = im.convert('RGBA')
        if e == '.dds' and not fmt:
            return ('salteada', k, 'dds sin comprimir')
        if e == '.tga' and not hc:
            fmt = 'BC3_UNORM' if im.mode == 'RGBA' else 'BC1_UNORM'
        sal = 'dds' if fmt else e[1:]
        x4 = j == 'BFME1' and not hc and max(W, H) <= 256 and re.match(r'[a-z]u', k.rsplit('/', 1)[1]) is not None and sal == 'dds'
        pl = k.replace('/', '~')
        a = np.asarray(rgba)
        if hc and max(W, H) >= 512:  # el motor guarda una copia sin comprimir por color de jugador: 5,6 MB cada una
            return ('salteada', k, 'color de equipo grande')
        if fmt and not a[:, :, 3].any():  # texconv toma el alfa todo en cero como opaco
            return ('salteada', k, 'alfa todo en cero')
        np.save(f'{w}/in/{pl}.npy', a)
        rgb = np.pad(a[:, :, :3], ((BORDE, BORDE), (BORDE, BORDE), (0, 0)), 'wrap')
        Image.fromarray(rgb).save(f'{w}/in/{pl}.png', compress_level=1)
        mask = None
        if sal == 'jpg' and '.png' in v:
            m = Image.open(io.BytesIO(leer(*v['.png'])))
            mask = [m.mode, *m.size]
            with open(f'{w}/in/{pl}.mask', 'wb') as f:
                f.write(leer(*v['.png']))
        return ('ok', dict(k=k, pl=pl, sal=sal, fmt=fmt, f=4 if x4 else 2, mask=mask, modo=im.mode, w=W, h=H))

    otros = []
    with cf.ThreadPoolExecutor(20) as ex:
        for r in ex.map(uno, tareas):
            (plan.append(r[1]) if r[0] == 'ok' else otros.append(r))
    json.dump(plan, open(w + '/plan.json', 'w'))
    perdidas = [o for o in otros if o[1] in viejo]
    print(f'{j}: {len(plan)} texturas ({sum(p["f"] == 4 for p in plan)} a 4x, {sum(p["sal"] != "dds" for p in plan)} de color de equipo); '
          f'{len(otros)} salteadas, {len(perdidas)} de ellas estaban en el paquete viejo: {perdidas[:5]}; sin fuente: {len(viejo - set(src))}')


def termina_una(t):
    w, p = t
    # en in/ tambien estan el .npy y el .mask: Real-ESRGAN llama .png.png a la salida del .png (el .png pelado es la mascara)
    o = f'{w}/out/{p["pl"]}.png.png'
    if not os.path.exists(o):
        return 'sin salida ' + p['k']
    a = np.load(f'{w}/in/{p["pl"]}.npy')
    W, H, f = p['w'], p['h'], p['f']
    big = Image.open(o).convert('RGB').crop((BORDE * 4, BORDE * 4, (BORDE + W) * 4, (BORDE + H) * 4))
    if f != 4:
        big = big.resize((W * f, H * f), Image.LANCZOS)
    x = np.asarray(big).astype(np.float32)
    # color: la diferencia (suavizada) contra el original se suma de vuelta
    chico = x.reshape(H, f, W, f, 3).mean((1, 3))
    dif = a[:, :, :3].astype(np.float32) - chico
    for c in range(3):
        d = Image.fromarray(np.pad(dif[:, :, c], 2, 'wrap'))
        d = d.resize(((W + 4) * f, (H + 4) * f), Image.BILINEAR).crop((2 * f, 2 * f, (W + 2) * f, (H + 2) * f))
        x[:, :, c] += np.asarray(d)
    x = np.clip(x + 0.5, 0, 255).astype(np.uint8)
    al = a[:, :, 3]
    if (al == al.flat[0]).all():
        A = np.full((H * f, W * f), al.flat[0], np.uint8)
    else:
        A = np.asarray(Image.fromarray(np.pad(al, 4, 'wrap')).resize(((W + 8) * f, (H + 8) * f), Image.BICUBIC).crop((4 * f, 4 * f, (W + 4) * f, (H + 4) * f)))
    raiz = f'{w}/raiz/{p["k"]}'
    os.makedirs(os.path.dirname(raiz), exist_ok=True)
    if p['sal'] == 'dds':
        d = f'{w}/dds_{p["fmt"]}'
        os.makedirs(d, exist_ok=True)
        Image.fromarray(np.dstack([x, A])).save(f'{d}/{p["pl"]}.tga')
    elif p['sal'] == 'tga':
        Image.fromarray(np.dstack([x, A]) if p['modo'] == 'RGBA' else x).save(raiz + '.tga')
    else:
        Image.fromarray(x).save(raiz + '.jpg', quality=95, subsampling=0)
        if p['mask']:
            m = Image.open(f'{w}/in/{p["pl"]}.mask')
            m.load()
            if m.mode == 'P':
                m = m.convert('RGBA' if 'transparency' in m.info else 'RGB')
            m.resize((m.width * f, m.height * f), Image.BICUBIC).save(raiz + '.png')
    return None


def terminar(j, w):
    plan = json.load(open(w + '/plan.json'))
    with cf.ProcessPoolExecutor(16) as ex:
        mal = [r for r in ex.map(termina_una, [(w, p) for p in plan], chunksize=8) if r]
    print(f'{j}: {len(plan) - len(mal)} terminadas, {len(mal)} mal {mal[:5]}')


def verificar(j, w):
    """Despues de texconv: brillo y alfa de cada archivo final contra su original."""
    plan = json.load(open(w + '/plan.json'))
    r, mal = [], []
    for p in plan:
        q = f'{w}/raiz/{p["k"]}.{p["sal"]}'
        if not os.path.exists(q):
            mal.append((p['k'], 'falta'))
            continue
        im = Image.open(q)
        b = np.asarray(im.convert('RGBA')).astype(float)  # sin resize: PIL multiplica por el alfa
        a = np.load(f'{w}/in/{p["pl"]}.npy').astype(float)
        d = [abs(b[:, :, c].mean() - a[:, :, c].mean()) for c in range(4)]
        r.append(max(d[:3]))
        if max(d[:3]) > 4 or d[3] > 6 or im.size != (p['w'] * p['f'], p['h'] * p['f']):
            mal.append((p['k'], p['fmt'], [round(v, 1) for v in d], im.size))
    print(f'{j}: diferencia de color media {np.mean(r):.2f}, peor {max(r):.1f} (de 255); {len(mal)} fuera de margen')
    for m in mal[:25]:
        print('   ', m)


if __name__ == '__main__':
    globals()[sys.argv[1]](sys.argv[2], sys.argv[3])
