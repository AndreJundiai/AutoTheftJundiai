"""Pessoas do jogo, montadas no Blender por script: python tools/blender/pessoas.py [saida] [nome ...]

Cada pessoa = corpo do MakeHuman (humano.py) + roupa feita da própria superfície do corpo, afastada e alisada + cabelo, sapato, saia,
chapéu e óculos modelados aqui + textura pintada (pintura.py). Todos do mesmo gênero usam o mesmo esqueleto, então as animações
são só duas (anim_h.glb e anim_m.glb), convertidas dos clipes do pacote Scitizia (CC0, clipes_base.glb).
Saída: <nome>.glb com duas malhas (perto, longe) e a lista pessoas.txt (arquivo, gênero, escala da altura).
"""
import io
import json
import math
import os
import sys
import zlib

import bpy
import bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from PIL import Image, ImageFilter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import clipes  # noqa: E402
import pisada  # noqa: E402
import humano as H  # noqa: E402
import pintura as T  # noqa: E402
from catalogo import PESSOAS  # noqa: E402
from glb import Glb  # noqa: E402
from humano import O, ruido, suave  # noqa: E402
from pintura import CABELO, CALCA, CAMISA, CHAPEU, OCULOS, OLHO, ORBITA, PELE, SAIA, SAPATO  # noqa: E402

AQUI = os.path.dirname(os.path.abspath(__file__))
D45 = 0.70710678
# atlas: ilha de UV do MakeHuman (u0,v0,u1,v1) -> retângulo (x0,y0,x1,y1); a cabeça ganha mais espaço que na original
ILHAS = [((0.009, 0.138, 0.752, 0.974), (0.004, 0.004, 0.580, 0.652), 'corpo'), ((0.641, 0.149, 0.994, 0.818), (0.592, 0.004, 0.992, 0.758), 'cabeca'),
         ((0.361, 0.012, 0.554, 0.197), (0.004, 0.662, 0.160, 0.812), 'mao'), ((0.570, 0.011, 0.763, 0.196), (0.168, 0.662, 0.324, 0.812), 'mao'),
         ((0.012, 0.547, 0.077, 0.633), (0.410, 0.662, 0.460, 0.730), 'orbita'), ((0.086, 0.547, 0.151, 0.633), (0.410, 0.662, 0.460, 0.730), 'orbita')]
ATLAS = {'olho': (0.332, 0.662, 0.402, 0.732), 'chapeu': (0.332, 0.742, 0.462, 0.788), 'aba': (0.332, 0.792, 0.462, 0.812), 'sapato': (0.470, 0.662, 0.582, 0.812), 'saia': (0.004, 0.822, 0.582, 0.958), 'gola': (0.004, 0.964, 0.582, 0.996), 'cabelo': (0.592, 0.768, 0.992, 0.996)}


def ilhas_uv():
    """Número da ilha (índice em ILHAS, ou -1) de cada face do corpo."""
    _, Tv, F, _, _ = H.base()
    fs = F['body']
    pai = list(range(len(Tv)))

    def raiz(x):
        while pai[x] != x:
            pai[x] = pai[pai[x]]
            x = pai[x]
        return x
    for q in fs:
        for k in range(1, len(q)):
            pai[raiz(q[k][1])] = raiz(q[0][1])
    centro = {}
    for q in fs:
        centro.setdefault(raiz(q[0][1]), []).extend(c[1] for c in q)
    num = {}
    for r, lst in centro.items():
        lo, hi = Tv[lst].min(0), Tv[lst].max(0)
        num[r] = next((i for i, (o, _, _) in enumerate(ILHAS) if np.allclose([*lo, *hi], o, atol=0.004)), -1)
    return [num[raiz(q[0][1])] for q in fs]


class Loft:
    """Malha em grade (anéis x pontos) com UV num retângulo do atlas; guarda os pesos por vértice."""

    def __init__(self):
        self.v, self.f, self.uv, self.w, self.parte, self.loc = [], [], [], [], [], []

    def grade(self, P, peso, parte, ret, fecha=False, uv=None):
        n, m = P.shape[:2]
        b = len(self.v)
        x0, y0, x1, y1 = ATLAS[ret] if isinstance(ret, str) else ret
        for i in range(n):
            for j in range(m):
                u, v = (j / (m - 1), i / (n - 1)) if uv is None else uv[i, j]
                self.v.append(P[i, j])
                self.uv.append((x0 + (x1 - x0) * u, y0 + (y1 - y0) * v))
                self.loc.append((v, u))
                self.w.append(peso[i, j] if peso.ndim == 3 else peso)
        for i in range(n - 1):
            for j in range(m - 1):
                self.f.append((b + i * m + j, b + i * m + j + 1, b + (i + 1) * m + j + 1, b + (i + 1) * m + j))
                self.parte.append(parte)


def um(i, n=19):
    w = np.zeros(n)
    w[i] = 1
    return w


