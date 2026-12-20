#!/usr/bin/env python3
"""Espanol de Age of the Ring, paso 1: arma la lista de frases y las traduce con un modelo local (llama-server).
  aotr_traducir.py lista     -> cuenta
  aotr_traducir.py traducir URL  (se puede cortar y seguir: guarda en CACHE)
  aotr_traducir.py revisar URL   -> despues de traducir: rehace lo que quedo en ingles y pasa a ustedes lo de Espana (NEUTRO)
  aotr_traducir.py tabla     -> Textos.tsv para el launcher (ingles<TAB>espanol)
Las frases van por renglon (\\n) y sin la tecla rapida "(&X)", que siempre es la del mod."""
import sys, re, glob, json, os, collections, threading, subprocess
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, '/mnt/f/gow2port/herramientas/bfme')
from aotr_textos import A, base, leer_str
T = '/mnt/f/gow2port/bfme_trabajo/traductor/'
CACHE = T + 'cache.jsonl'
SALIDA = '/mnt/f/gow2port/bfme_paquetes/AotR/Textos en espanol/_coleccion_textos.tsv'

def tecla(x):
    m = re.search(r'\s*\(\s*&(\w)\s*\)', x)
    if m: return (x[:m.start()] + x[m.end():]), m.group(1)
    m = re.search(r'&(\w)', x)
    if m: return x[:m.start()] + x[m.start() + 1:], m.group(1)
    return x, None
def junta(s): return re.sub(r'\s+', ' ', s).strip()
def clave(x): return '\\n'.join(junta(p) for p in x.split('\\n')).strip()
def hay(s): return bool(re.search(r'[A-Za-z]{2}', s))
def archivos():
    """los originales en ingles: con los textos ya puestos, el launcher los guarda en _coleccion_ingles"""
    if os.path.isdir(A + '/_coleccion_ingles'): return sorted(p for p in glob.glob(A + '/_coleccion_ingles/**/*', recursive=True) if p.lower().endswith('.str'))
    return [A + '/aotr/data/lotr.str'] + sorted(p for p in glob.glob(A + '/aotr/maps/**/*', recursive=True) if p.lower().endswith('map.str'))
def enteros():
    """textos completos que ya estan en espanol en los juegos"""
    en, es = base(); o = {}
    for k, x in en.items():
        if k in es and hay(x) and es[k].strip() and '"' not in es[k]:
            e = clave(tecla(es[k])[0])
            try: e.encode('cp1252')
            except UnicodeError: continue
            if ingles(e) or (e == clave(tecla(x)[0]) and e.count(' ') > 2): continue  # EA los dejo en ingles
            o.setdefault(clave(tecla(x)[0]), e)
    return o
def frases(ent):
    F = collections.OrderedDict()
    for f in archivos():
        for e, x, _ in leer_str(open(f, 'rb').read())[1]:
            if not x or not hay(x) or e.split(':')[0].upper() in ('LETTER', 'NUMBER'): continue
            c = clave(tecla(x)[0])
            if c in ent: continue
            for s in c.split('\\n'):
                if hay(s) and s not in ent: F.setdefault(s, e)
    return F
def cache():
    o = {}
    if os.path.exists(CACHE):
        for l in open(CACHE, encoding='utf-8'):
            try: a, b = json.loads(l); o[a] = orto(b)
            except ValueError: pass
    return o

SIS = """Eres el traductor oficial al español latinoamericano neutro de un juego de El Señor de los Anillos (La Batalla por la Tierra Media, mod Age of the Ring). Traduces del inglés textos cortos de la interfaz, descripciones de habilidades y diálogos.
Reglas:
- Devuelve exactamente un renglón por cada renglón recibido, con el mismo número: "1| traducción". Nada más.
- Usa la terminología de las traducciones oficiales de Tolkien (Rivendel, la Comarca, Bolsón, Rey Brujo, montaraces, Bosque Negro, Abismo de Helm, Colinas de Hierro, Puertos Grises, Thorin Escudo de Roble).
- Los nombres en élfico, khuzdul, lengua negra u otras lenguas inventadas quedan iguales, con sus acentos.
- Conserva todos los números, signos (+, -, %), y marcas como %d, %s, %ls y %%.
- Diálogos: tono épico. Para una persona, "tú"; para varias, SIEMPRE "ustedes" ("destruyan", "defiendan", "su"). Nunca "vosotros", "os", "vuestro", "destruid" ni "defended". Objetivos de misión: "Destruyan...", "Capturen...". Interfaz: breve. "Build X" = "Construir X"; "Recruit X" = "Reclutar X"; "Research X" = "Investigar X"; "battalion" = "batallón"; "armour" = "armadura"; "Left click" = "Haz clic izquierdo"; "Requires Level 4" = "Requiere nivel 4"; "Passive ability" = "Habilidad pasiva"; "Power Points" = "puntos de poder".
- No uses comillas dobles ni agregues explicaciones."""

