"""Mobiliário urbano feito no Blender por script: python tools/blender/mobiliario.py [saida] [peças...]

PECAS_RUA (uma por arquivo, malhas `perto` e `longe`): bancos, lixeira, orelhão, hidrante, placas, bueiro, boca de lobo, lombada, rampa de
acessibilidade, jardineira, bicicletário, bomba de gasolina e totem do posto, e as que se quebram: caixa, barris, cone, tábua e caco. Desenhos genéricos, sem marca de empresa nenhuma.
Origem no chão; a frente (+z) olha para a rua (placas: para quem chega). O jogo as junta na malha do bloco (cpp/src/map/Mobiliario).

semaforo.glb: poste com braço sobre a pista, foco de três luzes para os carros e foco de pedestre. Cinco malhas: poste (com as lentes
apagadas), lente verde, lente amarela, lente vermelha e o poste simples de longe. Origem no pé do poste; a frente (+z) olha para quem chega; o braço vai para -x (o meio da pista).
"""
import math
import os
import sys

import bpy  # noqa: F401
import bmesh

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import carros as C  # noqa: E402
from glb import Glb  # noqa: E402

ACESO = 0.45  # LISO + peça 9: o shader mostra a cor cheia de dia e de noite
C.PECAS.update({'aco': (C.LATARIA, (128, 132, 138), 0), 'caixa_sinal': (C.LISO, (30, 32, 30), 0), 'amarelo_sinal': (C.LISO, (226, 178, 30), 0),
                'verde_off': (C.LISO, (18, 52, 34), 0), 'ambar_off': (C.LISO, (66, 46, 12), 0), 'verm_off': (C.LISO, (64, 16, 14), 0),
                'verde_on': (ACESO, (60, 255, 150), 0), 'ambar_on': (ACESO, (255, 190, 40), 0), 'verm_on': (ACESO, (255, 52, 40), 0)})
C.NOMES[:] = list(C.PECAS)
C.ID.update({n: i for i, n in enumerate(C.NOMES)})


def novo():
    bm = bmesh.new()
    return bm, bm.faces.layers.int.new('peca')


def lente(bm, L, x, y, z, r, peca):
    n = 12
    c = bm.verts.new((x, y, z + 0.018))
    a = [bm.verts.new((x + r * math.cos(6.28318 * k / n), y + r * math.sin(6.28318 * k / n), z)) for k in range(n)]
    for k in range(n):
        f = bm.faces.new((a[k], a[(k + 1) % n], c))
        f[L] = C.ID[peca]


BRACO = -2.6  # x do foco sobre a pista (a pista fica à esquerda de quem chega; visto de frente para o carro, é -x)
FOCOS = [(BRACO, 5.05, 0.20, 0.115, 0.34), (0.0, 2.75, 0.16, 0.085, 0.26)]  # x, y do meio, z, raio, passo