def monta(q):
    """Malha completa (dicionário de arrays) de uma pessoa, antes de reduzir."""
    fem = bool(q.get('mulher'))
    X, W = H.corpo(fem, **q.get('corpo', {}))
    J, _ = H.esqueleto(fem)
    _, Tv, F, _, _ = H.base()
    fs = F['body']
    ilha = ilhas_uv()
    vo = np.array(sorted({c for f in F['helper-l-eye'] for c, _ in f}))
    oc = (X[vo].min(0) + X[vo].max(0)) / 2
    ro = (X[vo, 1].max() - X[vo, 1].min()) / 2
    med = {'J': J, 'olho': np.array([oc[0], oc[1], X[vo, 2].max()]), 'olhoC': oc[2], 'olhoR': ro}
    ey, ez = oc[1], med['olho'][2]
    cab = X[[c for f, i in zip(fs, ilha) if i == 1 for c, _ in f]]
    med['topo'] = cab[:, 1].max()
    quadril = J[O['Coxa_E'], 1]
    med['semente'] = (zlib.crc32(q.get('nome', '').encode()) % 97) * 0.31
    med['cintura'] = cintura = quadril + (0.045 if fem else 0.030)
    comp = [np.linalg.norm(J[O['Antebraco_E']] - J[O['Braco_E']]), np.linalg.norm(J[O['Mao_E']] - J[O['Antebraco_E']])]
    omb = J[O['Braco_E']]

    def braco(P):
        """Posição ao longo do braço: 0 ombro, 1 cotovelo, 2 pulso; -1 fora do braço."""
        x = np.abs(P[..., 0]) - omb[0]
        d = (x - (P[..., 1] - omb[1])) * D45
        lado = np.abs((x + (P[..., 1] - omb[1])) * D45)
        a = np.where(d < comp[0], d / comp[0], 1 + (d - comp[0]) / comp[1])
        return np.where((d > -0.03) & (lado < 0.13) & (x > -0.02), a, -1)
    med['braco'] = braco

    # ---- cabelo que nasce da própria cabeça ----
    h = q['cabelo']
    tempora = 0.0 if fem else 0.014
    zs = np.array([ez - 0.24, ez - 0.19, ez - 0.155, ez - 0.125, ez - 0.105, ez - 0.085, ez - 0.060, ez - 0.02, ez + 0.03])
    entrada = h.get('entradas', 0.0) * 0.02
    ys = ey + np.array([-0.088, -0.088, -0.070, -0.045, -0.030, -0.012 if not fem else 0.012, 0.040 + entrada, 0.062 + entrada * 0.6, 0.064 + entrada * 0.4]) + h.get('alto', 0)

    def cabelo(P, orelha):
        if h['estilo'] == 'careca':
            return np.zeros(len(P))
        d = P[:, 1] - np.interp(P[:, 2], zs, ys) - tempora * suave(0.026, 0.050, np.abs(P[:, 0])) * suave(ez - 0.075, ez - 0.045, P[:, 2]) + 0.006 * (ruido(P, 0.012, 31) - 0.5)
        # orelhas e tudo que está muito para o lado (elas) ficam de fora
        return suave(-0.006, 0.012, d) * (1 - np.clip(orelha * 1.6, 0, 1)) * (P[:, 1] > J[3, 1] + 0.02)
    med['cabelo'] = cabelo

    # ---- malha do corpo com UV, pesos e posição original ----
    bm = bmesh.new()
    lP = bm.faces.layers.int.new('parte')
    lU, lU0 = bm.loops.layers.uv.new('atlas'), bm.loops.layers.uv.new('mh')
    lW = bm.verts.layers.deform.new()
    lO = bm.verts.layers.float_vector.new('orig')
    usados = {}
    olhos = [(f, -2 if g == 'helper-l-eye' else -3) for g in ('helper-l-eye', 'helper-r-eye') for f in F[g]]
    for f, i in [(f, i) for f, i in zip(fs, ilha) if i >= 0] + olhos:
        vs = []
        for c, _ in f:
            if c not in usados:
                v = usados[c] = bm.verts.new(X[c])
                v[lO] = X[c]
                for b in np.nonzero(W[c] > 0.004)[0]:
                    v[lW][int(b)] = float(W[c, b])
            vs.append(usados[c])
        fc = bm.faces.new(vs)
        fc[lP] = PELE if i in (0, 1, 2, 3) else ORBITA if i >= 0 else OLHO
        for lp, (c, t) in zip(fc.loops, f):
            u = Tv[t]
            lp[lU0].uv = u
            if i >= 0:
                (a0, b0, a1, b1), (x0, y0, x1, y1), _ = ILHAS[i]
                lp[lU].uv = (x0 + (u[0] - a0) / (a1 - a0) * (x1 - x0), y0 + (u[1] - b0) / (b1 - b0) * (y1 - y0))
            else:
                x0, y0, x1, y1 = ATLAS['olho']
                s = 1 if i == -2 else -1
                lp[lU].uv = (x0 + (x1 - x0) * (0.5 + 0.46 * (X[c, 0] - s * oc[0]) / ro), y0 + (y1 - y0) * (0.5 + 0.46 * (X[c, 1] - oc[1]) / ro))
    # olho: só a metade da frente aparece
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f[lP] == OLHO and f.calc_center_median().z < oc[2] + ro * 0.15], context='FACES')
    bm.normal_update()

    def corta(co, no, filtro):
        g = set()
        for f in bm.faces:
            if f[lP] == PELE and filtro(f.calc_center_median()):
                g.add(f)
                g.update(f.edges)
                g.update(f.verts)
        if g:
            bmesh.ops.bisect_plane(bm, geom=list(g), dist=1e-5, plane_co=co, plane_no=no)

    # ---- cortes da roupa ----
    cam, cal, sai = q['camisa'], q.get('calca'), q.get('saia')
    gola = J[3, 1] + cam.get('gola', -0.005)
    med['gola'] = gola
    # plano do decote: mais alto na nuca, mais baixo na frente
    gn = Vector((0, 1, cam.get('decote', 0.55))).normalized()
    gc = Vector((0, gola, J[3, 2] + 0.02))
    med['corteGola'] = lambda P: -((P - np.array(gc)) @ np.array(gn))
    manga = cam['manga']
    barra = cintura + cam.get('barra', -0.055)
    perna = lambda c: abs(c.x) < 0.30 and c.y < cintura + 0.2 and braco(np.array(c)) < 0
    corta(gc, gn, lambda c: abs(c.x) < 0.22 and c.y > gola - 0.25 and c.y < gola + 0.12)
    dman = manga * comp[0] if manga <= 1 else comp[0] + (manga - 1) * comp[1]
    for s in (1, -1):
        corta(Vector((s * (omb[0] + dman * D45), omb[1] - dman * D45, 0)), Vector((s * D45, -D45, 0)), lambda c, s=s: c.x * s > 0.1 and braco(np.array(c)) > -0.5)
    corta(Vector((0, barra, 0)), Vector((0, 1, 0)), perna)
    torn = J[O['Pe_E'], 1]
    bain = None
    if cal:
        bain = torn + 0.010 + (cintura - torn) * (1 - cal.get('compr', 1.0))
        corta(Vector((0, bain, 0)), Vector((0, 1, 0)), perna)
    for f in bm.faces:
        if f[lP] != PELE:
            continue
        c = f.calc_center_median()
        b = float(braco(np.array(c)))
        if b >= 0 and c.y > barra - 0.5 and abs(c.x) > omb[0] - 0.02:
            if b < manga:
                f[lP] = CAMISA
        elif (c - gc).dot(gn) < 0 and c.y > barra:
            f[lP] = CAMISA
        elif c.y < barra and cal and c.y > bain and b < 0:
            f[lP] = CALCA
        elif c.y < barra and sai and b < 0 and c.y > cintura + sai['compr'] + 0.05:
            f[lP] = SAIA  # some: a saia cobre
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f[lP] == SAIA], context='FACES')
    pele = BVHTree.FromBMesh(bm)

    # ---- separa as peças e afasta do corpo ----
    es = [e for e in bm.edges if len(e.link_faces) == 2 and e.link_faces[0][lP] != e.link_faces[1][lP] and {e.link_faces[0][lP], e.link_faces[1][lP]} & {CAMISA, CALCA}]
    junto = {tuple(round(k, 5) for k in v.co) for e in es for v in e.verts}
    bmesh.ops.split_edges(bm, edges=es)
    lA = bm.faces.layers.int.new('aro')  # faces escondidas das bordas (não entram nas normais)

    def por_baixo(parte, quais, comp, fundo):
        """Continua a borda de uma peça por baixo da que a cobre, para não abrir fresta quando o corpo dobra."""
        be = [e for e in bm.edges if e.is_boundary and e.link_faces[0][lP] == parte and all(quais(v) for v in e.verts)]
        mov = {}
        for v in {v for e in be for v in e.verts}:
            c = sum((f.calc_center_median() - v.co for f in v.link_faces if f[lP] == parte), Vector())
            n = v.normal
            c = (c - n * c.dot(n)).normalized()
            mov[v] = v.co - c * comp - n * fundo
        ext = bmesh.ops.extrude_edge_only(bm, edges=be)['geom']
        for g in ext:
            if isinstance(g, bmesh.types.BMFace):
                g[lP], g[lA] = parte, 1
            elif isinstance(g, bmesh.types.BMVert):
                v = next(e.other_vert(g) for e in g.link_edges if e.other_vert(g) in mov)
                g.co = mov[v]
        return ext
    por_baixo(PELE, lambda v: tuple(round(k, 5) for k in v.co) in junto, 0.030, 0.003)
    bm.normal_update()
    bm.verts.index_update()
    bm.verts.ensure_lookup_table()
    gola_pts = []
    for parte, r in ((CAMISA, cam), (CALCA, cal)):
        if not r:
            continue
        vs = list({v for f in bm.faces if f[lP] == parte for v in f.verts})
        if not vs:
            continue
        ind = {v: i for i, v in enumerate(vs)}
        P0 = np.array([v.co for v in vs])
        P = P0.copy()
        ar = np.array([(ind[e.verts[0]], ind[e.verts[1]]) for e in {e for v in vs for e in v.link_edges} if e.verts[0] in ind and e.verts[1] in ind])
        borda = np.zeros(len(vs), bool)
        for e in {e for v in vs for e in v.link_edges}:
            if e.is_boundary:
                borda[[ind[v] for v in e.verts if v in ind]] = True
        folga = r.get('folga', 0.014)
        grau = np.bincount(ar.ravel(), minlength=len(vs))[:, None]
        justo = r.get('tipo') == 'legging'

        def media(Q):
            s = np.zeros_like(Q)
            np.add.at(s, ar[:, 0], Q[ar[:, 1]])
            np.add.at(s, ar[:, 1], Q[ar[:, 0]])
            return s / np.maximum(grau, 1)
        N = np.array([v.normal for v in vs])
        for _ in range(4):
            N = media(N) * 0.6 + N * 0.4
        N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-9
        y, ax = P0[:, 1], np.abs(P0[:, 0])
        b = braco(P0)
        # folga por região: manga e barra abrem, ombro assenta
        fo = np.full(len(vs), folga)
        if parte == CAMISA:
            fo = np.where(b > 0.05, folga * (0.75 + 0.55 * np.clip(b / max(manga, 0.1), 0, 1)), fo)
            fo = np.where((b <= 0.05), folga * (0.45 + 0.75 * suave(omb[1] + 0.02, J[2, 1], y)), fo)
            if fem and not r.get('solta'):
                fo = np.where((b <= 0.05), fo * (1 - 0.45 * np.exp(-((y - J[1, 1] - 0.03) / 0.07) ** 2)), fo)
        else:
            fo = folga * (0.55 + 0.65 * suave(cintura, bain, y) * (0 if justo else 1) + 0.1)
            if not justo:  # perna reta: o pano cai do joelho e da coxa, não abraça a canela
                fo = fo + (0.004 if fem else 0.007) * suave(cintura - 0.06, cintura - 0.25, y) + (0.006 if fem else 0.013) * suave(J[O['Canela_E'], 1] + 0.05, J[O['Pe_E'], 1] + 0.06, y)
        P = P + N * fo[:, None]
        for _ in range(3 if justo else 10):
            Q = media(P)
            Q[borda] = P[borda] * 0.5 + Q[borda] * 0.5
            P = P * 0.4 + Q * 0.6
            for i in range(0):
                pass
        # dobras de verdade nas juntas
        cot = np.linalg.norm(np.stack([ax, y], 1) - J[O['Antebraco_E'], :2], axis=1)
        dob = np.exp(-(cot / 0.08) ** 2) * (parte == CAMISA) + np.exp(-((y - J[O['Canela_E'], 1]) / 0.09) ** 2) * (parte == CALCA) + 0.8 * np.exp(-((y - (bain or 0) - 0.03) / 0.05) ** 2) * (parte == CALCA)
        if not justo:
            P += N * ((T.dobras(P, parte, med) - 0.40) * (0.0065 + 0.0055 * dob) * min(1.3, folga / 0.012))[:, None]
        minimo = 0.004 if justo else 0.006
        for i in range(len(vs)):  # nunca atravessa a pele
            c, n, _, d = pele.find_nearest(Vector(P[i]))
            if c is not None:
                s = (Vector(P[i]) - c).dot(n)
                if s < minimo:
                    P[i] = np.array(c + n * minimo) if s > -0.03 else P0[i] + N[i] * minimo
        for v, p in zip(vs, P):
            v.co = p
        if parte == CAMISA and r.get('tipo') in ('polo', 'social', 'uniforme', 'jaqueta'):  # a borda do decote vira a base da gola
            dec = [i for i, v in enumerate(vs) if borda[i] and abs((Vector(P0[i]) - gc).dot(gn)) < 0.002 and abs(P0[i, 0]) < 0.2]
            gola_pts = [(P[i].copy(), [(g, w) for g, w in vs[i][lW].items()]) for i in dec]
        # espessura da barra: vira o pano para dentro
        be = [e for e in {e for v in vs for e in v.link_edges} if e.is_boundary and e.link_faces[0][lP] == parte]
        if parte == CALCA:  # o cós sobe por baixo da camisa
            alt = {v for e in be for v in e.verts if P0[ind[v], 1] > barra - 0.004}
            por_baixo(CALCA, lambda v: v in alt, 0.035, 0.004)
            be = [e for e in be if e.is_valid and e.is_boundary and not all(v in alt for v in e.verts)]
        nn = {v: Vector(N[ind[v]]) for e in be for v in e.verts}
        ext = bmesh.ops.extrude_edge_only(bm, edges=be)['geom']
        novos = [g for g in ext if isinstance(g, bmesh.types.BMVert)]
        velho = {}
        for v in novos:
            o = min((e.other_vert(v) for e in v.link_edges if e.other_vert(v) in nn), key=lambda w: (w.co - v.co).length)
            velho[v] = o
        for v, o in velho.items():
            v.co = o.co - nn[o] * (fo.max() + 0.010)
        for g in ext:
            if isinstance(g, bmesh.types.BMFace):
                g[lP], g[lA] = parte, 1
                for lp in g.loops:  # a borda repete a cor da barra
                    o = velho.get(lp.vert, lp.vert)
                    for l2 in o.link_loops:
                        if l2.face not in ext and l2.face[lP] == parte:
                            lp[lU].uv = l2[lU].uv
                            lp[lU0].uv = l2[lU0].uv
                            break
    # ---- volume do cabelo ----
    bm.normal_update()
    masc = T.mascara('ears')
    vol = {'raspado': (0.002, 0.0015), 'curto': (0.013, 0.006), 'topete': (0.024, 0.006), 'medio': (0.020, 0.014), 'longo': (0.016, 0.012), 'coque': (0.011, 0.007), 'rabo': (0.011, 0.007), 'black': (0.055, 0.045),
           'crespo': (0.022, 0.014), 'careca': (0, 0)}[h['estilo']]
    vs = [v for v in bm.verts if v.co.y > J[3, 1] and any(f[lP] == PELE for f in v.link_faces)]
    P = np.array([v.co for v in vs])
    uv0 = np.array([v.link_loops[0][lU0].uv for v in vs])
    m = suave(0.25, 1.0, cabelo(P, T.amostra(masc, uv0)))
    alto = suave(ey + 0.02, med['topo'] - 0.02, P[:, 1])
    cent = np.array([0, ey + 0.015, ez - 0.095])
    N = P - cent
    N /= np.linalg.norm(N, axis=1, keepdims=True)
    esp = m * (vol[1] + (vol[0] - vol[1]) * alto)
    tuf = ruido(P * [1, 0.5, 1], 0.014 if h['estilo'] != 'black' else 0.022, 6) - 0.4
    esp = esp * (1 + (0.9 if h['estilo'] in ('curto', 'topete', 'medio') else 0.35) * tuf)
    if h['estilo'] == 'topete':
        esp += m * 0.018 * suave(ez - 0.09, ez - 0.03, P[:, 2]) * suave(ey + 0.05, ey + 0.08, P[:, 1])
    cp = q.get('chapeu')
    if cp:
        esp = np.minimum(esp, 0.006)
    for v, n, e in zip(vs, N, esp):
        v.co += Vector(n * e)
    cabeca = BVHTree.FromBMesh(bm)

    # ---- peças modeladas à parte ----
    L = Loft()
    _sapatos(L, q, X, ilha, fs, J)
    if sai:
        _saia(L, sai, X, W, J, cintura, barra, fs, ilha)
    if len(gola_pts) > 8:
        _gola(L, gola_pts, J, cam['tipo'])
    if h['estilo'] in ('longo', 'medio') and fem or h['estilo'] == 'longo':
        _cabelo_solto(L, h, J, ey, ez, med['topo'], cabeca)
    if h['estilo'] in ('coque', 'rabo'):
        _preso(L, h, J, ey, ez)
    if cp:
        _chapeu(L, cp, J, ey, ez, med, cabeca)
    if q.get('oculos'):
        _oculos(L, oc, ez, cabeca)
    return bm, L, med, (lP, lU, lU0, lW, lO, lA)