FIJOS = dict(l.split('=') for l in """Prancing Pony=Poney Pisador
Fords of Bruinen=Vado del Bruinen
Ford of Bruinen=Vado del Bruinen
Fords of Isen=Vados del Isen
Ironfoot=Pie de Hierro
Oakenshield=Escudo de Roble
Baggins=Bolsón
Sackville-Baggins=Sacovilla-Bolsón
Brandybuck=Brandigamo
Gamgee=Gamyi
Took=Tuk
Bag End=Bolsón Cerrado
Hobbiton=Hobbiton
Bywater=Delagua
Buckland=Los Gamos
Weathertop=la Cima de los Vientos
Weather Hills=Colinas de los Vientos
Barrow-downs=Quebradas de los Túmulos
Barrow-wight=Tumulario
Barrow-wights=Tumularios
Wight=Tumulario
Wights=Tumularios
Old Forest=Bosque Viejo
Mirkwood=Bosque Negro
Woodland Realm=Reino del Bosque
Misty Mountains=Montañas Nubladas
Iron Hills=Colinas de Hierro
Lonely Mountain=Montaña Solitaria
Blue Mountains=Montañas Azules
Grey Havens=Puertos Grises
Lake-town=Ciudad del Lago
Dale=Valle
Dead Marshes=Ciénagas de los Muertos
Black Gate=Puerta Negra
Mount Doom=Monte del Destino
Helm's Deep=Abismo de Helm
Deeping Wall=Muro del Bajo
Hornburg=Cuernavilla
Westfold=Folde Oeste
Eastfold=Folde Este
Golden Hall=Castillo de Oro
Dunland=Tierras Brunas
Dunlending=Dunlendino
Easterling=Oriental
Easterlings=Orientales
Corsair=Corsario
Corsairs=Corsarios
Ringwraith=Espectro del Anillo
Ringwraiths=Espectros del Anillo
Fell Beast=Bestia Alada
Mouth of Sauron=Boca de Sauron
Dwimmerlaik=Dwimmerlaik
Wormtongue=Lengua de Serpiente
Treebeard=Bárbol
Shadowfax=Sombragris
Shelob=Ella-Laraña
Radagast the Brown=Radagast el Pardo
White Council=Concilio Blanco
Rangers of the North=Montaraces del Norte
Dead Men of Dunharrow=Muertos del Sagrario
Dunharrow=el Sagrario
Pelennor Fields=Campos del Pelennor
Dol Guldur=Dol Guldur
Horse-lord=Señor de los Caballos
Horse-lords=Señores de los Caballos
Riders of Rohan=Jinetes de Rohan
Oath of Eorl=Juramento de Eorl
Beornings=Beórnidas
Beorning=Beórnida
Grimbeorn=Grimbeorn
Bard=Bardo
Forged Blades=Hojas forjadas
Heavy Armour=Armadura pesada
Banner Carrier=Portaestandarte
Stone-troll=Trol de piedra
Horde=Horda
Giant=Gigante
Giants=Gigantes
Ranger=Montaraz
Rangers=Montaraces
Gold=Oro
King=Rey
Power=Poder
Fence=Cerca
Arms=Armas
Time=Tiempo
Armory=Armería
Movie=Película
Voice=Voz
Mill=Molino
Dock=Muelle""".splitlines())
def glosario(ent):
    g = {}
    for a, b in ent.items():
        if '\\n' in a or not 4 <= len(a) <= 32 or len(b) > 45 or not a[0].isupper() or a.count(' ') > 3 or a.isupper(): continue
        if ' ' not in a and not a[0].isupper(): continue
        if re.search(r'[.!?:%]', a) or (b.isupper() and len(b) > 3): continue
        g[a] = b
    g.update(FIJOS)
    return g
