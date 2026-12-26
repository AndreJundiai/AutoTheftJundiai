#!/usr/bin/env python3
"""Monta as receitas das cidades de viagem (cpp/data/cidades/<id>.json) a partir de tabela.py e de dados abertos.

Uso: python3 tools/cidades/gerar.py cpp/data/cidades [id ...]      (sem id: todas; quatro por vez)
Precisa de: pip install numpy scipy shapely requests pillow pmtiles mapbox-vector-tile

De onde vem cada coisa:
  - água, parques, nomes de bairros e aeroportos: Overture Maps / OpenStreetMap (ODbL), os mesmos já creditados no jogo;
  - morros: AWS Terrain Tiles;
  - avenidas: calculadas aqui (caminho mais barato entre bairros vizinhos, com ponte curta onde há água); os nomes são os da tabela;
  - lojas, hotéis e hospitais: nomes inventados (tabela.GRUPOS).
A escala é uma só por cidade: o aeroporto fica na direção e na proporção reais.
"""
import collections, concurrent.futures as cf, gzip, io, json, math, sys, unicodedata, zlib
from pathlib import Path
import mapbox_vector_tile as mvt, numpy as np, requests
from PIL import Image
from pmtiles.reader import Reader
from scipy.sparse import csr_matrix
from scipy.sparse.csgraph import dijkstra
from shapely import make_valid, prepare, contains_xy, distance, points
from shapely.geometry import LineString, MultiPolygon, Point, Polygon, box, shape
from shapely.ops import split, unary_union
from tabela import CIDADES, ESTILOS, FORMAS, GRUPOS

VERSAO = "2026-11-18.0"
OVERTURE = f"https://overturemaps-extras-us-west-2.s3.amazonaws.com/tiles/{VERSAO}/%s.pmtiles"
RELEVO = "https://s3.amazonaws.com/elevation-tiles-prod/terrarium/%d/%d/%d.png"
LONGE = 3700.0      # m do jogo: o aeroporto não passa disto do centro
PASSO = 40.0        # m da grade onde as avenidas são traçadas
sessao = requests.Session()


def leitor(tema):
    url = OVERTURE % tema
    def pega(o, l):
        r = sessao.get(url, headers={"Range": f"bytes={o}-{o + l - 1}"}, timeout=40); r.raise_for_status(); return r.content
    return Reader(pega)


class Lugar:
    """Conversão entre lat/lon e metros do jogo (x = leste, z = sul), em volta do centro da cidade."""
    def __init__(s, lat, lon, escala): s.la, s.lo, s.k = lat, lon, escala; s.kx = 111320 * math.cos(math.radians(lat)) * escala; s.kz = 110570 * escala
    def xz(s, lat, lon): return (lon - s.lo) * s.kx, -(lat - s.la) * s.kz
    def ll(s, x, z): return s.la - z / s.kz, s.lo + x / s.kx
    def ladrilhos(s, z, x0, z0, x1, z1):
        n = 1 << z; a, b = s.ll(x0, z1), s.ll(x1, z0)
        X = lambda lo: int((lo + 180) / 360 * n); Y = lambda la: int((1 - math.asinh(math.tan(math.radians(la))) / math.pi) / 2 * n)
        return [(tx, ty) for tx in range(X(a[1]), X(b[1]) + 1) for ty in range(Y(b[0]), Y(a[0]) + 1)]
    def do_ladrilho(s, z, tx, ty, ext):
        n = 1 << z
        def f(p):
            lo = (tx + p[0] / ext) / n * 360 - 180; la = math.degrees(math.atan(math.sinh(math.pi * (1 - 2 * (ty + p[1] / ext) / n)))); return s.xz(la, lo)
        return f


def feicoes(rd, camadas, z, L, caixa):
    """(camada, propriedades, geometria já em metros do jogo) dos ladrilhos que tocam a caixa."""
    for tx, ty in L.ladrilhos(z, *caixa):
        d = rd.get(z, tx, ty)
        if not d: continue
        if d[:2] == b"\x1f\x8b": d = gzip.decompress(d)
        for nome, cam in mvt.decode(d, default_options={"y_coord_down": True}).items():
            if nome not in camadas: continue
            f = L.do_ladrilho(z, tx, ty, cam["extent"])
            def conv(c): return f(c) if isinstance(c[0], (int, float)) else [conv(q) for q in c]
            for q in cam["features"]:
                g = q["geometry"]
                yield nome, q["properties"], dict(type=g["type"], coordinates=conv(g["coordinates"]))


