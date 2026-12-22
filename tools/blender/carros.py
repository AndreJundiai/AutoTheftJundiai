"""Carros do jogo, esculpidos no Blender por script: python tools/blender/carros.py [saida] [tipo ...]

Cada carro nasce de uma superfície lisa (perfil de lado + largura vista de cima + seção) e as peças são RECORTADAS nela:
vidros, faróis, lanternas, grade, portas e caixas de roda são contornos projetados na lataria, então seguem a curva
sem peças flutuando nem faces sobrepostas ("piscando").

Eixos do jogo: x = direita, y = cima, z = frente; origem no centro da caixa de colisão. As medidas (meia largura,
comprimento, assoalho, cintura, teto, rodas) são as de CarSpec em cpp/src/game/CarModels.cpp: mudar lá exige mudar aqui.
Saída: um .glb por tipo com 4 malhas: corpo de perto, corpo de longe, roda de perto, roda de longe.
TEXCOORD_1 = (material do shader do mundo, 1 se é pintura: o jogo multiplica pela cor do carro; -1 nas peças lisas sem pintura).
"""
import math
import os
import sys

import bpy  # noqa: F401  (precisa vir antes: é ele que registra bmesh e mathutils)
import bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from glb import Glb  # noqa: E402

LISO, LATARIA, VIDRO, FAROL, LANTERNA, PLACA_LUZ = 0, 22, 23, 24, 25, 17
# peças: (material do shader, cor, é pintura)
PECAS = {
    'pintura': (LATARIA, (255, 255, 255), 1), 'pintura_escura': (LATARIA, (120, 120, 120), 1),
    'vidro': (VIDRO, (30, 38, 46), 0), 'borracha': (LISO, (20, 20, 22), 0), 'plastico': (LISO, (38, 39, 42), 0),
    'fresta': (LATARIA, (72, 72, 74), 1), 'cromado': (LATARIA, (196, 200, 206), 0), 'grade': (LISO, (22, 23, 25), 0),
    'lente': (VIDRO, (120, 128, 138), 0), 'farol': (FAROL, (250, 246, 232), 0), 'lanterna': (LANTERNA, (168, 16, 20), 0),
    're': (LISO, (222, 222, 218), 0), 'pisca': (LISO, (232, 120, 24), 0), 'placa': (LISO, (232, 233, 230), 0), 'azul': (LISO, (28, 60, 150), 0),
    'letra': (LISO, (26, 26, 30), 0), 'poco': (LISO, (12, 12, 13), 0), 'cacamba': (LISO, (44, 45, 48), 0), 'taxi': (PLACA_LUZ, (245, 200, 20), 0),
}
NOMES = list(PECAS)
ID = {n: i for i, n in enumerate(NOMES)}