def _sapatos(L, q, X, ilha, fs, J):
    _, Tv, F, _, _ = H.base()
    pe_v = np.array(sorted({c for f, i in zip(fs, ilha) if i == -1 for c, _ in f}))
    P = X[pe_v]
    P = P[P[:, 1] < 0.14]
    for s, osso in ((1, O['Pe_E']), (-1, O['Pe_D'])):
        p = P[P[:, 0] * s > 0.02]
        a = J[osso]
        frente = p[p[:, 2] > np.percentile(p[:, 2], 85)].mean(0) - a
        f = np.array([frente[0], 0, frente[2]]) / math.hypot(frente[0], frente[2])
        l = np.array([f[2], 0, -f[0]])
        u, v = (p - a) @ f, (p - a) @ l
        u0, u1 = u.min() - 0.008, u.max() + 0.012
        n, m = 15, 15
        G = np.zeros((n, m, 3))
        uv = np.zeros((n, m, 2))
        est = u0 + (u1 - u0) * (0.5 - 0.5 * np.cos(np.linspace(0, np.pi, n)))
        for i, e in enumerate(est):
            k = np.abs(u - np.clip(e, u0 + 0.02, u1 - 0.03)) < 0.018
            va, vb, top = v[k].min() - 0.006, v[k].max() + 0.006, p[k, 1].max() + 0.006
            q1 = (i / (n - 1))
            ponta = math.sqrt(max(0.0, 1 - max(0, (e - (u1 - 0.05)) / 0.05) ** 2)) * math.sqrt(max(0.0, 1 - max(0, ((u0 + 0.028) - e) / 0.028) ** 2))
            ponta = 0.25 + 0.75 * ponta
            c, w = (va + vb) / 2, (vb - va) / 2 * ponta
            top = min(top, 0.112)
            if e > 0.045:  # peito do pé desce até a biqueira
                top = min(top, 0.095 - 0.050 * suave(0.045, u1 - 0.03, e)) * (0.55 + 0.45 * ponta)
            for j in range(m):  # contorno: sola plana, laterais, topo redondo
                t = j / (m - 1)
                if t < 0.5 / 7:
                    x, y = 0, 0.0
                ang = 2 * math.pi * t - math.pi / 2
                cx, sy = math.cos(ang), math.sin(ang)
                x = w * np.sign(cx) * abs(cx) ** 0.55
                y = top * (0.5 + 0.5 * np.sign(sy) * abs(sy) ** (0.45 if sy < 0 else 0.85))
                if y < 0.028:
                    x *= 1.05
                G[i, j] = a * [1, 0, 1] + f * e + l * (c + x) * 1 + np.array([0, y + 0.001, 0])
                uv[i, j] = (t, q1)
        L.grade(G, um(osso), SAPATO, 'sapato', uv=uv)
        # fecha calcanhar e bico (leque fino)
        for i in (0, n - 1):
            c = np.repeat(G[i].mean(0)[None], m, 0)
            L.grade(np.stack([c, G[i]] if i == 0 else [G[i], c]), um(osso), SAPATO, 'sapato', uv=np.stack([uv[i], uv[i]]))


