#!/usr/bin/env python3
"""Lista o extrae archivos .big (BIGF/BIG4) de los juegos SAGE (BFME).
Uso: big.py list <archivo.big> [filtro]
     big.py extract <archivo.big> <destino> [filtro]   (filtro = prefijo/substring en minusculas)
"""
import os, struct, sys


def entries(path):
    with open(path, 'rb') as f:
        magic = f.read(4)
        if magic not in (b'BIGF', b'BIG4'):
            raise SystemExit(f'{path}: no es BIG ({magic!r})')
        f.read(4)  # tamanio total (LE)
        count, _hdr = struct.unpack('>II', f.read(8))
        out = []
        for _ in range(count):
            off, size = struct.unpack('>II', f.read(8))
            name = bytearray()
            while True:
                c = f.read(1)
                if c in (b'\0', b''):
                    break
                name += c
            out.append((name.decode('latin-1').replace('\\', '/').lower(), off, size))
        return out


def main():
    cmd, big = sys.argv[1], sys.argv[2]
    if cmd == 'list':
        filt = sys.argv[3] if len(sys.argv) > 3 else ''
        for n, o, s in entries(big):
            if filt in n:
                print(f'{s}\t{n}')
    elif cmd == 'extract':
        dest = sys.argv[3]
        filt = sys.argv[4] if len(sys.argv) > 4 else ''
        with open(big, 'rb') as f:
            for n, o, s in entries(big):
                if filt not in n:
                    continue
                p = os.path.join(dest, *n.split('/'))
                os.makedirs(os.path.dirname(p), exist_ok=True)
                f.seek(o)
                with open(p, 'wb') as g:
                    g.write(f.read(s))


if __name__ == '__main__':
    main()