NEUTRO = T + 'neutro.jsonl'   # [espanol de Espana, espanol neutro]
def ingles(b): return len(re.findall(r"\b(the|and|of|to|is|are|was|were|have|been|with|for|you|your|this|that|we|they|must|need|will|from|their)\b", b.lower().replace('age of the ring', ''))) >= 2
NO_IMP = set('''tharbad nomad undead calad cloudyhead unid kindred hafað forth red pared sed césped huésped merced ardid ered khazad harad gundabad gundadbad galad halbarad barad dagorlad kheled ted éored theodred théodred
road id rad voluntad lealtad dificultad amistad libertad mitad deslealtad mid david madrid edad verdad piedad ciudad unidad maldad heredad
need speed united had did dead head lead aid raid read'''.split())
def espana(b):
    for w in re.findall(r"[^\W\d_]+", b.lower().replace('\\n', ' ')):
        if w in NO_IMP: continue
        if re.match(r'(re)?co(g|j)(er|e|en|es|ed|ido|idos|ida|idas|iendo|erl[oae]s?|a|an|as|o|í|ió|ieron|eremos|eré)$|ordenador(es)?$', w) and not w.startswith('reco') and w not in ('cojo', 'coja', 'cojas'): return True
        if w in ('os', 'sois', 'vais', 'dais', 'oís', 'uníos', 'reuníos') or re.match(r'(vosotr|vuestr)[oa]s?$', w) or re.search(r'[áé]is$', w): return True
        if re.search(r'(ad|ed|[ií]d)(me|nos|l[oae]s?|se)$', w) and not re.search(r'(dad|tad)es$', w): return True
        if re.search(r'(levanta|prepara|aparta|marcha|aleja|infiltra|fortalece|mantene|detene|uni|rendi|retira|acerca|queda|defende)os$', w): return True
        if re.search(r'(ed|id)$', w) or (re.search(r'ad$', w) and (not re.search(r'[iue]dad$|[^aeiou]dad$', w) or w in ('guardad', 'recordad', 'mandad', 'ayudad', 'cuidad', 'olvidad'))): return True
    return False
SIS_N = '''Corriges textos de un juego de El Señor de los Anillos: los pasas de español de España a español latinoamericano neutro.
- Cambia solo lo que haga falta: "vosotros" pasa a "ustedes", "os" a "los/les/se", "vuestro" a "su", "destruid" a "destruyan", "habéis" a "han", "preparaos" a "prepárense". "coger" pasa a "tomar" o "agarrar" y "ordenador" a "computadora". "venid" pasa a "vengan", "huid" a "huyan", "matad" a "maten", "matadlo" a "mátenlo", "morid" a "mueran", "dejadme" a "déjenme". Si se le habla a una sola persona, usa "tú" ("sois" pasa a "eres", "usted debe" a "debes", "hacia usted" a "hacia ti", "venid" a "ven"; nunca "él"). Nunca uses "vos" ni "usted".
- Deja igual todo lo demás: nombres, números, signos, marcas %d y %s.
- Devuelve exactamente un renglón por cada renglón recibido, con el mismo número: "1| texto". Nada más.'''
def vale(a, b):
    if not b or '"' in b or '|' in b or '\\' in b or ingles(b): return False
    try: b.encode('cp1252')
    except UnicodeError: return False
    n = lambda s: sorted(re.findall(r'\d+', s))
    m = lambda s: re.findall(r'%(?:\d+\$)?l?[ds](?![a-z])|%%', s)
    return n(a) == n(b) and m(a) == m(b) and len(b) < len(a) * 2.2 + 25

def pedir(url, lote, g, temp, sis=SIS):
    txt = '\n'.join(lote)
    usa = [k for k in sorted(g, key=len, reverse=True) if k in txt and re.search(r'(?<!\w)' + re.escape(k) + r'(?!\w)', txt)][:40]
    u = ('Glosario del juego (úsalo cuando corresponda):\n' + '\n'.join('%s = %s' % (k, g[k]) for k in usa) + '\n\n' if usa else '')
    u += ('Traduce:\n' if sis is SIS else 'Corrige:\n') + '\n'.join('%d| %s' % (i + 1, s) for i, s in enumerate(lote))
    d = json.dumps({'messages': [{'role': 'system', 'content': sis}, {'role': 'user', 'content': u}], 'temperature': temp,
                    'max_tokens': 200 + len(txt), 'cache_prompt': True}).encode()
    # curl.exe de Windows: desde WSL no se llega al 127.0.0.1 de Windows
    r = json.loads(subprocess.run(['/mnt/c/Windows/System32/curl.exe', '-s', '-m', '300', '-H', 'Content-Type: application/json', '--data-binary', '@-', url + '/v1/chat/completions'], input=d, stdout=subprocess.PIPE).stdout)
    o = {}
    for l in r['choices'][0]['message']['content'].splitlines():
        m = re.match(r'\s*(\d+)\s*\|\s*(.*?)\s*$', l)
        if m: o[int(m.group(1))] = junta(m.group(2)).replace('…', '...').replace('“', "'").replace('”', "'").replace('"', "'")
    return o