def _gola(L, pts, J, tipo):
    """Gola de pano: sobe do decote, dobra para fora e cai em duas pontas (camisa e polo) ou fica em pé (jaqueta)."""
    c = np.mean([p for p, _ in pts], 0)
    ang = np.array([math.atan2(p[0], p[2] - c[2]) % (2 * math.pi) for p, _ in pts])
    ordem = np.argsort(ang)
    ang = ang[ordem]
    pos = np.array([pts[i][0] for i in ordem])
    pes = np.zeros((len(pts), 19))
    for k, i in enumerate(ordem):
        for g, w in pts[i][1]:
            if g < 19:
                pes[k, g] = w
    m = 29
    ini = 0.10 if tipo != 'jaqueta' else 0.14
    alvo = np.linspace(ini, 2 * math.pi - ini, m)
    B = np.stack([np.interp(alvo, ang, pos[:, k], period=2 * math.pi) for k in range(3)], 1)
    for _ in range(3):  # tira o serrilhado do corte
        B[1:-1] = B[1:-1] * 0.5 + (B[:-2] + B[2:]) * 0.25
    w = np.stack([np.interp(alvo, ang, pes[:, k], period=2 * math.pi) for k in range(19)], 1)
    w /= w.sum(1, keepdims=True)
    fora = B - c
    fora[:, 1] = 0
    fora /= np.linalg.norm(fora, axis=1, keepdims=True)
    ponta = np.clip(np.cos(alvo), 0, 1)[:, None] ** 4  # mais comprida na frente
    cima = np.array([0, 1.0, 0])
    if tipo == 'jaqueta':
        perfil = [(-0.006, 0.000), (0.020, 0.001), (0.036, 0.004), (0.038, 0.009), (0.020, 0.010), (-0.008, 0.010)]
        G = np.array([B + cima * y + fora * x for y, x in perfil])
    else:
        G = np.array([B - cima * 0.006 - fora * 0.003, B + cima * 0.015 - fora * 0.003, B + cima * 0.027 - fora * 0.001, B + cima * 0.029 + fora * 0.005, B + cima * 0.016 + fora * 0.013,
                      B - cima * (0.004 + 0.022 * ponta) + fora * (0.019 + 0.004 * ponta), B - cima * (0.005 + 0.022 * ponta) + fora * (0.014 + 0.004 * ponta)])
    L.grade(G, np.repeat(w[None], len(G), 0), CAMISA, 'gola')


def _saia(L, r, X, W, J, cintura, barra, fs, ilha):
    corpo = np.array(sorted({c for f, i in zip(fs, ilha) if i == 0 for c, _ in f}))
    P = X[corpo]
    P = P[(np.abs(P[:, 0]) < 0.30) & (W[corpo][:, [7, 8, 11, 12, 6, 10]].sum(1) < 0.2)]
    n, m = 16, 41
    ys = np.linspace(barra + 0.015, cintura + r['compr'], n)
    G, w = np.zeros((n, m, 3)), np.zeros((n, m, 19))
    pa = pz0 = pz1 = 0
    for i, y in enumerate(ys):
        k = np.abs(P[:, 1] - y) < 0.02
        a, z0, z1 = np.abs(P[k, 0]).max(), -P[k, 2].min(), P[k, 2].max()
        pa, pz0, pz1 = max(pa, a), max(pz0 * 0.995, z0), max(pz1 * 0.995, z1)
        t = i / (n - 1)
        ab = r.get('abre', 0.03) * t
        for j in range(m):
            an = 2 * math.pi * j / (m - 1)
            onda = 1 + 0.045 * t * math.sin(an * 9) * r.get('roda', 1)
            dz = pz1 if math.cos(an) > 0 else pz0
            f = 0.016 + ab
            sx, cz = math.sin(an), math.cos(an)
            G[i, j] = ((pa + f) * np.sign(sx) * abs(sx) ** 0.9 * onda, y, (dz + f) * np.sign(cz) * abs(cz) ** 0.8 * onda)
            coxa = suave(J[O['Coxa_E'], 1] + 0.05, J[O['Coxa_E'], 1] - 0.22, y) * 0.88
            e = suave(-0.10, 0.10, G[i, j, 0])
            w[i, j, 0], w[i, j, O['Coxa_E']], w[i, j, O['Coxa_D']] = 1 - coxa, coxa * e, coxa * (1 - e)
    L.grade(G[:, ::-1], w[:, ::-1], SAIA, 'saia')
    D = G * [0.965, 1, 0.965]  # avesso
    L.grade(D, w, SAIA, 'saia')