def suave(pontos, zs, sigma=0.035):
    """Perfil quebrado (z, y) com os cantos arredondados."""
    p = np.array(sorted(pontos), float)
    f = np.linspace(p[0, 0] - 0.3, p[-1, 0] + 0.3, 2400)
    y = np.interp(f, p[:, 0], p[:, 1])
    d = f[1] - f[0]
    k = np.exp(-0.5 * (np.arange(-int(4 * sigma / d), int(4 * sigma / d) + 1) * d / sigma) ** 2)
    y2 = np.convolve(np.pad(y, len(k) // 2, 'edge'), k / k.sum(), 'valid')
    return np.interp(zs, f, y2)


# ---------------- medidas e desenho de cada modelo ----------------
# topo: linha do carro vista de lado (z, y); cintura: altura do ombro da lataria; vidros: [z traseiro, z dianteiro] de cada janela
TIPOS = {
    'sedan': dict(W=0.90, L=2.25, base=-0.30, teto=0.86, rR=0.33, rX=0.80, rZ=1.40, rw=0.63,
                  topo=[(-2.25, 0.02), (-2.21, 0.20), (-2.13, 0.40), (-1.95, 0.45), (-1.48, 0.475), (-0.74, 0.80), (-0.35, 0.865), (0.10, 0.86), (0.36, 0.80), (1.08, 0.395), (1.55, 0.335), (1.95, 0.225), (2.14, 0.10), (2.22, -0.04), (2.25, -0.12)],
                  cintura=[(-2.25, 0.0), (-2.05, 0.36), (-1.4, 0.375), (0.2, 0.325), (1.1, 0.30), (1.7, 0.235), (2.1, 0.06), (2.25, -0.14)],
                  janelas=[(-1.18, -0.93), (-0.88, -0.10), (-0.02, 0.92)], portas=[(-0.98, -0.055), (-0.045, 0.98)]),
    'hatch': dict(W=0.85, L=1.95, base=-0.30, teto=0.90, rR=0.31, rX=0.76, rZ=1.25, rw=0.62,
                  topo=[(-1.95, 0.02), (-1.92, 0.25), (-1.88, 0.45), (-1.55, 0.83), (-1.2, 0.88), (-0.4, 0.905), (0.05, 0.89), (0.30, 0.82), (0.96, 0.42), (1.30, 0.355), (1.66, 0.24), (1.84, 0.10), (1.92, -0.04), (1.95, -0.12)],
                  cintura=[(-1.95, 0.0), (-1.82, 0.38), (-1.1, 0.40), (0.1, 0.335), (0.95, 0.30), (1.4, 0.235), (1.8, 0.06), (1.95, -0.14)],
                  janelas=[(-1.50, -1.08), (-1.02, -0.18), (-0.10, 0.84)], portas=[(-1.05, -0.135), (-0.125, 0.90)]),
    'picape': dict(W=0.95, L=2.55, base=-0.25, teto=1.00, rR=0.38, rX=0.85, rZ=1.65, rw=0.70,
                   topo=[(-2.55, 0.30), (-2.53, 0.44), (-0.78, 0.455), (-0.62, 0.93), (-0.45, 0.985), (0.25, 1.0), (0.56, 0.94), (1.18, 0.52), (1.55, 0.49), (2.15, 0.42), (2.40, 0.28), (2.50, 0.02), (2.55, -0.10)],
                   cintura=[(-2.55, 0.28), (-2.5, 0.41), (-0.8, 0.42), (0.2, 0.42), (1.2, 0.41), (2.0, 0.35), (2.4, 0.18), (2.55, -0.12)],
                   janelas=[(-0.50, 0.14), (0.22, 1.02)], portas=[(-0.56, 0.175), (0.185, 1.10)], cacamba=(-2.45, -0.86), trilho=False, arcoPreto=True),
    'esportivo': dict(W=0.95, L=2.20, base=-0.30, teto=0.62, rR=0.34, rX=0.84, rZ=1.35, rw=0.60,
                      topo=[(-2.20, 0.0), (-2.17, 0.16), (-2.11, 0.33), (-1.85, 0.355), (-1.45, 0.38), (-0.75, 0.57), (-0.30, 0.625), (0.05, 0.60), (0.85, 0.29), (1.35, 0.27), (1.75, 0.15), (2.02, 0.0), (2.16, -0.12), (2.20, -0.18)],
                      cintura=[(-2.20, -0.02), (-2.0, 0.28), (-1.4, 0.32), (-0.6, 0.235), (0.6, 0.215), (1.35, 0.225), (1.75, 0.09), (2.20, -0.18)],
                      janelas=[(-1.02, -0.52), (-0.46, 0.72)], portas=[(-0.52, 0.80)], aerofolio=True),
    'suv': dict(W=0.98, L=2.35, base=-0.23, teto=1.10, rR=0.40, rX=0.88, rZ=1.50, rw=0.74,
                topo=[(-2.35, 0.10), (-2.32, 0.38), (-2.26, 0.58), (-2.02, 1.02), (-1.75, 1.075), (-0.6, 1.105), (0.10, 1.09), (0.42, 1.01), (1.14, 0.58), (1.45, 0.545), (1.95, 0.44), (2.20, 0.27), (2.30, 0.02), (2.35, -0.08)],
                cintura=[(-2.35, 0.08), (-2.22, 0.50), (-1.4, 0.52), (0.1, 0.47), (1.1, 0.45), (1.75, 0.38), (2.15, 0.20), (2.35, -0.10)],
                janelas=[(-1.92, -1.18), (-1.08, -0.14), (-0.05, 1.00)], portas=[(-1.12, -0.095), (-0.085, 1.06)], trilho=True, arcoPreto=True),
    'furgao': dict(W=0.98, L=2.55, base=-0.27, teto=1.35, rR=0.36, rX=0.88, rZ=1.70, rw=0.82,
                   topo=[(-2.55, 0.10), (-2.54, 1.05), (-2.48, 1.27), (-2.2, 1.335), (0.2, 1.35), (0.95, 1.31), (1.26, 1.20), (1.86, 0.58), (2.15, 0.42), (2.38, 0.24), (2.50, 0.0), (2.55, -0.10)],
                   cintura=[(-2.55, 0.08), (-2.53, 0.42), (-1.0, 0.43), (0.8, 0.42), (1.8, 0.38), (2.2, 0.26), (2.45, 0.04), (2.55, -0.12)],
                   janelas=[(0.66, 1.66)], portas=[(0.58, 1.72)], correr=(-0.75, 0.50), alto=True),
}


class Forma:
    """Superfície lisa da lataria: seção (contorno de meia largura) em função de z."""

    def __init__(self, t):
        self.t = t
        self.z = np.linspace(-t['L'], t['L'], 1200)
        self.topo = suave(t['topo'], self.z, 0.03)
        c = suave(t['cintura'], self.z, 0.06)
        self.cintura = np.minimum(c, self.topo - 0.022)
        # vista de cima: quase reta no meio, arredondando nas pontas (mais na frente)
        q = np.zeros_like(self.z)
        fr, tr = t['L'] - 0.85, -(t['L'] - 0.55)
        q = np.where(self.z > fr, 0.20 * ((self.z - fr) / 0.85) ** 3.0, q)
        q = np.where(self.z < tr, 0.11 * ((tr - self.z) / 0.55) ** 3.0, q)
        self.larg = t['W'] * (1 - q)
        sobe = np.clip((np.abs(self.z) - (t['rZ'] + t['rR'])) / 0.35, 0, 1)
        self.fundo = t['base'] + 0.05 * sobe
        k = np.clip((self.topo - c - 0.05) / (t['teto'] - np.median(c) - 0.05), 0, 1)
        self.borda = self.larg * (0.80 * (1 - k)) + t['rw'] * k  # meia largura onde o teto (ou o capô) dobra para o lado
        self.queda = 0.022 * (1 - k) + 0.055 * k

    def em(self, campo, z):
        return float(np.interp(z, self.z, getattr(self, campo)))

    def yBorda(self, z):
        return self.em('topo', z) - self.em('queda', z)

    def secao(self, z, n):
        w, b, c, tp, e, q = (self.em(k, z) for k in ('larg', 'fundo', 'cintura', 'topo', 'borda', 'queda'))
        h = c - b
        P = [(0, b), (w * 0.80, b), (w * 0.935, b + min(0.05, h * 0.2)), (w * 0.985, b + h * 0.32), (w, b + h * 0.62), (w * 0.985, c - h * 0.10), (w * 0.945, c),
             (e + (w * 0.945 - e) * 0.45, c + (tp - q - c) * 0.55), (e, tp - q), (e * 0.86, tp - q * 0.42), (e * 0.5, tp - q * 0.10), (0, tp)]
        # pontos por trecho: mais onde a curva aperta
        N = [2, 2, 1, 2, 2, 1, 2, 2, 2, 2, 2] if n else [1, 1, 0, 1, 1, 0, 1, 1, 1, 0, 1]
        P = [np.array(p, float) for p in P]
        out = [P[0]]
        for i in range(len(P) - 1):
            if N[i] == 0:
                continue
            p0, p1, p2, p3 = P[max(i - 1, 0)], P[i], P[i + 1], P[min(i + 2, len(P) - 1)]
            if N[i] == 1:
                out.append(p2)
                continue
            m1, m2 = (p2 - p0) * 0.5, (p3 - p1) * 0.5
            d = np.linalg.norm(p2 - p1)
            for m in (m1, m2):
                l = np.linalg.norm(m)
                if l > d:
                    m *= d / l
            for s in range(1, N[i] + 1):
                u = s / N[i]
                out.append((2 * u**3 - 3 * u**2 + 1) * p1 + (u**3 - 2 * u**2 + u) * m1 + (-2 * u**3 + 3 * u**2) * p2 + (u**3 - u**2) * m2)
        return out

    def estacoes(self, n):
        """Seções mais juntas onde o perfil muda depressa."""
        g = [np.abs(np.gradient(np.gradient(v, self.z), self.z)) for v in (self.topo, self.cintura, self.larg)]
        peso = 1.0 + 0.55 * np.sqrt(np.clip(g[0] + g[1] * 0.5 + g[2], 0, 40)) + 2.5 * (np.abs(self.z) > self.t['L'] - 0.12)
        ac = np.concatenate([[0], np.cumsum(peso)])
        return np.interp(np.linspace(0, ac[-1], n), ac, np.concatenate([self.z, self.z[-1:]]))

    def malha(self, perto):
        zs = self.estacoes(66 if perto else 20)
        bm = bmesh.new()
        L = bm.faces.layers.int.new('peca')
        aneis = []
        for z in zs:
            s = self.secao(z, perto)
            meia = [bm.verts.new((p[0], p[1], z)) for p in s]
            outra = [bm.verts.new((-p[0], p[1], z)) for p in s[1:-1]]
            aneis.append(meia + outra[::-1])
        m = len(aneis[0])
        for a, b in zip(aneis, aneis[1:]):
            for i in range(m):
                bm.faces.new((a[i], a[(i + 1) % m], b[(i + 1) % m], b[i]))
        for anel, inv in ((aneis[0], False), (aneis[-1], True)):  # tampas: tiras entre os dois lados
            h = (m + 2) // 2
            for i in range(h - 1):
                e, d = anel[i], anel[i + 1]
                e2, d2 = anel[(m - i) % m], anel[m - i - 1]
                vs = []
                for v in (e, d, d2, e2):
                    if v not in vs:
                        vs.append(v)
                if len(vs) > 2:
                    bm.faces.new(vs)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        for f in bm.faces:
            f[L] = ID['pintura']
        return bm, L


# ---------------- recortes na superfície ----------------
def dentro(p, poli):
    x, y = p
    r = False
    j = len(poli) - 1
    for i in range(len(poli)):
        (xi, yi), (xj, yj) = poli[i], poli[j]
        if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi) + xi:
            r = not r
        j = i
    return r


def arredonda(poli, r, n=3):
    """Cantos arredondados (raio máximo r)."""
    P = [np.array(p, float) for p in poli]
    out = []
    for i, p in enumerate(P):
        a, b = P[i - 1] - p, P[(i + 1) % len(P)] - p
        la, lb = np.linalg.norm(a), np.linalg.norm(b)
        k = min(r, la * 0.45, lb * 0.45)
        a, b = p + a / la * k, p + b / lb * k
        for s in range(n + 1):
            u = s / n
            out.append(tuple((1 - u) ** 2 * a + 2 * u * (1 - u) * p + u * u * b))
    return out


def encolhe(poli, d):
    """Contorno paralelo, d metros para dentro."""
    P = [np.array(p, float) for p in poli]
    area = sum(P[i - 1][0] * P[i][1] - P[i][0] * P[i - 1][1] for i in range(len(P)))
    s = 1 if area > 0 else -1
    out = []
    for i, p in enumerate(P):
        a, b = p - P[i - 1], P[(i + 1) % len(P)] - p
        na, nb = np.array([-a[1], a[0]]) / (np.linalg.norm(a) + 1e-9), np.array([-b[1], b[0]]) / (np.linalg.norm(b) + 1e-9)
        m = na + nb
        m = m / max(np.dot(m, m) / 2, 0.35)
        out.append(tuple(p + s * m * d))
    return out


class Recorte:
    def __init__(self, bm, camada):
        self.bm, self.L = bm, camada

    def corta(self, poli, eixos, filtro):
        """Marca o contorno na malha, projetado no plano `eixos` (ex.: (2, 1) = visto de lado); devolve as faces de dentro."""
        u, v = eixos
        w = 3 - u - v
        P = [tuple(p) for p in poli]
        for i in range(len(P)):
            a, b = P[i - 1], P[i]
            d = (b[0] - a[0], b[1] - a[1])
            if math.hypot(*d) < 1e-5:
                continue
            n = Vector((0, 0, 0))
            n[u], n[v] = -d[1], d[0]
            c = Vector((0, 0, 0))
            c[u], c[v] = a
            lo, hi = (min(a[0], b[0]) - 1e-4, min(a[1], b[1]) - 1e-4), (max(a[0], b[0]) + 1e-4, max(a[1], b[1]) + 1e-4)
            fs = []
            for f in self.bm.faces:
                us, vs = [q.co[u] for q in f.verts], [q.co[v] for q in f.verts]
                if min(us) <= hi[0] and max(us) >= lo[0] and min(vs) <= hi[1] and max(vs) >= lo[1] and filtro(f):
                    fs.append(f)
            if not fs:
                continue
            geo = set(fs)
            for f in fs:
                geo.update(f.edges)
                geo.update(f.verts)
            bmesh.ops.bisect_plane(self.bm, geom=list(geo), dist=1e-5, plane_co=c, plane_no=n.normalized())
        self.bm.normal_update()
        return [f for f in self.bm.faces if filtro(f) and dentro((f.calc_center_median()[u], f.calc_center_median()[v]), P)]

    def pinta(self, faces, peca):
        for f in faces:
            f[self.L] = ID[peca]

    def embute(self, faces, peca, moldura='borracha', aba=0.012, fundo=0.006):
        """Vidro ou farol: a área afunda um pouco e ganha moldura em volta."""
        if not faces:
            return []
        self.pinta(faces, peca)
        r = bmesh.ops.inset_region(self.bm, faces=faces, thickness=aba, depth=-fundo, use_even_offset=True, use_boundary=True)
        self.pinta(r['faces'], moldura)
        return faces


# ---------------- peças soltas ----------------
def caixa(bm, L, c, h, peca, bisel=0.0, giroY=0.0, segs=2):
    r = bmesh.ops.create_cube(bm, size=1.0)
    vs = r['verts']
    for v in vs:
        v.co = Vector((v.co.x * 2 * h[0], v.co.y * 2 * h[1], v.co.z * 2 * h[2]))
    fs = {f for v in vs for f in v.link_faces}
    if bisel > 0:
        es = {e for f in fs for e in f.edges}
        r = bmesh.ops.bevel(bm, geom=list(es), offset=bisel, segments=segs, affect='EDGES', profile=0.5, clamp_overlap=True)
        vs = list({v for f in bm.faces if f.is_valid and (f in fs or f in set(r['faces'])) for v in f.verts})
        fs = {f for v in vs for f in v.link_faces}
    cy, sy = math.cos(giroY), math.sin(giroY)
    for v in vs:
        x, y, z = v.co
        v.co = Vector((c[0] + x * cy + z * sy, c[1] + y, c[2] - x * sy + z * cy))
    for f in fs:
        f[L] = ID[peca]
    return fs


def tubo(bm, L, pts, raio, peca, n=6):
    aneis = []
    for i, p in enumerate(pts):
        d = (Vector(pts[min(i + 1, len(pts) - 1)]) - Vector(pts[max(i - 1, 0)])).normalized()
        a = d.orthogonal().normalized()
        b = d.cross(a)
        aneis.append([bm.verts.new(Vector(p) + (a * math.cos(6.28318 * k / n) + b * math.sin(6.28318 * k / n)) * raio) for k in range(n)])
    for a, b in zip(aneis, aneis[1:]):
        for k in range(n):
            f = bm.faces.new((a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]))
            f[L] = ID[peca]
    for a, inv in ((aneis[0], True), (aneis[-1], False)):
        f = bm.faces.new(a[::-1] if inv else a)
        f[L] = ID[peca]