def semaforo():
    bm, L = novo()
    C.tubo(bm, L, [(0, -0.3, 0), (0, 3.6, 0), (0, 4.9, 0)], 0.062, 'aco', 10)
    C.tubo(bm, L, [(0, 4.75, 0), (-0.5, 5.0, 0), (BRACO - 0.25, 5.12, 0)], 0.042, 'aco', 8)
    C.caixa(bm, L, (0, 0.05, 0), (0.15, 0.05, 0.15), 'aco', 0.02)
    for x, y, z, r, p in FOCOS:
        C.caixa(bm, L, (x, y, z - 0.10), (r * 1.55, p * 1.5 + 0.03, 0.10), 'caixa_sinal', 0.02)
        if r > 0.1:
            C.caixa(bm, L, (x, y, z - 0.13), (r * 2.4, p * 1.5 + 0.13, 0.008), 'amarelo_sinal', 0.004)
        for k, peca in ((1, 'verm_off'), (0, 'ambar_off'), (-1, 'verde_off')):
            lente(bm, L, x, y + k * p, z + 0.002, r, peca)
            C.caixa(bm, L, (x, y + k * p + r + 0.012, z + 0.07), (r * 1.05, 0.008, 0.075), 'caixa_sinal')
            for s in (1, -1):
                C.caixa(bm, L, (x + s * (r + 0.01), y + k * p + r * 0.5, z + 0.055), (0.006, r * 0.5, 0.055), 'caixa_sinal')
    malhas = [('poste', (bm, L))]
    for nome, k, peca in (('verde', -1, 'verde_on'), ('amarela', 0, 'ambar_on'), ('vermelha', 1, 'verm_on')):
        b2, L2 = novo()
        for x, y, z, r, p in FOCOS:
            lente(b2, L2, x, y + k * p, z + 0.008, r, peca)
        malhas.append((nome, (b2, L2)))
    b3, L3 = novo()  # de longe: poste, braço e caixas
    C.tubo(b3, L3, [(0, -0.3, 0), (0, 4.9, 0)], 0.062, 'aco', 4)
    C.tubo(b3, L3, [(0, 4.8, 0), (BRACO - 0.25, 5.12, 0)], 0.042, 'aco', 3)
    for x, y, z, r, p in FOCOS:
        C.caixa(b3, L3, (x, y, z - 0.10), (r * 1.55, p * 1.5 + 0.03, 0.10), 'caixa_sinal')
    C.caixa(b3, L3, (BRACO, 5.05, 0.07), (0.115 * 2.4, 0.34 * 1.5 + 0.13, 0.008), 'amarelo_sinal')
    malhas.append(('longe', (b3, L3)))
    return malhas


C.PECAS.update({'concreto': (C.LISO, (150, 147, 140), 0), 'concreto2': (C.LISO, (118, 116, 111), 0), 'madeira': (C.LISO, (126, 82, 48), 0), 'ferro': (C.LISO, (46, 50, 54), 0),
                'verm_p': (C.LISO, (196, 30, 34), 0), 'branco_p': (C.LISO, (238, 238, 234), 0), 'preto_p': (C.LISO, (20, 20, 22), 0), 'azul_p': (C.LISO, (28, 82, 160), 0),
                'amarelo_p': (C.LISO, (232, 182, 28), 0), 'laranja_p': (C.LISO, (226, 118, 32), 0), 'verde_p': (C.LISO, (46, 116, 62), 0), 'folha_p': (21, (62, 104, 44), 0),
                'terra': (C.LISO, (86, 62, 44), 0), 'orelha': (C.LATARIA, (24, 96, 176), 0), 'bomba_c': (C.LATARIA, (236, 236, 232), 0), 'bomba_v': (C.LATARIA, (30, 128, 78), 0),
                'tela_p': (ACESO, (150, 214, 190), 0), 'luz_p': (ACESO, (255, 250, 232), 0), 'asfalto_p': (C.LISO, (62, 63, 66), 0), 'verso': (C.LATARIA, (150, 154, 158), 0)})
C.NOMES[:] = list(C.PECAS)
C.ID.update({n: i for i, n in enumerate(C.NOMES)})

# letras de traço (segmentos num quadro de 4 x 6)
_LETRAS = {'P': [(0, 0, 0, 6), (0, 6, 4, 6), (4, 6, 4, 3), (4, 3, 0, 3)], 'A': [(0, 0, 0, 6), (0, 6, 4, 6), (4, 6, 4, 0), (0, 3, 4, 3)],
           'R': [(0, 0, 0, 6), (0, 6, 4, 6), (4, 6, 4, 3), (4, 3, 0, 3), (1.6, 3, 4, 0)], 'E': [(0, 0, 0, 6), (0, 6, 4, 6), (0, 3, 3.2, 3), (0, 0, 4, 0)],
           '4': [(0, 6, 0, 2.4), (0, 2.4, 4, 2.4), (3, 6, 3, 0)], '6': [(0, 0, 0, 6), (0, 6, 4, 6), (0, 0, 4, 0), (4, 0, 4, 3), (4, 3, 0, 3)],
           '0': [(0, 0, 0, 6), (0, 6, 4, 6), (4, 6, 4, 0), (4, 0, 0, 0)], 'S': [(4, 6, 0, 6), (0, 6, 0, 3), (0, 3, 4, 3), (4, 3, 4, 0), (4, 0, 0, 0)],
           'T': [(0, 6, 4, 6), (2, 6, 2, 0)], 'O': [(0, 0, 0, 6), (0, 6, 4, 6), (4, 6, 4, 0), (4, 0, 0, 0)]}