def _peso_cabelo(P, J):
    w = np.zeros((*P.shape[:2], 19))
    k = suave(J[4, 1] - 0.02, J[3, 1] - 0.06, P[..., 1])
    w[..., 4], w[..., 2] = 1 - k, k
    return w


def _cabelo_solto(L, h, J, ey, ez, topo, bvh):
    """Cabelo solto dos lados e atrás: cai da altura das têmporas até o comprimento pedido."""
    n, m = 14, 33
    y0, y1 = topo - 0.040, ey - h.get('compr', 0.22)
    cz = ez - 0.098
    G = np.zeros((n, m, 3))
    ang = np.linspace(-math.radians(118), math.radians(118), m) + math.pi  # em volta da nuca, abrindo no rosto
    raio = np.zeros((n, m))
    for i in range(n):
        y = y0 + (y1 - y0) * i / (n - 1)
        for j, a in enumerate(ang):
            d = Vector((math.sin(a), 0, math.cos(a)))
            o = Vector((0, y, cz)) + d * 0.45
            c = bvh.ray_cast(o, -d, 0.45)
            r = (Vector((c[0].x, 0, c[0].z)) - Vector((0, 0, cz))).length if c[0] else 0.05
            r = min(r, 0.125)
            r = r - 0.010 if i == 0 else max(r + 0.004 + 0.004 * min(1, i / 4), raio[i - 1, j] * (0.985 if i > 1 else 0))
            raio[i, j] = r
    for _ in range(2):
        raio[:, 1:-1] = 0.5 * raio[:, 1:-1] + 0.25 * (raio[:, :-2] + raio[:, 2:])
    volume = h.get('volume', 0.006)
    for i in range(n):
        y = y0 + (y1 - y0) * i / (n - 1)
        t = i / (n - 1)
        for j, a in enumerate(ang):
            mech = 0.005 * math.sin(j * 1.9 + 0.8 * math.sin(i * 0.9)) * t + 0.010 * h.get('cacho', 0) * math.sin(i * 1.7 + j * 0.8)
            r = raio[i, j] + volume * math.sin(math.pi * min(1, t * 1.3) * 0.75) + mech
            b = abs(j / (m - 1) * 2 - 1)
            r -= 0.012 * suave(0.88, 1.0, b)
            G[i, j] = (math.sin(a) * r, y + (0.018 * math.sin(j * 2.3) * suave(0.8, 1, t)) + 0.03 * b * b * t, cz + math.cos(a) * r)
    w = _peso_cabelo(G, J)
    L.grade(G, w, CABELO, 'cabelo')
    D = G.copy()
    D[..., 0] *= 0.93
    D[..., 2] = cz + (D[..., 2] - cz) * 0.93
    L.grade(D[:, ::-1], w[:, ::-1], CABELO, 'cabelo')
    for j in (0, m - 1):  # fecha as pontas do lado do rosto e embaixo
        f = np.stack([G[:, j], D[:, j]], 1)
        f = f if j else f[:, ::-1]
        L.grade(f, np.stack([w[:, j]] * 2, 1), CABELO, 'cabelo')
    L.grade(np.stack([G[-1], D[-1]]), np.stack([w[-1]] * 2), CABELO, 'cabelo')


def _preso(L, h, J, ey, ez):
    coq = h['estilo'] == 'coque'
    c = np.array([0, ey + (0.075 if coq else 0.045), ez - 0.205])
    n, m = 11, 17
    G = np.zeros((n, m, 3))
    if coq:
        for i in range(n):
            for j in range(m):
                a, b = math.pi * i / (n - 1), 2 * math.pi * j / (m - 1)
                r = 0.036 * (1 + 0.10 * math.sin(3 * a + 2 * b))
                G[i, j] = c + r * np.array([math.sin(a) * math.cos(b), math.cos(a) * 0.95, math.sin(a) * math.sin(b) * 0.9])
    else:
        comp = h.get('compr', 0.22)
        for i in range(n):
            t = i / (n - 1)
            eixo = c + np.array([0, 0.012 * math.sin(math.pi * min(1, t * 2)) - comp * t**1.25, 0.022 - 0.050 * math.sin(math.pi * min(1, 0.12 + t * 0.8))])
            r = 0.026 * (0.55 + 0.6 * math.sin(math.pi * min(0.97, 0.18 + t * 0.80)))
            for j in range(m):
                b = 2 * math.pi * j / (m - 1)
                G[i, j] = eixo + r * np.array([math.cos(b) * 1.1, 0, math.sin(b) * 0.8])
    L.grade(G[:, ::-1] if coq else G[:, ::-1], um(4), CABELO, 'cabelo')


def _chapeu(L, r, J, ey, ez, med, bvh):
    cz = ez - 0.098
    palha = r['tipo'] == 'palha'
    y0 = ey + (0.052 if not palha else 0.050)
    med['aba'] = y0
    n, m = 9, 33
    G = np.zeros((n, m, 3))
    topo = med['topo']
    for j in range(m):
        a = 2 * math.pi * j / (m - 1)
        d = Vector((math.sin(a), 0, math.cos(a)))
        yb = y0 - (0.022 * suave(0.3, -0.7, d.z) if not palha else 0)
        c = bvh.ray_cast(Vector((0, yb + 0.012, cz)) + d * 0.4, -d, 0.4)
        r0 = (0.4 - c[3] if c[0] else 0.09) + 0.007
        for i in range(n):
            t = i / (n - 1)
            if palha:
                rr = r0 * (1 - 0.10 * t) if t < 0.72 else r0 * 0.93 * (1 - ((t - 0.72) / 0.28)) ** 0.8
                y = yb + min(t / 0.72, 1) * 0.095 + (0.008 * (1 - (t - 0.72) / 0.28) - 0.008 if t > 0.72 else 0)
            else:
                rr = r0 * math.cos(t * math.pi / 2) ** 0.62
                y = yb + (topo + 0.014 - yb) * math.sin(t * math.pi / 2)
            G[i, j] = (math.sin(a) * rr, y, cz + math.cos(a) * rr)
    L.grade(G, um(4), CHAPEU, 'chapeu')
    if palha:
        A = np.zeros((5, m, 3))
        for i in range(5):
            t = i / 4
            for j in range(m):
                b = G[0, j] - [0, 0, cz]
                e = b[[0, 2]] / np.linalg.norm(b[[0, 2]])
                a = 2 * math.pi * j / (m - 1)
                rr = np.linalg.norm(b[[0, 2]]) + 0.085 * t
                A[i, j] = (e[0] * rr, y0 - 0.010 * t + 0.016 * t * abs(math.sin(a)) ** 2, cz + e[1] * rr)
        L.grade(A[::-1], um(4), CHAPEU, 'aba')
        L.grade(A - [0, 0.004, 0], um(4), CHAPEU, 'aba')
    else:  # aba do boné
        k = 15
        A = np.zeros((5, k, 3))
        for i in range(5):
            t = i / 4
            for j in range(k):
                a = math.radians(-62 + 124 * j / (k - 1))
                b = np.interp(a % (2 * math.pi), np.linspace(0, 2 * math.pi, m), np.linalg.norm(G[0][:, [0, 2]] - [0, cz], axis=1)) - 0.004
                e = 0.070 * t * math.cos(a * 1.42) ** 0.6
                x = math.sin(a) * b
                A[i, j] = (x, y0 + 0.004 - 0.014 * t - 1.6 * x * x, cz + math.cos(a) * b + e)
        L.grade(A[::-1], um(4), CHAPEU, 'aba')
        L.grade(A - [0, 0.005, 0], um(4), CHAPEU, 'aba')