def corpo(nome, perto):
    t = TIPOS['sedan' if nome == 'taxi' else nome]
    F = Forma(t)
    bm, L = F.malha(perto)
    base = bm.copy()  # superfície lisa: dela saem as normais finais
    R = Recorte(bm, L)
    W, C, cy = t['W'], t['L'], t['base'] + 0.08
    lado = lambda s: (lambda f: f.normal.x * s > 0.25 and f.calc_center_median().x * s > W * 0.3)
    frente = lambda f: f.normal.z > 0.12 and f.calc_center_median().z > 0
    tras = lambda f: f.normal.z < -0.12 and f.calc_center_median().z < 0
    arred = 4 if perto else 1

    # saia de plástico embaixo (para-choques e soleira)
    y0 = t['base'] + (0.13 if t.get('arcoPreto') else 0.075)
    if perto:
        faixa = [(-C - 0.1, -2), (C + 0.1, -2), (C + 0.1, y0), (-C - 0.1, y0)]
        R.pinta(R.corta(faixa, (2, 1), lambda f: True), 'plastico')

    # vidros laterais
    for s in (1, -1):
        for a, b in t['janelas']:
            cima, baixo = [], []
            for z in np.linspace(a, b, 9 if perto else 5):
                y1, yb = F.yBorda(z) - 0.042, F.em('cintura', z) + 0.028
                baixo.append((z, yb))
                cima.append((z, max(y1, yb + 0.012)))
            R.embute(R.corta(arredonda(baixo + cima[::-1], 0.035, 2) if perto else baixo + cima[::-1], (2, 1), lado(s)), 'vidro', aba=0.014 if perto else 0.02)

    # para-brisa e vidro de trás (vistos de frente/trás; a coluna acompanha a dobra do teto)
    zs = F.z
    teto = t['teto']

    def parabrisa(frontal, inicio, fim, filtro):
        m = (zs > min(inicio, fim)) & (zs < max(inicio, fim))
        z, y, e = zs[m], F.topo[m], F.borda[m]
        o = np.argsort(y)
        y, e = y[o], e[o]
        ys = np.linspace(y[0] + 0.035, min(y[-1], teto - 0.035), 8 if perto else 4)
        xs = np.interp(ys, y, e) - 0.055
        poli = [(x, yy) for x, yy in zip(xs, ys)] + [(-x, yy) for x, yy in zip(xs[::-1], ys[::-1])]
        poli = arredonda(poli, 0.05, 2) if perto else poli
        fs = R.corta(poli, (0, 1), lambda f: filtro(f) and min(inicio, fim) - 0.1 < f.calc_center_median().z < max(inicio, fim) + 0.1 and f.normal.y > 0.02)
        R.embute(fs, 'vidro', aba=0.016)

    T = sorted(t['topo'])
    ys = [p[1] for p in T]
    iT = int(np.argmax(ys))
    # para-brisa: do teto (primeiro ponto depois do mais alto que já desceu) até a base do capô
    ini = next(p[0] for p in T[iT + 1:] if p[1] < teto - 0.02)
    pb = max(((T[i][1] - T[i + 1][1]) / (T[i + 1][0] - T[i][0]) * min(T[i][1] - T[i + 1][1], 0.3), i) for i in range(iT, len(T) - 1) if T[i + 1][1] > F.em('cintura', T[i + 1][0]) - 0.0 and T[i + 1][0] < C - 0.45)[1]
    parabrisa(True, T[pb][0] - 0.02, T[pb + 1][0], frente)
    if not t.get('alto'):
        va = max(((T[i + 1][1] - T[i][1]) * (T[i][1] > F.em('cintura', T[i][0]) - 0.02), i) for i in range(0, iT))[1]
        parabrisa(False, T[va + 1][0] + 0.02, T[va][0], tras)
    else:  # furgão: duas janelas nas portas de trás
        for s in (1, -1):
            R.embute(R.corta(arredonda([(s * 0.08, 0.55), (s * 0.66, 0.55), (s * 0.62, 1.05), (s * 0.08, 1.05)], 0.05, 2), (0, 1), tras), 'vidro')

    # faróis, grade, placa, lanternas
    esp = nome == 'esportivo'
    alto = t['teto'] > 0.95
    yf = float(np.interp(C - 0.17, zs, F.topo))
    yF = min(yf - 0.02, F.em('cintura', C - 0.17) + 0.04)
    hF = 0.10 if esp else 0.17 if alto else 0.135
    for s in (1, -1):
        g = [(s * W * 0.50, yF - hF * 0.95), (s * W * 0.80, yF - hF * 0.80), (s * W * 0.99, yF - hF * 0.15), (s * W * 0.99, yF + hF * 0.30), (s * W * 0.52, yF - hF * 0.20)]
        fs = R.corta(arredonda(g, 0.03, 2) if perto else g, (0, 1), frente)
        if perto:
            R.embute(fs, 'lente', 'fresta', 0.007, 0.004)
            c = (W * 0.70, yF - hF * 0.42)
            for cx, r in ((c[0], hF * 0.27), (c[0] - W * 0.105, hF * 0.20)):
                circ = [(s * cx + r * math.cos(a), c[1] - (c[0] - cx) * 0.18 + r * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 10, endpoint=False)]
                R.pinta(R.corta(circ, (0, 1), lambda f: frente(f) and f[L] == ID['lente']), 'farol')
        else:
            R.pinta(fs, 'farol')
    yb = t['base']
    gL = 0.46 * W
    grade = [(-gL, yF - hF * 0.78), (-gL * 0.86, yF - hF * 1.75), (gL * 0.86, yF - hF * 1.75), (gL, yF - hF * 0.78)]
    if esp:
        grade = [(-gL * 1.1, yb + 0.19), (-gL * 1.25, yb + 0.085), (gL * 1.25, yb + 0.085), (gL * 1.1, yb + 0.19)]
    fs = R.corta(arredonda(grade, 0.03, 2) if perto else grade, (0, 1), frente)
    if perto:
        R.embute(fs, 'grade', 'cromado' if not esp else 'fresta', 0.010, 0.012)
        y1, y2 = grade[1][1], grade[0][1]
        for k in range(1, 5):
            y = y1 + (y2 - y1) * k / 5
            R.pinta(R.corta([(-gL * 1.3, y - 0.004), (gL * 1.3, y - 0.004), (gL * 1.3, y + 0.004), (-gL * 1.3, y + 0.004)], (0, 1), lambda f: frente(f) and f[L] == ID['grade']), 'cromado' if not esp else 'plastico')
        # entrada de ar de baixo e faróis de neblina
        if not esp:
            R.embute(R.corta(arredonda([(-gL * 1.05, yb + 0.155), (-gL * 1.15, yb + 0.07), (gL * 1.15, yb + 0.07), (gL * 1.05, yb + 0.155)], 0.02, 2), (0, 1), frente), 'grade', 'fresta', 0.006, 0.012)
        for s in (1, -1):
            R.embute(R.corta(arredonda([(s * W * 0.62, yb + 0.10), (s * W * 0.78, yb + 0.11), (s * W * 0.76, yb + 0.175), (s * W * 0.62, yb + 0.16)], 0.015, 2), (0, 1), frente), 're', 'grade', 0.012, 0.010)
    else:
        R.pinta(fs, 'grade')
    # lanternas
    yR = F.em('cintura', -C + 0.12) + 0.02
    hR = 0.44 if t.get('alto') else 0.30 if nome in ('suv', 'picape', 'hatch') else 0.15
    yR = min(yR, yb + 0.72)
    for s in (1, -1):
        if hR > 0.25:
            g = [(s * W * 0.74, yR + 0.03), (s * W * 0.70, yR - hR * 0.9), (s * W * 0.99, yR - hR), (s * W * 0.99, yR + 0.05)]
        else:
            g = [(s * W * 0.40, yR - 0.01), (s * W * 0.46, yR - hR * 0.75), (s * W * 0.99, yR - hR), (s * W * 0.99, yR + 0.02)]
        fs = R.corta(arredonda(g, 0.025, 2) if perto else g, (0, 1), lambda f: tras(f) and f.calc_center_median().z < -C + 0.7)
        if perto:
            R.embute(fs, 'lanterna', 'fresta', 0.007, 0.004)
            meio = yR - hR * 0.62
            R.pinta(R.corta([(s * W * 0.2, meio - 0.022), (s * W * 1.1, meio - 0.022), (s * W * 1.1, meio + 0.022), (s * W * 0.2, meio + 0.022)], (0, 1), lambda f: tras(f) and f[L] == ID['lanterna'] and abs(f.calc_center_median().x) < W * 0.86), 're')
        else:
            R.pinta(fs, 'lanterna')

    if perto:
        def fresta(poli, eixos, filtro, e=0.009):
            d = R.corta(poli, eixos, filtro)
            R.corta(encolhe(poli, e), eixos, filtro)
            Q = encolhe(poli, e)
            u, v = eixos
            for f in bm.faces:
                if f[L] in (ID['pintura'], ID['plastico']) and filtro(f):
                    c = f.calc_center_median()
                    p = (c[u], c[v])
                    if dentro(p, poli) and not dentro(p, Q):
                        f[L] = ID['fresta']
            del d

        # portas: da soleira até o teto, em volta dos vidros
        for s in (1, -1):
            for a, b in t['portas']:
                def cima(z):
                    return F.yBorda(z) - 0.018
                za = a
                embaixo = t['base'] + 0.115
                corte = t['rR'] + 0.085
                p = [(b, embaixo), (b, max(F.em('cintura', b), embaixo + 0.1))]
                p += [(z, cima(z)) for z in np.linspace(b, a, 9)[1:-1] if cima(z) > F.em('cintura', z) + 0.03]
                p += [(za, cima(za) if cima(za) > F.em('cintura', za) + 0.03 else F.em('cintura', za) + 0.01), (za, embaixo)]
                # a porta de trás contorna a caixa da roda
                if za < -t['rZ'] + corte:
                    circ = []
                    for ang in np.linspace(0, math.pi / 2, 7):
                        circ.append((-t['rZ'] + corte * math.cos(ang), cy + corte * math.sin(ang)))
                    circ = [c for c in circ if c[0] > za and c[1] > embaixo]
                    zE = math.sqrt(max(corte**2 - (embaixo - cy) ** 2, 0)) - t['rZ']
                    yE = cy + math.sqrt(max(corte**2 - (za + t['rZ']) ** 2, 0))
                    p = p[:-1] + [(za, yE)] + circ[::-1] + [(zE, embaixo)]
                fresta(p, (2, 1), lado(s))
                zm = a + 0.13 if b > 0 or len(t['portas']) == 1 else a + 0.12
                ym = F.em('cintura', zm) - 0.075
                x = F.em('larg', zm) * 0.985
                caixa(bm, L, (s * (x + 0.012), ym, zm + 0.02), (0.014, 0.014, 0.085), 'cromado' if nome in ('sedan', 'suv', 'taxi') else 'pintura_escura', 0.010)
            if t.get('correr'):  # furgão: porta de correr e trilho
                a, b = t['correr']
                fresta([(a, t['base'] + 0.13), (b, t['base'] + 0.13), (b, 1.16), (a, 1.16)], (2, 1), lado(s))
                tubo(bm, L, [(s * F.em('larg', a) * 0.985, 0.34, a - 0.05), (s * F.em('larg', a) * 0.985, 0.34, a - 1.2)], 0.013, 'plastico', 5)
        # capô e tampa do porta-malas
        zc = T[pb + 1][0] + 0.02
        cima = lambda f: f.normal.y > 0.35 and f[L] == ID['pintura']
        zf = C - 0.30
        fresta([(-F.em('borda', zc) * 0.93, zc), (F.em('borda', zc) * 0.93, zc), (F.em('borda', zf) * 0.95, zf), (-F.em('borda', zf) * 0.95, zf)], (0, 2), cima)
        if nome in ('sedan', 'taxi', 'esportivo'):
            za, zb = T[va][0] - 0.03, -C + 0.14
            fresta([(-F.em('borda', za) * 0.93, za), (F.em('borda', za) * 0.93, za), (F.em('borda', zb) * 0.95, zb), (-F.em('borda', zb) * 0.95, zb)], (0, 2), cima)
        elif t.get('alto'):
            for s in (1, -1):
                fresta([(s * 0.004, yb + 0.14), (s * 0.80, yb + 0.14), (s * 0.76, 1.20), (s * 0.004, 1.20)], (0, 1), tras)
        elif nome != 'picape':
            fresta([(-W * 0.68, yb + 0.22), (W * 0.68, yb + 0.22), (W * 0.62, teto - 0.10), (-W * 0.62, teto - 0.10)], (0, 1), tras)

    # caçamba aberta da picape
    if t.get('cacamba'):
        a, b = t['cacamba']
        wi = W * 0.80
        fs = R.corta([(-wi, a), (wi, a), (wi, b), (-wi, b)], (0, 2), lambda f: f.normal.y > 0.4 and f.calc_center_median().z < b + 0.2)
        fundo = t['base'] + 0.27
        r = bmesh.ops.extrude_face_region(bm, geom=fs)
        nv = [g for g in r['geom'] if isinstance(g, bmesh.types.BMVert)]
        nf = [g for g in r['geom'] if isinstance(g, bmesh.types.BMFace)]
        bmesh.ops.delete(bm, geom=[f for f in fs if f.is_valid], context='FACES')
        for v in nv:
            v.co.y = fundo
        for v in nv:
            for f in v.link_faces:
                f[L] = ID['cacamba']
        R.pinta(nf, 'cacamba')
        if perto:
            for x in np.linspace(-0.6, 0.6, 7):  # frisos do piso
                caixa(bm, L, (x, fundo + 0.008, (a + b) / 2), (0.022, 0.008, (b - a) / 2 - 0.04), 'cacamba')
            for s in (1, -1):
                tubo(bm, L, [(s * 0.60, F.em('topo', b) - 0.02, b + 0.05), (s * 0.60, t['teto'] - 0.10, b + 0.10)], 0.022, 'plastico')
            tubo(bm, L, [(-0.60, t['teto'] - 0.10, b + 0.10), (0.60, t['teto'] - 0.10, b + 0.10)], 0.022, 'plastico')

    # caixas de roda
    n = 22 if perto else 9
    for s in (1, -1):
        for zr in (t['rZ'], -t['rZ']):
            r0 = t['rR'] + 0.055
            meio = lambda f, s=s: f.calc_center_median().x * s > W * 0.52
            circ = lambda r: [(zr + r * math.cos(a), cy + r * math.sin(a)) for a in np.linspace(0, 2 * math.pi, n, endpoint=False)]
            if perto and t.get('arcoPreto'):
                R.pinta([f for f in R.corta(circ(r0 + 0.045), (2, 1), meio) if f.normal.x * s > 0.1], 'plastico')
            fora = R.corta(circ(r0), (2, 1), meio)
            bmesh.ops.delete(bm, geom=fora, context='FACES')
            borda = [e for e in bm.edges if e.is_boundary and all(abs(math.hypot(v.co.z - zr, v.co.y - cy) - r0) < 0.03 and v.co.x * s > W * 0.4 for v in e.verts)]
            r = bmesh.ops.extrude_edge_only(bm, edges=borda)
            vs = [g for g in r['geom'] if isinstance(g, bmesh.types.BMVert)]
            for v in vs:
                v.co.x = s * W * 0.50
            for g in r['geom']:
                if isinstance(g, bmesh.types.BMFace):
                    g[L] = ID['poco']
            es = [e for e in bm.edges if e.is_boundary and all(abs(v.co.x - s * W * 0.50) < 1e-5 for v in e.verts)]
            if es:
                r = bmesh.ops.contextual_create(bm, geom=es)
                R.pinta(r['faces'], 'poco')

    # retrovisores
    zm = t['janelas'][-1][1] - 0.10
    ym = F.em('cintura', zm) + 0.085
    xm = F.em('larg', zm)
    for s in (1, -1):
        if perto:
            caixa(bm, L, (s * (xm + 0.085), ym, zm), (0.095, 0.062, 0.045), 'pintura', 0.035, s * 0.12, 3)
            caixa(bm, L, (s * (xm + 0.09), ym, zm - 0.043), (0.078, 0.047, 0.006), 'vidro', 0.004, s * 0.12, 1)
            tubo(bm, L, [(s * (xm - 0.06), ym - 0.05, zm + 0.01), (s * (xm + 0.03), ym - 0.035, zm + 0.005)], 0.016, 'plastico', 5)
        else:
            caixa(bm, L, (s * (xm + 0.07), ym, zm), (0.08, 0.055, 0.04), 'pintura')

    if perto:
        arv = BVHTree.FromBMesh(base)

        def na_ponta(y, s):
            h = arv.ray_cast(Vector((0, y, s * 4)), Vector((0, 0, -s)))
            return h[0].z if h[0] else s * C
        for s, y in ((1, yb + 0.215 if not esp else yb + 0.05), (-1, yb + (0.42 if nome in ('hatch', 'suv', 'furgao') else 0.30))):  # placas (padrão Mercosul, sem número real)
            if s > 0 and not esp:
                y = min(y, yF - hF * 1.75 - 0.01)
            z = na_ponta(y, s) + s * 0.012
            caixa(bm, L, (0, y, z), (0.20, 0.065, 0.006), 'placa', 0.003, 0, 1)
            caixa(bm, L, (0, y + 0.050, z + s * 0.0045), (0.196, 0.013, 0.004), 'azul')
            for k in range(7):
                caixa(bm, L, (-0.150 + 0.050 * k, y - 0.012, z + s * 0.0045), (0.015, 0.028 if k not in (3, 5) else 0.024, 0.004), 'letra')
        # limpadores, antena, escapamento
        zl = T[pb + 1][0]
        for x0, x1 in ((0.52, 0.02), (-0.05, -0.50)):
            pts = []
            for u in np.linspace(0, 1, 4):
                x, z = x0 + (x1 - x0) * u, zl - 0.05 - 0.07 * u
                h = arv.ray_cast(Vector((x, 3, z)), Vector((0, -1, 0)))
                pts.append((x, (h[0].y if h[0] else F.em('topo', z)) + 0.010, z))
            tubo(bm, L, pts, 0.007, 'plastico', 4)
        zt = next((p[0] for p in T if p[1] > teto - 0.06), -0.5) + 0.15
        caixa(bm, L, (0, F.em('topo', zt) + 0.022, zt), (0.010, 0.018, 0.045), 'pintura_escura', 0.009)
        for s in ((1, -1) if esp else (1,)):
            tubo(bm, L, [(s * W * 0.55, yb + 0.03, -C + 0.10), (s * W * 0.55, yb + 0.03, -C - 0.015)], 0.034, 'cromado', 9)
        if t.get('trilho'):
            for s in (1, -1):
                zs2 = np.linspace(-1.75, 0.05, 7)
                pts = [(s * (F.em('borda', z) * 0.94), F.em('topo', z) + (0.045 if 0 < i < 6 else -0.01), z) for i, z in enumerate(zs2)]
                tubo(bm, L, pts, 0.017, 'cromado', 6)
    if t.get('aerofolio'):
        y = F.em('topo', -C + 0.2)
        caixa(bm, L, (0, y + 0.115, -C + 0.17), (W * 0.78, 0.013, 0.10), 'pintura', 0.010 if perto else 0)
        for s in (1, -1):
            caixa(bm, L, (s * W * 0.55, y + 0.05, -C + 0.19), (0.013, 0.060, 0.050), 'pintura')
    if nome == 'taxi':
        caixa(bm, L, (0, teto + 0.075, -0.15), (0.30, 0.075, 0.105), 'taxi', 0.030 if perto else 0)
        caixa(bm, L, (0, teto + 0.004, -0.15), (0.20, 0.012, 0.08), 'plastico')
    return bm, base, L