def risco(bm, L, x0, y0, x1, y1, z, esp, peca):
    """Traço plano virado para +z."""
    dx, dy = x1 - x0, y1 - y0
    n = math.hypot(dx, dy) + 1e-9
    ex, ey = dx / n * esp / 2, dy / n * esp / 2
    v = [bm.verts.new(p) for p in ((x0 - ex + ey, y0 - ey - ex, z), (x1 + ex + ey, y1 + ey - ex, z), (x1 + ex - ey, y1 + ey + ex, z), (x0 - ex - ey, y0 - ey + ex, z))]
    bm.faces.new(v)[L] = C.ID[peca]


def texto(bm, L, t, x, y, z, h, peca, esp=0.16):
    """Texto centrado em (x, y), lido de frente (de +z, a direita de quem lê é +x)."""
    k = h / 6
    larg = (len(t) * 5.6 - 1.6) * k
    for i, c in enumerate(t):
        o = x - larg / 2 + i * 5.6 * k
        for j, (a, b, c1, d) in enumerate(_LETRAS[c]):  # cada traço 1 mm à frente do outro: os cantos não piscam
            risco(bm, L, o + a * k, y - h / 2 + b * k, o + c1 * k, y - h / 2 + d * k, z + j * 0.001, h * esp, peca)


def disco(bm, L, x, y, z, r, peca, n=20, giro=0.0, frente=1):
    v = [bm.verts.new((x + r * math.cos(giro + 6.283185 * k / n), y + r * math.sin(giro + 6.283185 * k / n), z)) for k in range(n)]
    bm.faces.new(v if frente > 0 else v[::-1])[L] = C.ID[peca]


def cilindro(bm, L, x, z, y0, y1, r0, r1, peca, n=12):
    """Tronco de cone em pé com tampa."""
    a = [[bm.verts.new((x + r * math.cos(6.283185 * k / n), y, z + r * math.sin(6.283185 * k / n))) for k in range(n)] for y, r in ((y0, r0), (y1, r1))]
    for k in range(n):
        q = (k + 1) % n
        bm.faces.new((a[0][k], a[1][k], a[1][q], a[0][q]))[L] = C.ID[peca]
    bm.faces.new(a[1][::-1])[L] = C.ID[peca]


def haste(bm, L, h, perto):
    C.tubo(bm, L, [(0, -0.2, -0.03), (0, h * 0.5, -0.03), (0, h, -0.03)], 0.028, 'aco', 8 if perto else 4)


def banco(bm, L, perto):
    for s in (-0.62, 0.62):
        C.caixa(bm, L, (s, 0.20, 0.0), (0.05, 0.22, 0.21), 'concreto')
        C.inclinada(bm, L, (s, 0.62, -0.23), (0.045, 0.22, 0.035), 'concreto', -0.16)
    if perto:
        for k in range(4):
            C.caixa(bm, L, (0, 0.445, 0.165 - k * 0.108), (0.82, 0.018, 0.045), 'madeira')
        for k in range(3):
            C.inclinada(bm, L, (0, 0.585 + k * 0.115, -0.185 - k * 0.019), (0.82, 0.045, 0.014), 'madeira', -0.16)
    else:
        C.caixa(bm, L, (0, 0.445, 0.0), (0.82, 0.018, 0.21), 'madeira')
        C.inclinada(bm, L, (0, 0.70, -0.20), (0.82, 0.16, 0.014), 'madeira', -0.16)