def _oculos(L, oc, ez, bvh):
    def tubo(P, r=0.0014):
        P = np.array(P)
        G = np.zeros((len(P), 5, 3))
        for i in range(len(P)):
            d = P[min(i + 1, len(P) - 1)] - P[max(i - 1, 0)]
            d /= np.linalg.norm(d)
            a = np.cross(d, [0, 1, 0.3])
            a /= np.linalg.norm(a)
            b = np.cross(d, a)
            for j in range(5):
                t = 2 * math.pi * j / 4
                G[i, j] = P[i] + r * (a * math.cos(t) + b * math.sin(t))
        L.grade(G, um(4), OCULOS, (0.464, 0.70, 0.466, 0.72))
    z = ez + 0.014
    for s in (1, -1):
        c = np.array([s * (oc[0] + 0.001), oc[1] - 0.002, z])
        tubo([c + [0.022 * math.cos(a), 0.016 * math.sin(a), -abs(0.022 * math.cos(a) + s * 0.0) * 0.12] for a in np.linspace(0, 2 * math.pi, 15)])
        ox = 0.078
        h = bvh.ray_cast(Vector((s * 0.3, oc[1] + 0.004, ez - 0.07)), Vector((-s, 0, 0)))
        if h[0]:
            ox = abs(h[0].x) + 0.003
        tubo([[s * (oc[0] + 0.022), oc[1] + 0.003, z - 0.003], [s * ox, oc[1] + 0.004, ez - 0.045], [s * ox, oc[1] + 0.002, ez - 0.105]])
    tubo([[-(oc[0] - 0.021), oc[1] + 0.003, z], [0, oc[1] + 0.006, z + 0.002], [oc[0] - 0.021, oc[1] + 0.003, z]])


# ---------------- do bmesh para a saída ----------------
def objeto(bm, nome):
    me = bpy.data.meshes.new(nome)
    bm.to_mesh(me)
    ob = bpy.data.objects.new(nome, me)
    bpy.context.scene.collection.objects.link(ob)
    for n in H.OSSOS:
        ob.vertex_groups.new(name=n)
    return ob


def reduz(ob, alvo, protege=None):
    for md in list(ob.modifiers):
        ob.modifiers.remove(md)
    n = sum(len(p.vertices) - 2 for p in ob.data.polygons)
    if n > alvo:
        md = ob.modifiers.new('d', 'DECIMATE')
        md.ratio = alvo / n
        md.use_collapse_triangulate = True
        if protege:
            md.vertex_group = protege
            md.vertex_group_factor = 1.0
            md.invert_vertex_group = True
    return ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()


def exporta_malha(me, normais, max_ossos=4):
    """Arrays do glTF: junta vértices iguais e guarda até 4 ossos por vértice."""
    me.calc_loop_triangles()
    uvl = me.uv_layers['atlas'].data
    parte = me.attributes['parte'].data
    co = np.zeros(len(me.vertices) * 3, 'f4')
    me.vertices.foreach_get('co', co)
    co = co.reshape(-1, 3)
    W = np.zeros((len(co), 19))
    for v in me.vertices:
        for g in v.groups:
            if g.group < 19:
                W[v.index, g.group] = g.weight
    W[W.sum(1) < 1e-6, 0] = 1
    ordem = np.argsort(-W, 1)[:, :max_ossos]
    pw = np.take_along_axis(W, ordem, 1)
    pw /= pw.sum(1, keepdims=True)
    vn = np.zeros((len(co), 3))
    pos, nor, uv, jo, we, idx, mapa = [], [], [], [], [], [], {}
    for t in me.loop_triangles:
        tri = []
        for l, v in zip(t.loops, t.vertices):
            n = normais(co[v], t.normal, parte[t.polygon_index].value)
            u = uvl[l].uv
            k = (v, round(u[0], 4), round(u[1], 4), round(n[0], 1), round(n[1], 1), round(n[2], 1))
            if k not in mapa:
                mapa[k] = len(pos)
                pos.append(co[v])
                nor.append(n)
                uv.append((u[0], 1 - u[1]))
                jo.append(ordem[v])
                we.append(pw[v])
            tri.append(mapa[k])
        idx.append(tri)
    del vn
    return {'POSITION': np.array(pos, 'f4'), 'NORMAL': np.array(nor, 'f4'), 'TEXCOORD_0': np.array(uv, 'f4'), 'JOINTS_0': np.array(jo, 'u1'), 'WEIGHTS_0': np.array(we, 'f4')}, np.array(idx)


def nos_esqueleto(g, J):
    """Nós dos ossos (repouso sem rotação) + skin; devolve o índice da skin."""
    ini = len(g.g['nodes'])
    for i, n in enumerate(H.OSSOS):
        p = H.PAI[i]
        t = J[i] - (J[p] if p >= 0 else 0)
        f = [ini + k for k in range(19) if H.PAI[k] == i]
        g.no(p < 0, name=n, translation=[float(x) for x in t], **({'children': f} if f else {}))
    ibm = np.tile(np.eye(4), (19, 1, 1))
    ibm[:, 3, :3] = -J  # por colunas, como pede o glTF
    g.g['skins'] = [{'joints': list(range(ini, ini + 19)), 'inverseBindMatrices': g.acessor(ibm.reshape(19, 16).astype('f4'))}]