def traducir(url, tope=None):
    ent = enteros(); g = glosario(ent); F = frases(ent); ya = cache()
    falta = [s for s in F if s not in ya][:tope]
    print('frases', len(F), 'faltan', len(falta), 'glosario', len(g), flush=True)
    lk = threading.Lock(); f = open(CACHE, 'a', encoding='utf-8'); cont = [0, 0]
    def uno(lote):
        mal = lote
        for tam, temp in ((len(lote), 0.1), (4, 0.3), (1, 0.5), (1, 0.8)):
            sig = []
            for i in range(0, len(mal), tam):
                l = mal[i:i + tam]
                try: o = pedir(url, l, g, temp)
                except Exception as e: print('error', e, flush=True); o = {}
                ok = [(s, o.get(j + 1)) for j, s in enumerate(l)] if len(o) == len(l) else []
                bien = {s: t for s, t in ok if vale(s, t)}
                with lk:
                    for s, t in bien.items(): f.write(json.dumps([s, t], ensure_ascii=False) + '\n')
                    f.flush(); cont[0] += len(bien)
                sig += [s for s in l if s not in bien]
            mal = sig
            if not mal: break
        with lk:
            cont[1] += len(mal)
            print(cont[0], 'hechas', cont[1], 'sin poder', mal[:3] if mal else '', flush=True)
    lotes = [falta[i:i + 16] for i in range(0, len(falta), 16)]
    with ThreadPoolExecutor(4) as ex: list(ex.map(uno, lotes))
    print('FIN', cont, flush=True)

# errores de conjugacion del modelo
ORTO = dict(p.split('=') for p in """agrápenlos=agárrenlos agráphenlos=agárrenlos aplastenlos=aplástenlos aplasténlos=aplástenlos aplístenlos=aplástenlos apúnten=apunten
arranchen=arranquen arrasenlos=arrásenlos asédien=asedien avanzen=avancen ayúdenos=ayúdennos cabalgaren=cabalguen cabalgue=cabalguen cacéntenlos=cácenlos carguenlo=cárguenlo cazen=cacen
construyanos=constrúyannos conviertanlos=conviértanlos cubranlos=cúbranlos defiánsense=defiéndanse dejenles=déjenles derribenlos=derríbenlos derribénlo=derríbenlo despátchenlos=despáchenlos
destruyanlas=destrúyanlas destruyanlo=destrúyanlo destruyanlos=destrúyanlos destruyanme=destrúyanme destruyllos=destrúyanlos destrúyan=destruyan dispáren=disparen diuque=dique déjen=dejen
déjenos=déjennos eliminenlos=elimínenlos embosquenlo=embósquenlo embosquenlos=embósquenlos encontrénlos=encuéntrenlos expulsenlos=expúlsenlos expúlselos=expúlsenlos exterminenlos=extermínenlos
fortalezcanse=fortalézcanse haganla=háganla honrenme=hónrenme infiltrense=infíltrense levantense=levántense liberenme=libérenme masacréntenlos=masácrenlos matenle=mátenlo matenlo=mátenlo
matenlos=mátenlos maténlo=mátenlo máténlo=mátenlo máténlos=mátenlos mátelos=mátenlos mátanlo=mátenlo movedos=muévanse muestrenles=muéstrenles márquense=márchense múvanse=muévanse ordenenles=ordénenles
pasenlos=pásenles prendédles=préndanles prepáren=preparen protéjan=protejan quémandolo=quémenlo quémendlo=quémenlo quémendoslos=quémenlos quémenselos=quémenlos recházenlos=rechácenlos
replíguense=replieguense rescátelos=rescátenlos rodeenlos=rodéenlos sacuen=saquen salvenlos=sálvenlos siganme=síganme solten=suelten sígalos=síganlos sígamen=síganme sígans=síganme
traiganlas=tráiganlas traiganme=tráiganme usenlos=úsenlos
aferrense=aférrense ahúntenlos=ahuyéntenlos alcanzenlo=alcáncenlo aplastenlas=aplástenlas apoderense=apodérense cacéntenlo=cácenlo captenlo=captúrenlo cáptenlo=captúrenlo construyanlas=constrúyanlas cortenlos=córtenlos defiendanlos=defiéndanlos derribenla=derríbenla derribenlas=derríbenlas deríbenla=derríbenla deríbenlos=derríbenlos desbandenlos=desbándenlos desgarrenlos=desgárrenlos despláguense=despliéguense desplícense=desplácense despojenles=despójenlos destruyanla=destrúyanla empujenlos=empújenlos expúlzanlos=expúlsenlos exterminenlo=extermínenlo identúense=identifíquense lancenlo=láncenlo mantenganme=manténganme muevanse=muévanse mátnenlos=mátenlos mátrenlos=mátenlos preparense=prepárense protejanlos=protéjanlos quemenlo=quémenlo reclutenme=reclútenme registrenlos=regístrenlos repátenlos=rechácenlos retíranlas=retírenlas """.replace('replieguense', 'repliéguense').split())
def orto(s): return re.sub(r'[^\W\d_]+', lambda m: m[0] if m[0].lower() not in ORTO else ORTO[m[0].lower()].upper() if m[0].isupper() else ORTO[m[0].lower()].capitalize() if m[0][0].isupper() else ORTO[m[0].lower()], s)
def lexico(s):
    """palabras de Espana que no son verbos: se aplica al texto final"""
    for x, y in (('coste', 'costo'), ('costes', 'costos'), ('ratón', 'mouse'), ('vídeo', 'video'), ('vídeos', 'videos')):
        s = re.sub(r'(?<![^\W_])' + x + r'(?![^\W_])', lambda m: y.upper() if m[0].isupper() else y.capitalize() if m[0][0].isupper() else y, s, flags=re.I)
    return s