def lixeira(bm, L, perto):
    haste(bm, L, 1.02, perto)
    cilindro(bm, L, 0, 0.17, 0.42, 0.94, 0.135, 0.185, 'laranja_p', 14 if perto else 6)
    cilindro(bm, L, 0, 0.17, 0.94, 0.97, 0.198, 0.198, 'preto_p', 14 if perto else 6)
    if perto:
        cilindro(bm, L, 0, 0.17, 0.97, 0.975, 0.15, 0.15, 'ferro', 14)
        C.caixa(bm, L, (0, 0.72, 0.352), (0.075, 0.075, 0.004), 'branco_p')


def orelhao(bm, L, perto):
    C.tubo(bm, L, [(0, -0.2, -0.30), (0, 1.2, -0.30), (0, 2.02, -0.28)], 0.045, 'aco', 6 if perto else 4)
    # cúpula em forma de ovo aberta na frente
    nu, nv = (12, 7) if perto else (9, 5)
    for lado, k in ((1, 1.0), (-1, 0.94)):
        g = []
        for j in range(nv + 1):
            b = math.pi * (0.02 + 0.80 * j / nv)
            abre = 0.30 + 0.62 * (j / nv) ** 1.2  # boca na frente, maior embaixo
            g.append([bm.verts.new((0.47 * k * math.sin(b) * math.sin(a), 1.52 + 0.56 * k * math.cos(b), -0.05 + 0.44 * k * math.sin(b) * math.cos(a)))
                      for a in (abre + (2 * math.pi - 2 * abre) * i / nu for i in range(nu + 1))])
        for j in range(nv):
            for i in range(nu):
                q = (g[j][i], g[j][i + 1], g[j + 1][i + 1], g[j + 1][i])
                bm.faces.new(q[::-1] if lado > 0 else q)[L] = C.ID['orelha' if lado > 0 else 'laranja_p']
    C.caixa(bm, L, (0, 1.40, -0.33), (0.12, 0.17, 0.06), 'aco', 0.015 if perto else 0)
    if perto:
        for i in range(3):
            for j in range(4):
                C.caixa(bm, L, (-0.035 + i * 0.035, 1.34 + j * 0.032, -0.268), (0.012, 0.011, 0.004), 'preto_p')
        C.caixa(bm, L, (0, 1.50, -0.268), (0.07, 0.022, 0.004), 'tela_p')
        C.tubo(bm, L, [(-0.15, 1.32, -0.24), (-0.165, 1.42, -0.23), (-0.15, 1.52, -0.24)], 0.022, 'preto_p', 7)
        C.tubo(bm, L, [(-0.15, 1.32, -0.25), (-0.12, 1.16, -0.22), (-0.03, 1.14, -0.25), (0.02, 1.24, -0.28)], 0.007, 'ferro', 5)


def hidrante(bm, L, perto):
    n = 12 if perto else 6
    cilindro(bm, L, 0, 0, -0.05, 0.08, 0.15, 0.15, 'verm_p', n)
    cilindro(bm, L, 0, 0, 0.08, 0.60, 0.10, 0.095, 'verm_p', n)
    cilindro(bm, L, 0, 0, 0.60, 0.66, 0.135, 0.13, 'verm_p', n)
    cilindro(bm, L, 0, 0, 0.66, 0.76, 0.115, 0.045, 'verm_p', n)
    if perto:
        cilindro(bm, L, 0, 0, 0.76, 0.81, 0.03, 0.03, 'aco', 6)
        for d in ((1, 0), (-1, 0), (0, 1)):
            C.tubo(bm, L, [(0, 0.46, 0), (d[0] * 0.09, 0.46, d[1] * 0.09), (d[0] * 0.17, 0.46, d[1] * 0.17)], 0.05, 'verm_p', 8)
            C.tubo(bm, L, [(d[0] * 0.165, 0.46, d[1] * 0.165), (d[0] * 0.18, 0.46, d[1] * 0.18), (d[0] * 0.195, 0.46, d[1] * 0.195)], 0.058, 'aco', 8)