def roda(raio, larg, perto, esporte):
    """Roda com o eixo em Y: pneu de ombro redondo, aro fundo e raios."""
    bm = bmesh.new()
    L = bm.faces.layers.int.new('peca')
    n = 28 if perto else 12
    h = larg / 2
    aro = raio * 0.68
    # perfil (raio, y): de um lado ao outro
    P = [(aro, h * 0.80), (raio * 0.80, h * 0.98), (raio * 0.93, h * 0.92), (raio * 0.99, h * 0.66), (raio, h * 0.3)] if perto else [(aro, h * 0.85), (raio * 0.95, h * 0.95), (raio, h * 0.55)]
    P = P + [(r, -y) for r, y in P[::-1]]
    aneis = [[bm.verts.new((r * math.cos(2 * math.pi * k / n), y, r * math.sin(2 * math.pi * k / n))) for k in range(n)] for r, y in P]

    def liga(a, b, peca):
        for k in range(n):
            f = bm.faces.new((a[k], b[k], b[(k + 1) % n], a[(k + 1) % n]))
            f[L] = ID[peca]
    for a, b in zip(aneis, aneis[1:]):
        liga(a, b, 'borracha')
    for s, ext in ((1, aneis[0]), (-1, aneis[-1])):
        anel = lambda r, y: [bm.verts.new((r * math.cos(2 * math.pi * k / n), s * y, r * math.sin(2 * math.pi * k / n))) for k in range(n)]
        a1, a2 = anel(aro * 0.93, h * 0.84), anel(aro * 0.90, h * 0.45)
        liga(ext, a1, 'cromado')
        liga(a1, a2, 'cromado')
        c = bm.verts.new((0, s * h * 0.42, 0))
        for k in range(n):  # fundo escuro (disco de freio)
            f = bm.faces.new((a2[k], c, a2[(k + 1) % n]))
            f[L] = ID['poco']
        if perto:
            nr = 5 if not esporte else 10
            for k in range(nr):  # raios: duplos no carro comum, finos no esportivo
                a = 2 * math.pi * k / nr
                for d in ((-0.13, 0.13) if not esporte else (0,)):
                    q = []
                    for r, w, y in ((aro * 0.16, 0.030, 0.80), (aro * 0.94, 0.022 if not esporte else 0.018, 0.80)):
                        ca, sa = math.cos(a + d * (r / aro)), math.sin(a + d * (r / aro))
                        for lado in (-1, 1):
                            for yy, folga in ((y, 0.75), (y - 0.26, 1.0)):
                                q.append(bm.verts.new((r * ca - lado * w * folga * sa, s * h * yy, r * sa + lado * w * folga * ca)))
                    # q: [int -cima, int -baixo, int +cima, int +baixo, ext ...]
                    for ids in ((0, 2, 6, 4), (0, 4, 5, 1), (2, 3, 7, 6)):
                        f = bm.faces.new([q[i] for i in ids])
                        f[L] = ID['cromado']
            m = 10
            c1 = [bm.verts.new((aro * 0.20 * math.cos(2 * math.pi * k / m), s * h * 0.84, aro * 0.20 * math.sin(2 * math.pi * k / m))) for k in range(m)]
            c0 = [bm.verts.new((aro * 0.24 * math.cos(2 * math.pi * k / m), s * h * 0.60, aro * 0.24 * math.sin(2 * math.pi * k / m))) for k in range(m)]
            f = bm.faces.new(c1)
            f[L] = ID['plastico']
            for k in range(m):
                f = bm.faces.new((c0[k], c1[k], c1[(k + 1) % m], c0[(k + 1) % m]))
                f[L] = ID['cromado']
        else:
            c1 = [bm.verts.new((aro * 0.62 * math.cos(2 * math.pi * k / 10), s * h * 0.72, aro * 0.62 * math.sin(2 * math.pi * k / 10))) for k in range(10)]
            f = bm.faces.new(c1)
            f[L] = ID['cromado']
    # para fora (as peças do aro são cascas abertas: a orientação sai do lado em que estão)
    bm.normal_update()
    for f in bm.faces:
        c = f.calc_center_median()
        r = math.hypot(c.x, c.z)
        if f[L] == ID['borracha']:
            fora = Vector((c.x / r, 0, c.z / r)) * (r - aro * 1.05) + Vector((0, c.y * 0.8, 0))
        else:
            fora = Vector((0, 1 if c.y > 0 else -1, 0))
            if abs(f.normal.y) < 0.2:
                eixo = Vector((c.x, 0, c.z)) / max(r, 1e-6)
                fora = -eixo if len(f.verts) == 4 and r > aro * 0.85 else eixo if r < aro * 0.25 else None
        if fora is not None and f.normal.dot(fora) < 0:
            f.normal_flip()
    return bm, L


