#!/usr/bin/env python3
"""Mezcla los textos del parche 2.22 (data/lotr.str, en ingles) con los del juego en espanol (lotr.csf):
cada etiqueta del .str toma el texto espanol si existe; las nuevas del 2.22 quedan en ingles.
Uso: merge_str.py lotr.str lotr.csf salida.str [informe.txt]
Formato .str: ETIQUETA / "texto" / END  (saltos de linea como \\n). Se escribe en Latin-1 (el motor pasa cada byte a un caracter)."""
import re, struct, sys


def read_csf(path):
    d = open(path, 'rb').read()
    assert d[:4] == b' FSC', d[:4]
    ver, nlab, nstr, _unk, lang = struct.unpack('<5I', d[4:24])
    p = 24
    out = {}
    for _ in range(nlab):
        if d[p:p + 4] != b' LBL':
            raise ValueError(f'LBL esperado en {p}')
        cnt, ln = struct.unpack('<II', d[p + 4:p + 12]); p += 12
        name = d[p:p + ln].decode('latin-1'); p += ln
        texts = []
        for _ in range(cnt):
            tag = d[p:p + 4]; n = struct.unpack('<I', d[p + 4:p + 8])[0]; p += 8
            raw = bytes((~b) & 0xFF for b in d[p:p + n * 2]); p += n * 2
            texts.append(raw.decode('utf-16-le'))
            if tag == b'WRTS':
                m = struct.unpack('<I', d[p:p + 4])[0]; p += 4 + m
        if texts:
            out[name.lower()] = (name, texts[0])
    return out


def read_str(path):
    txt = open(path, 'rb').read().decode('utf-8', 'replace')
    entries = []  # (label, raw_body_lines)
    lines = txt.splitlines()
    i = 0
    while i < len(lines):
        l = lines[i].strip()
        if not l or l.startswith('//') or l.startswith(';'):
            entries.append((None, lines[i])); i += 1; continue
        label = l; body = []
        i += 1
        while i < len(lines) and lines[i].strip().upper() != 'END':
            body.append(lines[i]); i += 1
        i += 1
        entries.append((label, body))
    return entries


def esc(s):
    return s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n').replace('\r', '')


def main():
    strf, csff, outf = sys.argv[1:4]
    rep = sys.argv[4] if len(sys.argv) > 4 else None
    es = read_csf(csff)
    entries = read_str(strf)
    out = []; nes = nen = 0; en_left = []
    for label, body in entries:
        if label is None:
            out.append(body); continue
        k = label.lower()
        if k in es:
            t = es[k][1]
            try:
                t.encode('latin-1')
            except UnicodeEncodeError:
                t = t.encode('latin-1', 'replace').decode('latin-1')
            out.append(label); out.append('"' + esc(t) + '"'); out.append('END'); nes += 1
        else:
            out.append(label); out.extend(body); out.append('END'); nen += 1; en_left.append(label)
    open(outf, 'wb').write(('\r\n'.join(out) + '\r\n').encode('latin-1', 'replace'))
    print(f'{nes} textos en espanol, {nen} quedan como en el 2.22 (nuevos)')
    if rep:
        open(rep, 'w', encoding='utf-8').write('\n'.join(en_left))


main()