def placa_pare(bm, L, perto):
    haste(bm, L, 2.35, perto)
    g = math.pi / 8
    disco(bm, L, 0, 2.15, 0.004, 0.36, 'branco_p', 8, g)
    disco(bm, L, 0, 2.15, 0.007, 0.335, 'verm_p', 8, g)
    disco(bm, L, 0, 2.15, -0.004, 0.36, 'verso', 8, g, -1)
    texto(bm, L, 'PARE', 0, 2.15, 0.011, 0.155, 'branco_p', 0.15)


def _redonda(bm, L, perto, t):
    haste(bm, L, 2.40, perto)
    n = 24 if perto else 10
    disco(bm, L, 0, 2.2, 0.004, 0.29, 'verm_p', n)
    disco(bm, L, 0, 2.2, 0.007, 0.235, 'branco_p', n)
    disco(bm, L, 0, 2.2, -0.004, 0.29, 'verso', n, 0, -1)
    texto(bm, L, t, 0, 2.2, 0.011, 0.20, 'preto_p')


def placa_40(bm, L, perto):
    _redonda(bm, L, perto, '40')


def placa_60(bm, L, perto):
    _redonda(bm, L, perto, '60')


def placa_pedestre(bm, L, perto):
    """Losango amarelo de advertência com uma pessoa andando."""
    haste(bm, L, 2.45, perto)
    disco(bm, L, 0, 2.2, 0.004, 0.40, 'preto_p', 4)
    disco(bm, L, 0, 2.2, 0.007, 0.375, 'amarelo_p', 4)
    disco(bm, L, 0, 2.2, -0.004, 0.40, 'verso', 4, 0, -1)
    disco(bm, L, 0.01, 2.36, 0.011, 0.032, 'preto_p', 10 if perto else 6)
    for a in ((0.0, 2.31, -0.01, 2.19, 0.05), (-0.01, 2.19, 0.055, 2.04, 0.03), (-0.01, 2.19, -0.07, 2.05, 0.03), (0.0, 2.29, 0.075, 2.21, 0.022), (0.0, 2.29, -0.065, 2.20, 0.022)):
        risco(bm, L, *a[:4], 0.011, a[4], 'preto_p')


def bueiro(bm, L, perto):
    n = 24 if perto else 10
    cilindro(bm, L, 0, 0, -0.02, 0.010, 0.36, 0.35, 'concreto2', n)
    cilindro(bm, L, 0, 0, 0.0, 0.014, 0.30, 0.295, 'ferro', n)
    if perto:
        for k in range(-3, 4):
            r = math.sqrt(0.26 ** 2 - (k * 0.07) ** 2)
            C.caixa(bm, L, (0, 0.016, k * 0.07), (r, 0.004, 0.012), 'preto_p')


def boca_lobo(bm, L, perto):
    """Grelha na sarjeta e a abertura no meio-fio (atrás, -z = calçada)."""
    C.caixa(bm, L, (0, 0.0, 0.18), (0.46, 0.012, 0.20), 'ferro')
    if perto:
        for k in range(9):
            C.caixa(bm, L, (-0.38 + k * 0.095, 0.013, 0.18), (0.022, 0.003, 0.16), 'preto_p')
    C.caixa(bm, L, (0, 0.10, -0.03), (0.50, 0.055, 0.02), 'preto_p')
    C.caixa(bm, L, (0, 0.172, -0.10), (0.55, 0.012, 0.13), 'concreto2')


def lombada(bm, L, perto):
    """1 m de largura (o jogo estica até a largura da rua); 1,5 m de comprimento e 8 cm de altura, com setas amarelas."""
    n = 8 if perto else 4
    faixas = 10
    alt = lambda t: 0.08 * math.sin(math.pi * t)
    for f in range(faixas):
        x0, x1 = -0.5 + f / faixas, -0.5 + (f + 1) / faixas
        for k in range(n):
            t0, t1 = k / n, (k + 1) / n
            v = [bm.verts.new((x, alt(t), -0.75 + 1.5 * t)) for x, t in ((x0, t0), (x0, t1), (x1, t1), (x1, t0))]
            bm.faces.new(v)[L] = C.ID['amarelo_p' if f % 2 else 'asfalto_p']