# ---------------- normais, oclusão e saída ----------------
def finaliza(bm, L, base=None, angulo=38, ao=True, chao=None):
    bmesh.ops.triangulate(bm, faces=bm.faces, quad_method='BEAUTY')
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=2e-4)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.normal_update()
    bm.verts.index_update()
    lisa = arvLisa = None
    if base:
        bmesh.ops.triangulate(base, faces=base.faces)
        base.normal_update()
        base.verts.ensure_lookup_table()
        base.faces.ensure_lookup_table()
        arvLisa = BVHTree.FromBMesh(base)
        cosA = math.cos(math.radians(50))

        def lisa(p, nf):
            q, n, i, d = arvLisa.find_nearest(p)
            if q is None or d > 0.014 or n.dot(nf) < 0.80:
                return None
            f = base.faces[i]
            a, b, c = (v.co for v in f.verts)
            A = (b - a).cross(c - a).length + 1e-12
            w = ((b - q).cross(c - q).length / A, (c - q).cross(a - q).length / A, (a - q).cross(b - q).length / A)
            r = Vector((0, 0, 0))
            for v, k in zip(f.verts, w):
                s = Vector((0, 0, 0))
                for g in v.link_faces:
                    if g.normal.dot(f.normal) > cosA:
                        s += g.normal * g.calc_area()
                r += s.normalized() * k
            return r.normalized()
    cosL = math.cos(math.radians(angulo))
    arv = BVHTree.FromBMesh(bm)
    pos, nor, cor, inf, idx, mapa = [], [], [], [], [], {}
    # direções da oclusão: metade de cima da esfera, fixas
    dirs = []
    for k in range(28):
        y = (k + 0.5) / 28 * 1.5 - 0.5
        a = k * 2.399963
        r = math.sqrt(max(0, 1 - y * y))
        dirs.append(Vector((r * math.cos(a), y, r * math.sin(a))))
    cacheAO = {}
    for f in bm.faces:
        tri = []
        mat, c, pint = PECAS[NOMES[f[L]]]
        for l in f.loops:
            v = l.vert
            n = lisa(v.co, f.normal) if lisa else None
            if n is None:
                s = Vector((0, 0, 0))
                for g in v.link_faces:
                    if g.normal.dot(f.normal) > cosL:
                        s += g.normal * g.calc_area()
                n = s.normalized() if s.length > 0 else f.normal
            k = 1.0
            if ao:
                ch = (v.index, round(n.x, 1), round(n.y, 1), round(n.z, 1))
                if ch not in cacheAO:
                    livre = tot = 0.0
                    o = v.co + n * 0.012 + f.normal * 0.004
                    for d in dirs:
                        w = d.dot(n)
                        if w <= 0.05:
                            continue
                        tot += w
                        if chao is not None and d.y < 0 and (o.y - chao) / -d.y < 0.9:
                            livre += w * 0.45  # o asfalto devolve um pouco de luz
                        elif arv.ray_cast(o, d, 0.7)[0] is None:
                            livre += w
                    cacheAO[ch] = 0.45 + 0.55 * (livre / tot if tot else 1)
                k = cacheAO[ch]
            chv = (v.index, round(n.x, 2), round(n.y, 2), round(n.z, 2), f[L])
            if chv not in mapa:
                mapa[chv] = len(pos)
                pos.append(v.co[:])
                nor.append(n[:])
                cor.append([int(min(255, q * k)) for q in c] + [255])
                inf.append((mat, pint if mat else -1))
            tri.append(mapa[chv])
        if len(set(tri)) == 3:
            idx.append(tri)
    a = {'POSITION': np.array(pos, 'f4'), 'NORMAL': np.array(nor, 'f4'), 'COLOR_0': np.array(cor, 'u1'), 'TEXCOORD_1': np.array(inf, 'f4')}
    return a, np.array(idx)