def latino(s):
    """Só o que a fonte do jogo sabe desenhar (Latin-1); sem isso, None."""
    s = "".join(c if ord(c) < 256 else "".join(k for k in unicodedata.normalize("NFD", c) if ord(k) < 128) or "?" for c in (s or "").replace("’", "'").replace("–", "-"))
    return None if not s or "?" in s or len(s) > 34 else s


def nome_de(p):
    n = json.loads(p.get("names") or "{}"); c = n.get("common") or {}
    for s in (c.get("pt"), p.get("@name"), c.get("en"), c.get("fr")):
        if latino(s): s = latino(s); return s.title() if s.isupper() and len(s) > 4 else s


def chave(s): return "".join(c for c in unicodedata.normalize("NFD", s.lower()) if c.isalnum())
def poligonos(g): return [q for q in getattr(g, "geoms", [g]) if isinstance(q, Polygon) and not q.is_empty] if not g.is_empty else []


def sem_buracos(p):
    """Uma ilha vira corte: o polígono é partido por retas até não ter buraco (o jogo só conhece contorno externo)."""
    fila, pronto = [p], []
    while fila:
        q = fila.pop()
        if not q.interiors: pronto.append(q); continue
        c = Polygon(q.interiors[0]).representative_point(); x0, z0, x1, z1 = q.bounds
        fila += poligonos(split(q, LineString([(c.x, z0 - 9), (c.x, z1 + 9)])))
    return pronto


def anel(p): return [[round(x), round(z)] for x, z in list(p.exterior.coords)[:-1]]


def buscar_agua(base, L, caixa, terra, cidade):
    ps = []
    for _, p, g in feicoes(base, {"water"}, 10, L, caixa):
        if g["type"] not in ("Polygon", "MultiPolygon") or p.get("class") in ("swimming_pool", "pond", "basin", "wastewater", "fountain"): continue
        s = make_valid(make_valid(shape(g)).simplify(4))
        if s.area > 2500 and s.buffer(-3, quad_segs=1).area > 600: ps.append(s)  # vala de poucos metros não conta
    a = unary_union(ps).intersection(box(*caixa)).buffer(5, quad_segs=2) if ps else Polygon()
    a = a.difference(terra)
    perto = box(*cidade)
    for tol in (9, 13, 18, 26, 36, 50, 65):
        fino = min(14, tol * 0.45); b = make_valid(a.buffer(-fino, quad_segs=1).buffer(fino, quad_segs=1).simplify(tol)); saida = []  # canal estreito demais some
        for q in poligonos(b):
            if q.area < 1000 * tol or (q.area < 90000 and not q.intersects(perto)): continue
            saida += sem_buracos(Polygon(q.exterior, [h for h in q.interiors if Polygon(h).area > 1600 * tol and Polygon(h).intersects(perto)]))
        saida = [q for q in saida if q.area > 400]
        if sum(len(q.exterior.coords) for q in saida) < 230: break
    return saida


def buscar_relevo(L, caixa, agua):
    z = 11; n = 1 << z; cache = {}
    def alt(la, lo):
        X = (lo + 180) / 360 * n; Y = (1 - math.asinh(math.tan(math.radians(la))) / math.pi) / 2 * n; k = (int(X), int(Y))
        if k not in cache: r = sessao.get(RELEVO % (z, *k), timeout=40); r.raise_for_status(); cache[k] = np.asarray(Image.open(io.BytesIO(r.content)).convert("RGB"), dtype=float)
        p = cache[k][int((Y % 1) * 256), int((X % 1) * 256)]; return p[0] * 256 + p[1] + p[2] / 256 - 32768
    xs, zs = np.arange(caixa[0], caixa[2], 150.0), np.arange(caixa[1], caixa[3], 150.0); H = np.array([[alt(*L.ll(x, q)) for x in xs] for q in zs])
    X, Z = np.meshgrid(xs, zs)
    seco = ~contains_xy(agua, X, Z) if not agua.is_empty else np.ones_like(H, bool)
    H = np.clip((H - np.percentile(H[seco], 12)) * 0.22, 0, 42) * seco; morros = []
    for _ in range(9):
        i = np.unravel_index(np.argmax(H), H.shape); a = H[i]
        if a < 6: break
        morros.append(dict(x=round(X[i]), z=round(Z[i]), alt=round(float(a)), raio=460)); H = H - a * np.exp(-1.4 * ((X - X[i]) ** 2 + (Z - Z[i]) ** 2) / 460 ** 2)
    return morros