def rampa(bm, L, perto):
    """Rampa de acessibilidade encostada na guia: do alto da calçada (z = 0) ao asfalto (+z), com abas e piso tátil na calçada."""
    H, W, D = 0.175, 0.60, 0.80

    def face(pts, peca):
        bm.faces.new([bm.verts.new(p) for p in pts])[L] = C.ID[peca]
    face([(-W, H, -0.02), (-W, 0.0, D), (W, 0.0, D), (W, H, -0.02)], 'concreto')
    for s in (1, -1):
        p = [(s * W, H, -0.02), (s * W, 0.0, D), (s * (W + 0.35), 0.0, -0.02)]
        face(p if s > 0 else p[::-1], 'concreto2')
    n = 6 if perto else 1
    for i in range(n):  # faixa tátil vermelha na calçada, no alto da rampa
        C.caixa(bm, L, (-W + (i + 0.5) * 2 * W / n, H + 0.004, -0.22), (W / n - 0.004, 0.006, 0.18), 'verm_p')


def jardineira(bm, L, perto):
    C.caixa(bm, L, (0, 0.22, 0), (0.70, 0.24, 0.28), 'concreto', 0.02 if perto else 0)
    C.caixa(bm, L, (0, 0.462, 0), (0.62, 0.006, 0.21), 'terra')
    n = 5 if perto else 2
    for i in range(n):
        x = -0.5 + (i + 0.5) / n
        bmesh.ops.create_icosphere(bm, subdivisions=2 if perto else 1, radius=0.24, matrix=__import__('mathutils').Matrix.Translation((x, 0.60 + 0.05 * (i % 2), 0.02 * (i % 3 - 1))))
    for f in bm.faces:
        if f[L] == 0:
            f[L] = C.ID['folha_p']


def bicicletario(bm, L, perto):
    for k in range(3):
        x = -0.6 + k * 0.6
        C.tubo(bm, L, [(x, -0.1, -0.28), (x, 0.72, -0.28), (x, 0.80, -0.18), (x, 0.80, 0.18), (x, 0.72, 0.28), (x, -0.1, 0.28)], 0.025, 'aco', 8 if perto else 4)


def bomba(bm, L, perto):
    """Bomba de combustível numa ilha de concreto."""
    b = 0.02 if perto else 0
    C.caixa(bm, L, (0, 0.08, 0), (1.10, 0.09, 0.50), 'concreto', b)
    C.caixa(bm, L, (0, 0.92, 0), (0.42, 0.76, 0.24), 'bomba_c', 0.03 if perto else 0)
    C.caixa(bm, L, (0, 1.74, 0), (0.46, 0.09, 0.27), 'bomba_v', b)
    for s in (1, -1):
        C.caixa(bm, L, (0, 1.36, s * 0.242), (0.28, 0.13, 0.006), 'preto_p')
        C.caixa(bm, L, (0, 1.38, s * 0.249), (0.22, 0.05, 0.004), 'tela_p')
        if perto:
            for k, p in enumerate(('verm_p', 'amarelo_p', 'verde_p')):
                C.caixa(bm, L, (-0.2 + k * 0.2, 1.10, s * 0.245), (0.06, 0.045, 0.008), p, 0.004)
                x = -0.2 + k * 0.2
                C.caixa(bm, L, (x, 0.86, s * 0.27), (0.022, 0.09, 0.03), 'preto_p', 0.006)
                C.tubo(bm, L, [(x, 0.80, s * 0.28), (x + 0.03, 0.45, s * 0.34), (x + 0.08, 0.35, s * 0.33), (x + 0.10, 0.60, s * 0.25)], 0.014, 'preto_p', 5)
    for s in (1, -1):
        C.tubo(bm, L, [(s * 0.95, 0.1, -0.3), (s * 0.95, 0.75, -0.3), (s * 0.95, 0.75, 0.3), (s * 0.95, 0.1, 0.3)], 0.035, 'amarelo_p', 8 if perto else 4)