def main():
    saida = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '../../cpp/data/models/carros')
    os.makedirs(saida, exist_ok=True)
    for nome in sys.argv[2:] or ['sedan', 'hatch', 'picape', 'taxi', 'esportivo', 'suv', 'furgao']:
        t = TIPOS['sedan' if nome == 'taxi' else nome]
        g = Glb('Auto Theft Jundiai: tools/blender/carros.py')
        g.material('carro')
        conta = []
        for perto in (True, False):
            bm, base, L = corpo(nome, perto)
            a, i = finaliza(bm, L, base, ao=True, chao=t['base'] - 0.25)
            conta.append(len(i))
            g.no(True, mesh=g.malha('corpo_perto' if perto else 'corpo_longe', a, i))
        for perto in (True, False):
            bm, L = roda(t['rR'], 0.22, perto, nome == 'esportivo')
            a, i = finaliza(bm, L, None, 32, ao=False)
            conta.append(len(i))
            g.no(True, mesh=g.malha('roda_perto' if perto else 'roda_longe', a, i))
        arq = os.path.join(saida, nome + '.glb')
        g.salvar(arq)
        print(f'{nome}: triângulos corpo {conta[0]}/{conta[1]} roda {conta[2]}/{conta[3]} · {os.path.getsize(arq) // 1024} KB', flush=True)


if __name__ == '__main__':
    main()