def aerodromo(L, base, A):
    """Pista (comprimento e rumo reais, na escala), pátio e terminal: o terminal fica na posição real, virado para a cidade."""
    nome, cod, mun, reg, la, lo = A; x, z = L.xz(la, lo); achou = False; pistas = []
    r = 4200 * L.k
    for _, p, g in feicoes(base, {"infrastructure"}, 13, L, (x - r, z - r, x + r, z + r)):
        c = p.get("class") or ""
        if "airport" in c: achou = True
        if c == "runway" and g["type"] == "LineString": achou = True; a, b = g["coordinates"][0], g["coordinates"][-1]; pistas.append((math.dist(a, b), math.atan2(b[1] - a[1], b[0] - a[0])))
    comp, rumo = max(pistas, default=(0, 0.0)); d = math.hypot(x, z)
    ux, uz = math.cos(rumo), math.sin(rumo)
    if ux * (z) - uz * x > 0: ux, uz = -ux, -uz              # v = (-uz, ux) aponta para o centro
    vx, vz = -uz, ux
    comp = min(1300.0, max(620.0, max(comp, 2400 * L.k)))
    P = lambda u, v: [round(x + ux * u + vx * (v - 222)), round(z + uz * u + vz * (v - 222))]
    m = comp / 2; larg = 150 if comp < 900 else 200
    ficha = dict(nome=nome, codigo=cod, municipio=mun, regiao=reg, tipo="comercial", porte="grande", direcao=round(math.degrees(math.atan2(x, -z)) % 360), distanciaKm=round(d / L.k / 1000, 1), acessos=[], confirmado=achou)
    ficha["terminal"] = dict(x=round(x), z=round(z), larg=larg, prof=46, alt=15, giro=round(math.degrees(math.atan2(uz, ux)), 1))
    completa = dict(ficha, pista=[P(-m, 0), P(m, 0)], taxi=[P(-m + 40, 82), P(m - 40, 82)], patio=[P(-larg, 108), P(larg, 108), P(larg, 190), P(-larg, 190)], area=[P(-m - 60, -52), P(m + 60, -52), P(m + 60, 196), P(-m - 60, 196)])
    return ficha, completa, [P(-larg - 60, 290), P(larg + 60, 290)], Polygon([P(-larg / 2 - 14, 190), P(larg / 2 + 14, 190), P(larg / 2 + 14, 258), P(-larg / 2 - 14, 258)])