def totem(bm, L, perto):
    """Totem do posto com a palavra POSTO e a tabela de preços sem números."""
    C.caixa(bm, L, (0, 2.6, 0), (0.75, 2.6, 0.12), 'bomba_c', 0.03 if perto else 0)
    C.caixa(bm, L, (0, 4.72, 0), (0.77, 0.50, 0.135), 'bomba_v', 0.03 if perto else 0)
    for s in (1, -1):
        for k in range(4):
            C.caixa(bm, L, (0, 3.75 - k * 0.55, s * 0.122), (0.62, 0.20, 0.006), 'preto_p')
            C.caixa(bm, L, (0.22, 3.75 - k * 0.55, s * 0.130), (0.32, 0.10, 0.004), 'tela_p')
    texto(bm, L, 'POSTO', 0, 4.72, 0.142, 0.27, 'luz_p')


C.PECAS.update({'tabua1': (C.LISO, (168, 124, 74), 0), 'tabua2': (C.LISO, (146, 104, 60), 0), 'tabua3': (C.LISO, (186, 142, 90), 0), 'tambor': (C.LATARIA, (52, 92, 128), 0),
                'tambor_v': (C.LATARIA, (176, 34, 26), 0), 'tambor_aro': (C.LATARIA, (92, 96, 100), 0), 'cone_l': (C.LISO, (232, 88, 24), 0), 'cone_b': (C.LISO, (236, 236, 230), 0)})
C.NOMES[:] = list(C.PECAS)
C.ID.update({n: i for i, n in enumerate(C.NOMES)})


def caixa(bm, L, perto):
    """Caixote de feira de 60 cm: ripas de três tons e cantoneiras. Longe: um cubo."""
    if not perto:
        C.caixa(bm, L, (0, 0.30, 0), (0.30, 0.30, 0.30), 'tabua1')
        return
    C.caixa(bm, L, (0, 0.30, 0), (0.272, 0.272, 0.272), 'tabua2')
    tom = ('tabua1', 'tabua3', 'tabua2', 'tabua1')
    for k in range(4):  # ripas deitadas nos quatro lados e em cima
        y = 0.075 + k * 0.15
        for s in (-1, 1):
            C.caixa(bm, L, (0, y, s * 0.282), (0.268, 0.066, 0.010), tom[(k + (s > 0)) % 4])
            C.caixa(bm, L, (s * 0.282, y, 0), (0.010, 0.066, 0.268), tom[(k + 2 + (s > 0)) % 4])
        C.caixa(bm, L, (0, 0.582, -0.225 + k * 0.15), (0.268, 0.010, 0.066), tom[(k + 1) % 4])
    for sx in (-1, 1):
        for sz in (-1, 1):
            C.caixa(bm, L, (sx * 0.268, 0.30, sz * 0.268), (0.032, 0.30, 0.032), 'tabua3')


def _tambor(bm, L, perto, cor):
    """Tambor de 200 L: corpo com dois anéis, aros nas pontas e a tampa rebaixada."""
    n = 18 if perto else 8
    cilindro(bm, L, 0, 0, 0.0, 0.89, 0.285, 0.285, cor, n)
    if perto:
        for y in (0.0, 0.29, 0.57, 0.845):
            cilindro(bm, L, 0, 0, y, y + 0.035, 0.300, 0.300, 'tambor_aro' if y in (0.0, 0.845) else cor, n)
        cilindro(bm, L, 0.12, 0.10, 0.891, 0.905, 0.032, 0.032, 'ferro', 8)


def barril(bm, L, perto):
    _tambor(bm, L, perto, 'tambor')


