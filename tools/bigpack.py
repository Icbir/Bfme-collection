#!/usr/bin/env python3
"""Arma un archivo .big (BIGF) con el contenido de una carpeta, para los juegos SAGE (BFME).
El motor lee los .big en orden alfabetico y gana el primero que tiene cada archivo: por eso se le pone
un nombre que empiece con '!' (va antes que '_patch...' y que los .big del juego).
Uso: bigpack.py <carpeta_raiz> <salida.big>   (las rutas internas son relativas a la raiz, con '\\')"""
import os, struct, sys

root, out = sys.argv[1], sys.argv[2]
files = []
for dp, dn, fn in os.walk(root):
    dn.sort()
    for n in sorted(fn):
        p = os.path.join(dp, n)
        rel = os.path.relpath(p, root).replace('/', '\\')
        files.append((rel, p, os.path.getsize(p)))
names = [r.encode('latin-1') for r, _, _ in files]
hdr = 16 + sum(8 + len(n) + 1 for n in names) + 8  # + "L253" y 4 ceros
off = hdr
index = bytearray()
for (rel, p, sz), n in zip(files, names):
    index += struct.pack('>II', off, sz) + n + b'\0'
    off += sz
total = off
with open(out, 'wb') as f:
    f.write(b'BIGF' + struct.pack('<I', total) + struct.pack('>II', len(files), hdr))
    f.write(index)
    f.write(b'L253\0\0\0\0')
    for rel, p, sz in files:
        with open(p, 'rb') as g:
            while True:
                b = g.read(1 << 20)
                if not b:
                    break
                f.write(b)
print(f'{out}: {len(files)} archivos, {total / 1048576:.0f} MB')