def malha(caixa, agua, parques, proibido, pares):
    """Avenidas: cada par de pontos ligado pelo caminho mais barato de uma grade. Caminhos já abertos custam menos, então as avenidas se juntam."""
    x0, z0, x1, z1 = caixa; nx, nz = int((x1 - x0) / PASSO) + 1, int((z1 - z0) / PASSO) + 1; X, Z = np.meshgrid(x0 + np.arange(nx) * PASSO, z0 + np.arange(nz) * PASSO); pts = points(X, Z)
    custo = np.ones((nz, nx)); dist = distance(agua, pts) if not agua.is_empty else np.full((nz, nx), 9e9)
    custo[(dist > 30) & (dist < 80)] = 0.8; custo[dist < 26] = 3; custo[dist == 0] = 7
    if not parques.is_empty: custo[contains_xy(parques, X, Z)] = 3
    bloq = contains_xy(proibido, X, Z); I = np.arange(nx * nz).reshape(nz, nx); de, para, comp = [], [], []
    for dx, dz in ((1, 0), (0, 1), (1, 1), (1, -1), (2, 1), (1, 2), (2, -1), (1, -2)):
        a = I[max(0, -dz):nz - max(0, dz), :nx - dx]; b = I[max(0, dz):nz + min(0, dz), dx:]
        ok = ~(bloq.ravel()[a] | bloq.ravel()[b]); de.append(a[ok]); para.append(b[ok]); comp.append(np.full(ok.sum(), math.hypot(dx, dz) * PASSO))
    de, para, comp = map(np.concatenate, (de, para, comp)); w = comp * (custo.ravel()[de] + custo.ravel()[para]) / 2; onde = {(int(a), int(b)): i for i, (a, b) in enumerate(zip(de, para))}
    livre = np.flatnonzero(~bloq.ravel()); LX, LZ = X.ravel(), Z.ravel()
    no = lambda p: int(livre[np.argmin((LX[livre] - p[0]) ** 2 + (LZ[livre] - p[1]) ** 2)])
    adj, dono = collections.defaultdict(set), {}
    for via, (a, b) in enumerate(pares):
        a, b = no(a), no(b); G = csr_matrix((np.r_[w, w], (np.r_[de, para], np.r_[para, de])), shape=(nx * nz,) * 2); _, ant = dijkstra(G, indices=a, return_predecessors=True); q = b
        while q != a and ant[q] >= 0:
            k = int(ant[q]); e = (min(q, k), max(q, k)); adj[q].add(k); adj[k].add(q); dono.setdefault(e, via); i = onde.get(e, onde.get((e[1], e[0]))); w[i] = min(w[i], comp[i] * 0.5 * min(1, custo.ravel()[q])); q = k
    # cadeias entre cruzamentos, simplificadas
    saida, visto = [], set(); fixos = {no(p) for par in pares for p in par}
    for n in sorted(adj):
        if len(adj[n]) == 2 and n not in fixos: continue
        for v in sorted(adj[n]):
            if (n, v) in visto: continue
            cad = [n, v]; visto |= {(n, v), (v, n)}
            while len(adj[cad[-1]]) == 2 and cad[-1] not in fixos: prox = next(iter(adj[cad[-1]] - {cad[-2]})); visto |= {(cad[-1], prox), (prox, cad[-1])}; cad.append(prox)
            c = collections.Counter(dono[(min(a, b), max(a, b))] for a, b in zip(cad, cad[1:])).most_common(1)[0][0]
            l = LineString([(LX[i], LZ[i]) for i in cad]).simplify(16); saida.append((c, [[round(a), round(b)] for a, b in l.coords]))
    return saida


def tipo_bairro(t):
    base = t.rstrip("0123456789-"); f = t[len(base):]
    return base, [int(v) for v in f.split("-")] if f else {"torre": [10, 24], "predio": [4, 9], "sobrado": [1, 3], "misto": [1, 5], "casa": [1, 2], "galpao": [1, 2]}[base]