def neutros():
    o = {}
    if os.path.exists(NEUTRO):
        for l in open(NEUTRO, encoding='utf-8'): a, b = json.loads(l); o[a] = orto(b)
    return o
def usados(): return set(clave(tecla(x)[0]) for f in archivos() for _, x, _ in leer_str(open(f, 'rb').read())[1] if x)
def oficiales(ent): us = usados(); us |= set(s for x in us for s in x.split('\\n')); return {k: v for k, v in ent.items() if k in us}
def revisar(url):
    c = cache(); malas = [k for k, v in c.items() if ingles(v)]
    print('en ingles', len(malas), flush=True)
    if malas:
        with open(CACHE, 'w', encoding='utf-8') as f:
            for k, v in c.items():
                if not ingles(v): f.write(json.dumps([k, v], ensure_ascii=False) + '\n')
    traducir(url)
    ya = neutros(); ent = enteros()
    S = sorted(set(p for v in list(cache().values()) + list(oficiales(ent).values()) for p in v.split('\\n') if p not in ya and espana(p)))
    print('de Espana', len(S), flush=True); lk = threading.Lock(); f = open(NEUTRO, 'a', encoding='utf-8'); mal = []
    def uno(l):
        for tam, temp in ((8, 0.1), (1, 0.2), (1, 0.6)):
            sig = []
            for i in range(0, len(l), tam):
                q = l[i:i + tam]
                try: o = pedir(url, q, {}, temp, SIS_N)
                except Exception: o = {}
                for j, s in enumerate(q):
                    b = o.get(j + 1) if len(o) == len(q) else None
                    if b and vale(s, b) and not espana(b) and 0.6 < len(b) / len(s) < 1.6:
                        with lk: f.write(json.dumps([s, b], ensure_ascii=False) + '\n'); f.flush()
                    else: sig.append(s)
            l = sig
        mal.extend(l)
    with ThreadPoolExecutor(4) as ex: list(ex.map(uno, [S[i:i + 8] for i in range(0, len(S), 8)]))
    print('FIN revisar; sin poder', len(mal)); print('\n'.join(mal))

if __name__ == '__main__':
    q = sys.argv[1]
    if q == 'lista':
        ent = enteros(); F = frases(ent); print(len(ent), 'enteros;', len(F), 'frases', sum(map(len, F)), 'letras;', len(cache()), 'hechas; glosario', len(glosario(ent)))
    elif q == 'traducir': traducir(sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else None)
    elif q == 'revisar': revisar(sys.argv[2])
    elif q == 'tabla':
        ent = enteros(); c = cache(); F = frases(ent)
        usados = set(clave(tecla(x)[0]) for f in archivos() for _, x, _ in leer_str(open(f, 'rb').read())[1] if x)
        o = {k: v for k, v in c.items() if k in F}; o.update((k, v) for k, v in ent.items()); nn = neutros()
        o = {k: '\\n'.join(nn.get(p, p) for p in v.split('\\n')) for k, v in o.items()}
        os.makedirs(os.path.dirname(SALIDA), exist_ok=True)
        with open(SALIDA, 'w', encoding='utf-8', newline='\n') as f:
            for k, v in sorted(o.items()): f.write(k.replace('\t', ' ') + '\t' + lexico(v).replace('\t', ' ') + '\n')
        print(len(o), 'renglones; sin traducir', sum(1 for s in F if s not in c))