def gera(nome, q, saida):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    fem = bool(q.get('mulher'))
    J, _ = H.esqueleto(fem)
    bm, L, med, (lP, lU, lU0, lW, lO, lA) = monta({**q, 'nome': nome})
    bmesh.ops.triangulate(bm, faces=bm.faces)
    # peças à parte entram no mesmo bmesh, mas numa malha própria (não passam pela redução de perto)
    bx = bmesh.new()
    xP, xU, xU0, xW, xO, xL = bx.faces.layers.int.new('parte'), bx.loops.layers.uv.new('atlas'), bx.loops.layers.uv.new('mh'), bx.verts.layers.deform.new(), bx.verts.layers.float_vector.new('orig'), bx.loops.layers.uv.new('loc')
    vs = []
    for p, w in zip(L.v, L.w):
        v = bx.verts.new(p)
        v[xO] = p
        for b in np.nonzero(np.asarray(w) > 0.004)[0]:
            v[xW][int(b)] = float(w[b])
        vs.append(v)
    for f, p in zip(L.f, L.parte):
        fc = bx.faces.new([vs[i] for i in f])
        fc[xP] = p
        for lp, i in zip(fc.loops, f):
            lp[xU].uv = L.uv[i]
            lp[xL].uv = L.loc[i]
    bmesh.ops.remove_doubles(bx, verts=bx.verts, dist=1e-5)
    bmesh.ops.triangulate(bx, faces=bx.faces)
    for b in (bm, bx):
        b.normal_update()
        b.verts.index_update()

    # normal de cada vértice sem contar as faces escondidas das bordas
    nv = {}
    for v in bm.verts:
        fs_ = [f for f in v.link_faces if not f[lA]] or list(v.link_faces)
        nv[v] = sum((f.normal * f.calc_area() for f in fs_), Vector()).normalized()
    for v in bx.verts:
        nv[v] = v.normal.copy()

    # ---- sombra de contato e textura ----
    todos_v, todos_f = [], []
    for b in (bm, bx):
        o = len(todos_v)
        todos_v += [v.co.copy() for v in b.verts]
        todos_f += [[v.index + o for v in f.verts] for f in b.faces]
    arv = BVHTree.FromPolygons(todos_v, todos_f)
    dirs = []
    for k in range(48):
        y = (k + 0.5) / 48 * 1.5 - 0.5
        r, a = math.sqrt(1 - min(1, y * y)), k * 2.399963
        dirs.append(Vector((r * math.cos(a), y, r * math.sin(a))))
    A, UV, TR, PA = [], [], [], []
    for b, (cP, cU, cU0, cO, cL) in ((bm, (lP, lU, lU0, lO, None)), (bx, (xP, xU, xU0, xO, xL))):
        som = {}
        for v in b.verts:
            livre = tot = 0
            nn = nv[v]
            o = v.co + nn * 0.006
            for d in dirs:
                w = d.dot(nn)
                if w > 0.05:
                    tot += w
                    livre += w * (arv.ray_cast(o, d, 0.25)[0] is None)
            som[v] = livre / tot if tot else 1
        for v in b.verts:  # na borda da roupa a sombra vem dos vizinhos de fora
            if b is bm and any(f[lA] for f in v.link_faces):
                viz = [som[e.other_vert(v)] for e in v.link_edges if not any(f[lA] for f in e.other_vert(v).link_faces)]
                som[v] = max(som[v], sum(viz) / len(viz) if viz else 0.6)
        for f in b.faces:
            t = []
            for lp in f.loops:
                v = lp.vert
                n = nv[v]
                if f[cP] == OLHO:
                    s = 1 if v.co.x > 0 else -1
                    n = (v.co - Vector((s * med['olho'][0], med['olho'][1], med['olhoC']))).normalized()
                loc = lp[cL].uv if cL else (0, 0)
                t.append(len(A))
                A.append((*(v[cO] if f[cP] not in (CAMISA, CALCA) else v.co), *n, *lp[cU0].uv, som[v], *loc))
                UV.append(lp[cU].uv[:])
            TR.append(t)
            PA.append(f[cP])
    A, UV, TR, PA = np.array(A, 'f4'), np.array(UV), np.array(TR), np.array(PA)
    R = 1024
    atl, tem = np.zeros((R, R, 11), 'f4'), np.zeros((R, R), bool)
    parte = np.zeros((R, R), int)
    for p in np.unique(PA):
        a, t = T.rasteriza(R, UV, TR[PA == p], A)
        novo = t & ~tem
        atl[novo], parte[novo] = a[novo], p
        tem |= t
    img = Image.fromarray(T.pinta(q, med, atl, tem, parte))
    lado = 1024 if not nome.startswith(('multidao', 'tipo_')) else 768
    buf = io.BytesIO()
    img.resize((lado, lado), Image.LANCZOS).filter(ImageFilter.UnsharpMask(1.2, 70, 2)).save(buf, 'JPEG', quality=88)

    # ---- redução e normais tiradas da malha cheia ----
    arvN = [BVHTree.FromBMesh(bm), BVHTree.FromBMesh(bx)]
    fb = []
    for b in (bm, bx):
        b.faces.ensure_lookup_table()
        fb.append(b.faces)

    def normais(p, nf, _parte):
        p = Vector(p)
        melhor = None
        for a, fs_ in zip(arvN, fb):
            c, n, i, d = a.find_nearest(p, 0.03)
            if c is None:
                continue
            f = fs_[i]
            va, vb, vc = (v.co for v in f.verts)
            ar = (vb - va).cross(vc - va).length + 1e-12
            w = ((vb - c).cross(vc - c).length / ar, (vc - c).cross(va - c).length / ar, (va - c).cross(vb - c).length / ar)
            s = sum((nv[v] * k for v, k in zip(f.verts, w)), Vector())
            if s.length > 1e-6 and s.normalized().dot(nf) > 0.35 and (melhor is None or d < melhor[0]):
                melhor = (d, s.normalized())
        return melhor[1] if melhor else nf
    ob, ox = objeto(bm, 'corpo'), objeto(bx, 'pecas')
    vg = ob.vertex_groups.new(name='rosto')
    ey = med['olho'][1]
    ymao = J[O['Mao_E'], 1] + 0.01
    aro = ob.data.attributes['aro'].data
    barras = {i for p in ob.data.polygons if aro[p.index].value for i in p.vertices}  # barra, punho e gola: a redução não pode roer
    for v in ob.data.vertices:
        d = math.hypot(v.co.x, v.co.y - ey + 0.03, v.co.z - med['olho'][2])
        k = 0.30 * float(suave(J[3, 1], J[4, 1], v.co.y)) + 0.50 * max(0.0, 1 - d / 0.11)
        if abs(v.co.x) > 0.42 and v.co.y < ymao:
            k = 0.35
        if v.co.y > ey + 0.02:
            k = max(k, 0.42)  # contorno do cabelo
        if v.index in barras:
            k = 0.93
        if k > 0:
            vg.add([v.index], min(1.0, k), 'REPLACE')
    famoso = not nome.startswith(('multidao', 'tipo_'))
    g = Glb('Resenha Jundiai: tools/blender/pessoas.py; corpo MakeHuman/MPFB2 (CC0)')
    mat = g.material(nome, g.imagem(buf.getvalue(), 'image/jpeg'))
    J = J.astype(float)
    conta = []
    malhas = []
    for longe in (False, True):
        me = reduz(ob, (9000 if famoso else 7900) if not longe else 1150, 'rosto' if not longe else None)
        a, i = exporta_malha(me, normais)
        ob.to_mesh_clear()
        me = reduz(ox, 3000 if not longe else 260)
        a2, i2 = exporta_malha(me, normais)
        ox.to_mesh_clear()
        i = np.concatenate([i, i2 + len(a['POSITION'])])
        a = {k: np.concatenate([a[k], a2[k]]) for k in a}
        conta.append(len(i))
        malhas.append(g.malha('longe' if longe else 'perto', a, i, mat))
    nos_esqueleto(g, J)
    for m in malhas:
        g.no(True, mesh=m, skin=0)
    arq = os.path.join(saida, nome + '.glb')
    g.salvar(arq)
    print(f'{nome}: triângulos {conta[0]}/{conta[1]} · {os.path.getsize(arq) // 1024} KB', flush=True)