def montar(c):
    g = dict(GRUPOS[c["grupo"]]); b = g
    while "base" in b: b = GRUPOS[b["base"]]; g = {**b, **g, "lojas": {**b["lojas"], **g["lojas"]}}
    la, lo = c["centro"]; A = c["aeros"][0]; real = math.hypot((A[5] - lo) * 111.32 * math.cos(math.radians(la)), (A[4] - la) * 110.57); escala = round(min(0.4, LONGE / 1000 / real), 3)
    L = Lugar(la, lo, escala); base, div = leitor("base"), leitor("divisions"); semente = zlib.crc32(c["id"].encode()) % 900000 + 1000; rng = np.random.default_rng(semente); avisos = []
    ficha, aero, acesso, saguao = aerodromo(L, base, A); T = np.array([aero["terminal"]["x"], aero["terminal"]["z"]], float)
    bp = [L.xz(float(t.split("|")[1]), float(t.split("|")[2])) for t in c["bairros"]]; bp = [p for p in bp if math.hypot(*p) < 3900]
    cx = [min([-1900, T[0] - 900] + [p[0] for p in bp]), min([-1900, T[1] - 900] + [p[1] for p in bp]), max([1900, T[0] + 900] + [p[0] for p in bp]), max([1900, T[1] + 900] + [p[1] for p in bp])]; m = ((cx[0] + cx[2]) / 2, (cx[1] + cx[3]) / 2)
    caixa = (cx[0] - 500, cx[1] - 500, cx[2] + 500, cx[3] + 500); mar = (m[0] - 4300, m[1] - 4300, m[0] + 4300, m[1] + 4300); campo = Polygon(aero["area"])
    # nomes e posições de bairros
    nomes = []
    for _, p, q in feicoes(div, {"division"}, 12, L, caixa):
        if q["type"] == "Point" and p.get("subtype") in ("neighborhood", "macrohood", "microhood", "locality", "borough") and nome_de(p): nomes.append((nome_de(p), q["coordinates"], p.get("subtype")))
    agua_l = buscar_agua(base, L, mar, unary_union([campo.buffer(45), saguao.buffer(70), LineString(acesso).buffer(35)]), caixa); agua = unary_union(agua_l) if agua_l else Polygon()
    bairros = []
    def cabe(x, z, d): return all(math.hypot(x - q["x"], z - q["z"]) >= d for q in bairros)
    for t in c["bairros"]:
        nome, y, x, tipo = t.split("|"); p = L.xz(float(y), float(x)); iguais = [q[1] for q in nomes if chave(q[0]) == chave(nome) and math.dist(q[1], p) < 2500 * escala]
        if iguais: p = min(iguais, key=lambda q: math.dist(q, p))
        if not (caixa[0] + 200 < p[0] < caixa[2] - 200 and caixa[1] + 200 < p[1] < caixa[3] - 200): avisos.append(f"{nome}: fora do mapa"); continue
        if not cabe(*p, 150): avisos.append(f"{nome}: colado em outro bairro"); continue
        tp, an = tipo_bairro(tipo); bairros.append(dict(nome=nome, x=p[0], z=p[1], tipo=tp, andares=an))
    # recheio: o que falta em volta do centro e no caminho do aeroporto, com o nome do bairro real mais perto
    eixo = LineString([(0, 0), tuple(T)]); usados = {chave(q["nome"]) for q in bairros}; cand = [(x + (400 if j % 2 else 0), z) for j, z in enumerate(np.arange(caixa[1], caixa[3], 690.0)) for x in np.arange(caixa[0], caixa[2], 800.0)]
    for x, z in sorted(cand, key=lambda q: math.hypot(*q)):
        P = Point(x, z)
        if not (math.hypot(x, z) < 1900 or eixo.distance(P) < 620) or not cabe(x, z, 520) or (not agua.is_empty and agua.distance(P) < 120) or campo.distance(P) < 160: continue
        perto = [q for q in sorted(nomes, key=lambda q: math.dist(q[1], (x, z))) if chave(q[0]) not in usados and math.dist(q[1], (x, z)) < 700]
        n = perto[0][0] if perto else "Zona " + ("Norte" if z < -abs(x) else "Sul" if z > abs(x) else "Leste" if x > 0 else "Oeste")
        usados.add(chave(n)); d = math.hypot(x, z); tp = "galpao" if math.dist((x, z), T) < 900 and rng.random() < 0.5 else "misto" if d < 1100 else ("sobrado", "misto", "casa")[int(rng.integers(3))]; bairros.append(dict(nome=n, x=x, z=z, tipo=tp, andares=tipo_bairro(tp)[1]))
    for q in bairros:
        viz = min((math.hypot(q["x"] - o["x"], q["z"] - o["z"]) for o in bairros if o is not q), default=700); ang = c.get("retangular"); perto = q["tipo"] in ("torre", "predio")
        q.update(x=round(q["x"]), z=round(q["z"]), raio=int(min(560, max(330, viz * 0.85))), angulo=int(ang if ang is not None else rng.integers(-32, 33)), quadra=[int(rng.integers(100, 135)), int(rng.integers(72, 94))], densidade={"casa": 0.86, "torre": 0.8, "galpao": 0.75}.get(q["tipo"], 0.95), comercio=round(1.0 if math.hypot(q["x"], q["z"]) < 420 else 0.7 if perto or q["tipo"] == "sobrado" else 0.1 if q["tipo"] == "galpao" else 0.4, 1))
    # pontos marcantes: na posição real; se caírem na água, na pista ou em cima de outro, vão para o chão livre mais perto
    marcos, ocupado = [], []
    ruim = unary_union([campo.buffer(30), saguao.buffer(60), LineString(acesso).buffer(30)])
    for nome, tipo, y, x, forma in c["marcos"]:
        partes = FORMAS[forma]; r = max(math.hypot(q.get("x", 0), q.get("z", 0)) + max(q.get("r", 0), math.hypot(q.get("l", 0), q.get("p", 0)) / 2, q.get("anel", [0])[0] * 1.2) for q in partes); p0 = L.xz(y, x)
        livre = lambda p: (agua.is_empty or agua.distance(Point(p)) > r + 16) and ruim.distance(Point(p)) > r + 6 and all(math.dist(p, q) > r + s + 26 for q, s in ocupado)
        p = next((p for d in range(0, 700, 20) for a in range(12 if d else 1) if livre(p := (p0[0] + d * math.cos(a * math.pi / 6), p0[1] + d * math.sin(a * math.pi / 6)))), None)
        if p is None or not (caixa[0] + 80 < p[0] < caixa[2] - 80 and caixa[1] + 80 < p[1] < caixa[3] - 80): avisos.append(f"{nome}: sem lugar no mapa"); continue
        if math.dist(p, p0) > 150: avisos.append(f"{nome}: deslocado {math.dist(p, p0):.0f} m")
        ocupado.append((p, r)); marcos.append(dict(nome=nome, tipo=tipo, x=round(p[0]), z=round(p[1]), giro=0, partes=[dict(dict(x=0, z=0), **q) for q in partes]))
    # parques reais, os maiores perto do centro
    ps = collections.defaultdict(list)
    for _, p, q in feicoes(base, {"land_use"}, 12, L, (-2200, -2200, 2200, 2200)):
        if p.get("class") in ("park", "garden", "botanical_garden") and q["type"] in ("Polygon", "MultiPolygon") and nome_de(p): ps[nome_de(p)].append(make_valid(shape(q)))
    fora = unary_union([ruim] + [Point(p).buffer(r + 30) for p, r in ocupado] + ([agua.buffer(24)] if not agua.is_empty else [])); parques = []
    for n, v in ps.items():
        s = max(poligonos(unary_union(v).buffer(4).buffer(-4).simplify(12).difference(fora)), key=lambda q: q.area, default=None)
        if s is not None and s.area > 5000: s = Polygon(s.exterior).simplify(10); s = s if s.area < 420000 else s.intersection(s.centroid.buffer(330)); parques += [(s.area, n, q) for q in poligonos(s)[:1] if len(q.exterior.coords) < 40]
    parques = sorted(parques, key=lambda q: -q[0])[:7]; verde = unary_union([q[2] for q in parques]) if parques else Polygon()
    # avenidas: vizinhos (grafo de Gabriel) e os dois lados do acesso do aeroporto
    N = [(q["x"], q["z"]) for q in bairros]; pares = []
    perto = sorted(range(len(N)), key=lambda i: math.dist(N[i], acesso[0])); pares += [(acesso[0], (0, 0)), (acesso[1], N[perto[0]]), (acesso[0], N[perto[min(1, len(N) - 1)]])]
    gab = [(math.dist(N[i], N[j]), N[i], N[j]) for i in range(len(N)) for j in range(i) if all(math.dist(N[i], N[k]) ** 2 + math.dist(N[j], N[k]) ** 2 >= math.dist(N[i], N[j]) ** 2 for k in range(len(N)) if k not in (i, j))]
    pares += [(a, q) for d, a, q in sorted(gab) if d < 2600]
    solido = unary_union([campo.buffer(58), saguao.buffer(12)] + [Point(p).buffer(r + 20) for p, r in ocupado]); prepare(solido)
    linhas = malha(caixa, agua, verde, solido, pares); reais = c["avenidas"]; vias = []
    ordem = {}
    for via, p in linhas:
        k = 0 if via == 0 else ordem.setdefault(via, len(ordem) + 1); nome = reais[k] if k < len(reais) else g["av"].format(g["nomes"][(k - len(reais)) % len(g["nomes"])]); nome = nome[0].upper() + nome[1:]
        vias.append(dict(nome=nome, classe="trunk" if via == 0 else "primary" if k <= 6 else "secondary", pontos=p))
    # o acesso em frente ao terminal: liga as pontas das duas avenidas que chegam nele
    pontas = [min((q for v in vias for q in v["pontos"]), key=lambda q: math.dist(q, a)) for a in acesso]
    vias.append(dict(nome=reais[0], classe="primary", pontos=[pontas[0], acesso[0], acesso[1], pontas[1]])); aero["acessos"] = [reais[0]]
    centro = min(bairros, key=lambda q: math.hypot(q["x"], q["z"])); seco = [q for q in bairros]; pe = sorted(seco, key=lambda q: math.dist((q["x"], q["z"]), acesso[0])); meio = sorted(seco, key=lambda q: math.hypot(q["x"], q["z"])); nn = g["nomes"]
    S = lambda modelo, i, cat, q, l, p, a: dict(nome=(lambda s: s[0].upper() + s[1:])(g[modelo].format(nn[i])), categoria=cat, x=q["x"], z=q["z"], l=l, p=p, andares=a)
    servicos = [S("hosp", 0, "hospital", meio[min(1, len(meio) - 1)], 44, 26, 6), S("hosp", 1, "hospital", pe[0], 40, 24, 4), S("dp", 2, "police_station", centro, 22, 18, 3), S("dp", 3, "police_station", pe[min(1, len(pe) - 1)], 22, 18, 2), S("hotel", 4, "hotel", pe[0], 24, 18, 8), S("hotel", 5, "hotel", centro, 22, 18, 10)]
    pesos = dict(restaurant=5, steakhouse=3, cafe=3, bar=3, bakery=3, clothing_store=3, pharmacy=2, supermarket=2, bank=1, auto_repair=1); cores, flor, florida, arv = ESTILOS[c["estilo"]]; moeda = c.get("moeda", g["moeda"])
    demais = [aerodromo(L, base, a)[0] for a in c["aeros"][1:]]
    r = dict(id=c["id"], nome=c["nome"], estado=c["estado"], pais=c["pais"], versao=1, seed=semente, idioma=g["idioma"], sotaque=c.get("sotaque", ""), moeda=dict(simbolo=moeda[0], porReal=moeda[1]), precos=c.get("precos", g["precos"]), clima=c["clima"], fuso=c["fuso"], maoDeDirecao=c["mao"], policia=g["policia"], escala=escala,
             ruas=[(lambda s: s[0].upper() + s[1:])(g["rua"].format(n)) for n in nn], cores=cores, vegetacao=dict(rua=arv, flor=flor, florida=florida), relevo=dict(base=3.0, margem=240, morros=buscar_relevo(L, caixa, agua)),
             agua=[dict(nome="", pontos=anel(q)) for q in agua_l], parques=[dict(nome=n, pontos=anel(q)) for _, n, q in parques], avenidas=vias, bairros=bairros, aeroportos=[aero] + demais, pontosMarcantes=marcos, servicos=servicos,
             comercios=[dict(categoria=k, peso=pesos[k], nomes=v) for k, v in g["lojas"].items()])
    return r, avisos