def barril_fogo(bm, L, perto):
    """O que explode: vermelho, com faixa clara e o losango de inflamável (desenho genérico)."""
    _tambor(bm, L, perto, 'tambor_v')
    cilindro(bm, L, 0, 0, 0.375, 0.505, 0.289, 0.289, 'cone_b', 18 if perto else 8)
    if perto:
        for s in (1, -1):
            v = [bm.verts.new((x, y, s * 0.303)) for x, y in ((0, 0.33), (s * 0.11, 0.44), (0, 0.55), (s * -0.11, 0.44))]
            bm.faces.new(v)[L] = C.ID['cone_l']
            v = [bm.verts.new((x, y, s * 0.305)) for x, y in ((s * -0.035, 0.395), (s * 0.035, 0.395), (s * 0.045, 0.44), (0, 0.51), (s * -0.030, 0.45))]
            bm.faces.new(v)[L] = C.ID['preto_p']


def cone(bm, L, perto):
    """Cone de obra de 70 cm com duas faixas claras."""
    n = 14 if perto else 6
    C.caixa(bm, L, (0, 0.02, 0), (0.19, 0.02, 0.19), 'cone_l')
    r = lambda y: 0.145 - 0.118 * (y - 0.04) / 0.66
    for a, b, cor in ((0.04, 0.26, 'cone_l'), (0.26, 0.37, 'cone_b'), (0.37, 0.48, 'cone_l'), (0.48, 0.56, 'cone_b'), (0.56, 0.70, 'cone_l')):
        cilindro(bm, L, 0, 0, a, b, r(a), r(b), cor, n)


def tabua(bm, L, perto):
    """Pedaço de caixote quebrado, com a ponta lascada. A origem fica no meio."""
    C.caixa(bm, L, (0, 0, 0), (0.25, 0.011, 0.062), 'tabua1')
    if perto:
        C.caixa(bm, L, (0.265, 0.0, 0.028), (0.030, 0.008, 0.020), 'tabua3')
        C.caixa(bm, L, (-0.262, 0.0, -0.022), (0.026, 0.008, 0.024), 'tabua3')


def caco(bm, L, perto):
    """Pedaço curvo de lixeira de plástico. A origem fica no meio."""
    for k in range(3 if perto else 2):
        a = -0.5 + k * 0.5
        C.caixa(bm, L, (0.13 * math.sin(a), 0, 0.13 * math.cos(a) - 0.11), (0.040, 0.105 - 0.02 * k, 0.007), 'laranja_p', giroY=a)


PECAS_RUA = {f.__name__: f for f in (banco, lixeira, orelhao, hidrante, placa_pare, placa_40, placa_60, placa_pedestre, bueiro, boca_lobo, lombada, rampa, jardineira,
                                     bicicletario, bomba, totem, caixa, barril, barril_fogo, cone, tabua, caco)}


def grava(saida, nome, malhas):
    g = Glb('Auto Theft Jundiai: tools/blender/mobiliario.py')
    g.material('rua')
    conta = []
    for n, (bm, L), ao in malhas:
        a, i = C.finaliza(bm, L, None, 38, ao=ao, chao=0.0 if ao else None)
        g.no(True, mesh=g.malha(n, a, i))
        conta.append(len(i))
    g.salvar(os.path.join(saida, nome + '.glb'))
    print(f'{nome}: triângulos {conta}', flush=True)


def main():
    saida = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../cpp/data/models/rua')
    os.makedirs(saida, exist_ok=True)
    pedidas = sys.argv[2:] or ['semaforo', *PECAS_RUA]
    for nome in pedidas:
        if nome == 'semaforo':
            grava(saida, nome, [(n, m, n == 'poste') for n, m in semaforo()])
            continue
        malhas = []
        for perto in (True, False):
            bm, L = novo()
            PECAS_RUA[nome](bm, L, perto)
            malhas.append(('perto' if perto else 'longe', (bm, L), perto))
        grava(saida, nome, malhas)


if __name__ == '__main__':
    main()