# ---------------- animações ----------------
def _quat_m(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def _m_quat(M):
    from mathutils import Matrix
    q = Matrix(M.tolist()).to_quaternion()
    return np.array([q.x, q.y, q.z, q.w])


def amansa(rots, limite=18.0):
    """Nenhuma junta gira mais que `limite` graus por quadro (30 por segundo): acima disso o membro salta e parece de borracha.
    Suaviza só a junta e o trecho que passam; o primeiro e o último quadro não mudam (o ciclo continua fechando)."""
    rots = rots.copy()
    for i in range(rots.shape[1]):
        for _ in range(60):
            d = np.degrees(2 * np.arccos(np.clip(np.abs((rots[1:, i] * rots[:-1, i]).sum(1)), 0, 1)))
            if d.max() <= limite:
                break
            ruim = np.zeros(len(rots), bool)
            for k in np.nonzero(d > limite)[0]:
                ruim[max(1, k - 2):k + 4] = True
            ruim[-1] = False
            q = rots[:, i]
            m = q.copy()
            m[1:-1] = 0.25 * q[:-2] + 0.5 * q[1:-1] + 0.25 * q[2:]
            rots[ruim, i] = (m / np.linalg.norm(m, axis=1, keepdims=True))[ruim]
    return rots


def animacoes(saida):
    """Converte os clipes do pacote para as proporções dos corpos novos (os pés continuam tocando o chão)."""
    import struct
    with open(os.path.join(AQUI, 'clipes_base.glb'), 'rb') as f:
        d = f.read()
    n = struct.unpack('<I', d[12:16])[0]
    g0 = json.loads(d[20:20 + n])
    b = d[20 + n + 8:]

    def acc(i):
        a = g0['accessors'][i]
        v = g0['bufferViews'][a['bufferView']]
        k = {'SCALAR': 1, 'VEC3': 3, 'VEC4': 4}[a['type']]
        return np.frombuffer(b, '<f4', a['count'] * k, v.get('byteOffset', 0) + a.get('byteOffset', 0)).reshape(a['count'], k)
    nos = g0['nodes']
    idn = {x.get('name'): i for i, x in enumerate(nos)}

    def globais(loc):
        G = {}
        for i, nome in enumerate(H.OSSOS):
            t, r = loc.get(idn[nome], (None, None))
            x = nos[idn[nome]]
            t = x.get('translation', [0, 0, 0]) if t is None else t
            r = x.get('rotation', [0, 0, 0, 1]) if r is None else r
            M = np.eye(4)
            M[:3, :3], M[:3, 3] = _quat_m(np.array(r) / np.linalg.norm(r)), t
            G[i] = M if H.PAI[i] < 0 else G[H.PAI[i]] @ M
        return np.array([G[i] for i in range(19)])
    G0 = globais({})
    Jv = G0[:, :3, 3]
    for fem in (False, True):
        J, P = H.esqueleto(fem)
        # direção de repouso velha de cada osso de membro, para alinhar com a nova
        A = np.tile(np.eye(3), (19, 1, 1))
        for i, nome in enumerate(H.OSSOS):
            if nome[:-2] in ('Braco', 'Antebraco', 'Coxa', 'Canela'):
                A[i] = H.alinha(J[i + 1] - J[i], Jv[i + 1] - Jv[i])
            elif nome[:-2] == 'Mao':
                A[i] = H.alinha(P[i] - J[i], Jv[i] - Jv[i - 1])
        esc = (J[13, 1] - J[15, 1]) / (Jv[13, 1] - Jv[15, 1])
        g = Glb('Resenha Jundiai: tools/blender/pessoas.py; clipes Scitizia: pessoas (CC0)')
        nos_esqueleto(g, J)
        g.g['animations'] = []
        sola = lambda Gx, Jx, i, c: [Gx[i][:3, :3] @ np.array([0, -Jx[i, 1], z]) + Gx[i][:3, 3] for z in c]
        prontos = {}

        def grava(nome, ts, rots, quad):
            if nome in ('andar', 'correr', 'agachado'):
                rots, quad = pisada.planta(rots, quad, J)
            if nome not in ('andar', 'correr', 'fugir'):  # nas passadas a perna gira depressa mesmo, e mexer nela faria o pé deslizar
                rots = amansa(rots)
            ent = g.acessor(ts.astype('f4'), limites=True)
            sam, ch = [], []
            for i in range(19):
                sam.append({'input': ent, 'output': g.acessor(rots[:, i].astype('f4')), 'interpolation': 'LINEAR'})
                ch.append({'sampler': len(sam) - 1, 'target': {'node': i, 'path': 'rotation'}})
            sam.append({'input': ent, 'output': g.acessor(quad.astype('f4')), 'interpolation': 'LINEAR'})
            ch.append({'sampler': len(sam) - 1, 'target': {'node': 0, 'path': 'translation'}})
            g.g['animations'].append({'name': nome, 'samplers': sam, 'channels': ch})

        def locais(D, antes):
            """Rotações globais -> quaternions locais, sem saltar de sinal."""
            R = np.zeros((19, 4))
            for i in range(19):
                p = H.PAI[i]
                r = _m_quat(D[i] if p < 0 else D[p].T @ D[i])
                R[i] = -r if antes is not None and r @ antes[i] < 0 else r
            return R
        for an in g0['animations']:
            canais = {}
            fim = 0
            for c in an['channels']:
                s = an['samplers'][c['sampler']]
                t = acc(s['input'])[:, 0]
                fim = max(fim, t[-1])
                canais[(c['target']['node'], c['target']['path'])] = (t, acc(s['output']), s.get('interpolation', 'LINEAR'))
            q = max(2, int(round(fim * 30)) + 1)
            ts = np.linspace(0, fim, q)
            rots, quad, guarda = np.zeros((q, 19, 4)), np.zeros((q, 3)), []
            for k, tt in enumerate(ts):
                loc = {}
                for (no, cam), (t, v, modo) in canais.items():
                    i = min(np.searchsorted(t, tt, 'right') - 1, len(t) - 1)
                    i = max(i, 0)
                    j = min(i + 1, len(t) - 1)
                    u = 0 if modo == 'STEP' or i == j else (tt - t[i]) / (t[j] - t[i])
                    a, bb = v[i], v[j]
                    if cam == 'rotation' and a @ bb < 0:
                        bb = -bb
                    e = loc.setdefault(no, [None, None])
                    if cam in ('translation', 'rotation'):
                        e[0 if cam == 'translation' else 1] = a * (1 - u) + bb * u
                G = globais({a: tuple(x) for a, x in loc.items()})
                D = np.array([G[i, :3, :3] @ G0[i, :3, :3].T @ A[i] for i in range(19)])
                N = np.tile(np.eye(4), (19, 1, 1))
                N[0, :3, 3] = J[0] + (G[0, :3, 3] - Jv[0]) * esc
                for i in range(19):
                    N[i, :3, :3] = D[i]
                    if H.PAI[i] >= 0:
                        p = H.PAI[i]
                        N[i, :3, 3] = N[p, :3, 3] + D[p] @ (J[i] - J[p])
                Dv = G.copy()
                for i in range(19):
                    Dv[i, :3, :3] = G[i, :3, :3] @ G0[i, :3, :3].T
                velho = min(p[1] for i in (15, 18) for p in sola(Dv, Jv, i, (-0.04, 0.13)))
                novo = min(p[1] for i in (15, 18) for p in sola(N, J, i, (-0.05, 0.17)))
                quad[k] = N[0, :3, 3] + [0, velho * esc - novo, 0]
                rots[k] = locais(D, rots[k - 1] if k else None)
                guarda.append(D)
            prontos[an['name']] = (ts, np.array(guarda), quad)
            grava(an['name'], ts, rots, quad)
        for nome, dur, f in clipes.feitos(fem, prontos):  # as que o pacote não tem
            q = max(2, int(round(dur * 30)) + 1)
            ts = np.linspace(0, dur, q)
            rots, quad = np.zeros((q, 19, 4)), np.zeros((q, 3))
            for k in range(q):
                D, quad[k] = f(k / (q - 1))
                rots[k] = locais(D, rots[k - 1] if k else None)
            grava(nome, ts, rots, quad)
        del g.g['meshes'], g.g['materials']
        g.salvar(os.path.join(saida, 'anim_m.glb' if fem else 'anim_h.glb'))


def main():
    saida = sys.argv[1] if len(sys.argv) > 1 else os.path.join(AQUI, '../../public/models/pessoas')
    os.makedirs(saida, exist_ok=True)
    nomes = sys.argv[2:] or list(PESSOAS)
    if len(sys.argv) < 3 or 'animacoes' in nomes:
        animacoes(saida)
        lista = os.path.join(saida, 'pessoas.txt')
        nossas = {n + '.glb' for n in PESSOAS}
        antes = open(lista, encoding='utf-8').read().splitlines() if os.path.exists(lista) else []
        with open(lista, 'w', encoding='utf-8') as f:
            f.write('# Pessoas da rua (render/Multidao): arquivo, h/m (homem/mulher) e altura (escala). Gerado por tools/blender/pessoas.py; ver CREDITOS.md\n')
            for l in antes:  # corpos trazidos por blender/scripts/auto_rig.py (como o protagonista) não estão no catálogo: ficam como estão
                if l.strip() and l[0] != '#' and l.split()[0] not in nossas:
                    f.write(l + '\n')
            for n, q in PESSOAS.items():
                f.write(f"{n}.glb {'m' if q.get('mulher') else 'h'} {q.get('altura', 1.0):.3f}\n")
    for n in nomes:
        if n != 'animacoes':
            gera(n, PESSOAS[n], saida)


if __name__ == '__main__':
    main()