def uma(args):
    c, destino = args
    for vez in range(3):
        try: r, avisos = montar(c); break
        except requests.RequestException as e: erro = e
    else: return c["id"], None, [repr(erro)]
    texto = "{\n" + ",\n".join(f"  {json.dumps(k)}: {json.dumps(v, ensure_ascii=False)}" for k, v in r.items()) + "\n}\n"
    (Path(destino) / f"{c['id']}.json").write_text(texto, encoding="utf-8")
    na = [a["codigo"] for a in r["aeroportos"] if not a["confirmado"]]
    return c["id"], f"escala {r['escala']}, {len(r['bairros'])} bairros, {len(r['pontosMarcantes'])} marcos, {len(r['avenidas'])} avenidas, {sum(len(a['pontos']) for a in r['agua'])} pontos de água, {len(r['parques'])} parques" + (f", aeroporto NÃO CONFIRMADO: {na}" if na else ""), avisos


if __name__ == "__main__":
    destino, ids = sys.argv[1], sys.argv[2:]; lista = [(c, destino) for c in CIDADES if not ids or c["id"] in ids]
    with cf.ProcessPoolExecutor(4) as ex:
        for f in cf.as_completed([ex.submit(uma, a) for a in lista]):
            i, resumo, avisos = f.result(); print(f"{i}: {resumo or 'FALHOU'}", *(f"\n    {a}" for a in avisos), sep="", flush=True)
