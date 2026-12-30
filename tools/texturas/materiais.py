#!/usr/bin/env python3
"""Texturas dos materiais do mundo (cpp/src/render/Materiais): uma camada por superfície, 512x512, sem emenda.

rocha, terra_solta, asfalto_gasto e reboco_velho são sempre desenhadas aqui (o Material Maker não pôde ser baixado nesta máquina).

  python materiais.py [pasta de saída] [camadas...]      (padrão: cpp/data/materiais, todas)

Cada camada sai em dois JPEG: NOME_cor (cor dividida pela média: 128 = "a cor que o shader pediu") e NOME_rel (R,G = inclinação
da superfície, B = fresta escura). "ramo" é um PNG com transparência. Se existir fontes/NOME/{cor,normal,ao}.jpg (foto CC0 baixada
por fontes.py), a camada sai dela; senão é desenhada aqui por ruído. A ordem de CAMADAS é contrato com Materiais.hpp.
"""
import os, sys
import numpy as np
from PIL import Image, ImageDraw

N = 512
AQUI = os.path.dirname(os.path.abspath(__file__))
CAMADAS = ["reboco", "tijolo", "concreto", "pedra", "telha", "asfalto", "calcada", "grama",
           "terra", "madeira", "metal", "casca", "folhagem", "cascalho", "ramo", "ramo_flor", "capim",
           "rocha", "terra_solta", "asfalto_gasto", "reboco_velho", "agua"]
PINTADAS = {"reboco": 0.85, "concreto": 0.75, "calcada": 0.8, "asfalto": 1.0, "metal": 0.8, "casca": 0.55, "cascalho": 0.6, "asfalto_gasto": 1.0, "reboco_velho": 0.35}  # a cor vem do jogo: da foto fica quase só o claro e escuro
Y, X = np.mgrid[0:N, 0:N] / N


def ruido(rng, expo, lo=1, hi=N, ax=1.0, ay=1.0):
    """Ruído 1/f^expo sem emenda (feito no espectro), só com frequências entre lo e hi; ax/ay esticam. Média 0, desvio 1."""
    fx = np.fft.fftfreq(N)[None, :] * N * ax; fy = np.fft.fftfreq(N)[:, None] * N * ay
    f = np.hypot(fx, fy); amp = np.where((f >= lo) & (f <= hi), 1 / np.maximum(f, 1) ** expo, 0)
    r = np.fft.ifft2(np.fft.fft2(rng.standard_normal((N, N))) * amp).real
    return (r - r.mean()) / (r.std() + 1e-9)


def celulas(rng, n, m=None, folga=0.9):
    """Worley sem emenda: distância à 1ª e à 2ª pedra e o número dela, em grade n x m."""
    m = m or n; px = rng.random((m, n)) * folga + (1 - folga) / 2; py = rng.random((m, n)) * folga + (1 - folga) / 2
    gx, gy = X * n, Y * m; ix, iy = gx.astype(int), gy.astype(int)
    d1 = np.full((N, N), 9.0); d2 = d1.copy(); qual = np.zeros((N, N), int)
    for a in (-1, 0, 1):
        for b in (-1, 0, 1):
            cx, cy = (ix + a) % n, (iy + b) % m
            d = np.hypot(ix + a + px[cy, cx] - gx, iy + b + py[cy, cx] - gy); novo = d < d1
            d2 = np.where(novo, d1, np.minimum(d2, d)); qual = np.where(novo, cy * n + cx, qual); d1 = np.minimum(d1, d)
    return d1, d2, qual


def borra(a, r):
    """Borrão gaussiano que dá a volta na borda."""
    f = np.hypot(np.fft.fftfreq(N)[None, :], np.fft.fftfreq(N)[:, None]); g = np.exp(-2 * (np.pi * f * r) ** 2)
    return np.fft.ifft2(np.fft.fft2(a) * g).real


def agua():
    """Ondas de vento curtas para render/Agua: R,G = inclinação (0,5 = plana), B = manchas (calmaria e espuma). Cristas finas e vales largos."""
    g = np.random.default_rng(907); a = np.zeros((N, N))
    for lo, hi, ax, ay, k in ((3, 9, 1.0, 1.5, 1.0), (8, 26, 1.5, 0.9, 0.5), (24, 80, 1.0, 1.2, 0.16)):
        r = ruido(g, 1.2, lo, hi, ax, ay); a += k * (1 - np.abs(r) ** 0.9 * 0.9)
    a = borra(a, 1); dx = np.roll(a, -1, 1) - np.roll(a, 1, 1); dy = np.roll(a, -1, 0) - np.roll(a, 1, 0); s = 6.5 * np.hypot(dx, dy).std() + 1e-9
    m = ruido(g, 1.6, 1, 14) * 0.7 + ruido(g, 0.7, 14, 90) * 0.5
    return np.dstack([0.502 + dx / s * 0.5, 0.502 + dy / s * 0.5, np.clip(0.5 + 0.19 * m, 0, 1)])


def relevo(alt, forca):
    """Altura (0..1) para inclinação e fresta."""
    dx = (np.roll(alt, -1, 1) - np.roll(alt, 1, 1)) * forca; dy = (np.roll(alt, -1, 0) - np.roll(alt, 1, 0)) * forca
    k = 1 / np.sqrt(dx * dx + dy * dy + 1); ao = np.clip(1 - 2.2 * np.clip(borra(alt, 9) - alt, 0, 1), 0.25, 1)
    return np.dstack([0.5 - 0.5 * dx * k, 0.5 - 0.5 * dy * k, ao])


def tom(*c): return np.array(c, float)
def rampa(t, a, b): return a + (b - a) * np.clip(t, 0, 1)[..., None]


def desenhar(nome):
    """(cor linear ao olho 0..1, relevo) da camada feita por ruído."""
    g = np.random.default_rng(CAMADAS.index(nome) + 41)
    if nome == "reboco":
        a = 0.5 + 0.10 * ruido(g, 0.7, 20) + 0.07 * ruido(g, 1.4, 2, 30); c = 0.8 + 0.035 * ruido(g, 1.5, 1, 20) + 0.03 * ruido(g, 0.5, 40)
        return np.dstack([c, c * 0.995, c * 0.98]), relevo(a, 1.6)
    if nome == "concreto":
        d, _, _ = celulas(g, 22); furo = np.clip(1 - d * 6, 0, 1); a = 0.6 + 0.05 * ruido(g, 0.8, 10) - 0.3 * furo
        c = 0.6 + 0.05 * ruido(g, 1.6, 1, 40) + 0.025 * ruido(g, 0.4, 60) - 0.12 * furo; return np.dstack([c, c, c * 0.97]), relevo(a, 1.8)
    if nome == "tijolo":
        n, m = 8, 26; fy = Y * m; li = fy.astype(int); fx = X * n + (li % 2) * 0.5; co = fx.astype(int) % n
        e = np.minimum(np.minimum(fx % 1, 1 - fx % 1) * 0.24, np.minimum(fy % 1, 1 - fy % 1) * 0.075) + 0.0012 * ruido(g, 0.9, 12)
        d = np.clip((e - 0.004) / 0.005, 0, 1); h = g.random((m, n))[li % m, co]; gr = ruido(g, 0.8, 8)
        t = rampa(h, tom(.50, .24, .16), tom(.72, .39, .26)) * (1 + 0.09 * gr)[..., None]; j = rampa(0.5 + 0.2 * gr, tom(.55, .53, .49), tom(.68, .66, .61))
        return j + (t - j) * d[..., None], relevo(d * (0.72 + 0.2 * h) + 0.05 * gr, 2.6)
    if nome == "pedra":
        d1, d2, q = celulas(g, 6, 9, 0.75); b = np.clip((d2 - d1 + 0.03 * ruido(g, 1, 6)) * 5 - 0.25, 0, 1); h = g.random(60)[q]; gr = ruido(g, 1.0, 4)
        c = rampa(h, tom(.44, .38, .31), tom(.66, .60, .51)) * (1 + 0.12 * gr)[..., None]; return c * (0.42 + 0.58 * b)[..., None], relevo(0.7 * b + 0.07 * gr, 4)
    if nome == "telha":
        n, m = 8, 6; fy = Y * m; li = fy.astype(int); fx = X * n; co = fx.astype(int); h = g.random((m, n))[li, co]; f = fy % 1; o = np.abs(np.sin(np.pi * fx))
        a = 0.55 * o + 0.42 * f; gr = ruido(g, 1.2, 3); c = rampa(h, tom(.62, .31, .20), tom(.80, .46, .31)) * (1 + 0.10 * gr)[..., None]
        s = (0.55 + 0.45 * o) * (0.62 + 0.38 * np.clip(f * 5, 0, 1)); return c * s[..., None], relevo(a + 0.02 * gr, 5)
    if nome in ("asfalto", "cascalho"):
        n = 90 if nome == "asfalto" else 34; d1, d2, q = celulas(g, n); h = g.random(n * n)[q]; b = np.clip((d2 - d1) * 2.2, 0, 1)
        base, var = (0.42, 0.34) if nome == "asfalto" else (0.40, 0.42); c = (base + var * h * h) * (0.55 + 0.45 * b) * (1 + 0.05 * ruido(g, 1.6, 1, 14))
        return np.dstack([c, c * 0.985, c * 0.96]), relevo(b * (0.4 + 0.6 * h), 1.4 if nome == "asfalto" else 3.4)
    if nome == "calcada":
        a = 0.5 + 0.09 * ruido(g, 0.6, 24); c = 0.62 + 0.04 * ruido(g, 1.5, 1, 30) + 0.045 * ruido(g, 0.3, 50); return np.dstack([c, c * 0.99, c * 0.95]), relevo(a, 1.7)
    if nome == "terra":
        d, _, q = celulas(g, 40); p = np.clip(1 - d * 2.4, 0, 1) * (g.random(1600)[q] > 0.7); r = ruido(g, 1.1, 2); a = 0.5 + 0.12 * r + 0.3 * p
        return rampa(0.5 + 0.2 * r, tom(.40, .27, .17), tom(.62, .46, .32)) + 0.16 * p[..., None], relevo(a, 2.6)
    if nome == "rocha":  # paredão de pedreira: blocos quebrados na detonação, camadas inclinadas, fraturas e veios claros
        dx, dy = 0.018 * ruido(g, 2.2, 1, 24), 0.018 * ruido(g, 2.2, 1, 24); W = lambda n, m, f: celulas(np.random.default_rng(n * 31 + m), n, m, f)
        iy, ix = ((Y + dy) % 1 * N).astype(int) % N, ((X + dx) % 1 * N).astype(int) % N; alt = np.zeros((N, N)); fres = np.zeros((N, N)); lado = np.zeros((N, N))
        for n, m, p in ((4, 6, 0.55), (9, 13, 0.30), (21, 27, 0.15)):  # cada bloco é um plano inclinado: face lisa, quina viva
            d1, d2, q = W(n, m, 0.95); r = np.random.default_rng(n); inc = r.random((n * m, 3)) - 0.5; u, v = (X * n) % 1 - 0.5, (Y * m) % 1 - 0.5
            alt += p * (inc[q, 2] + 0.9 * (inc[q, 0] * u + inc[q, 1] * v))[iy, ix]; fres = np.maximum(fres, p * 1.7 * np.clip(1 - (d2 - d1) * 9, 0, 1)[iy, ix]); lado += p * (r.random(n * m)[q])[iy, ix]
        cam = np.sin(2 * np.pi * (Y * 7 + X * 2) + 1.6 * ruido(g, 1.6, 1, 14)); gr = ruido(g, 0.7, 12); veio = np.clip(1 - np.abs(ruido(g, 1.5, 1, 30)) * 16, 0, 1) * 0.5
        c = rampa(0.15 + 0.75 * lado + 0.10 * cam, tom(.40, .37, .34), tom(.66, .62, .57)) * (1 + 0.07 * gr)[..., None]; fer = np.clip(ruido(g, 1.7, 1, 20) - 0.7, 0, 1)[..., None]
        c = c * (1 - 0.35 * fer) + tom(.52, .33, .19) * 0.35 * fer; c = (c + 0.16 * veio[..., None]) * (1 - 0.55 * np.clip(fres, 0, 1))[..., None]; return c, relevo(0.5 + 0.8 * alt - 0.25 * fres + 0.015 * gr + 0.02 * cam, 7)
    if nome == "terra_solta":  # chão de obra e de pedreira: terra vermelha pisada, pedrinha e marca de esteira apagada
        d1, _, q1 = celulas(g, 30); d2, _, q2 = celulas(np.random.default_rng(7), 64); r = ruido(g, 1.3, 1, 90); f = ruido(g, 0.5, 40)
        p1 = np.clip(1 - d1 * 2.6, 0, 1) ** 0.5 * (g.random(900)[q1] > 0.62); p2 = np.clip(1 - d2 * 2.4, 0, 1) ** 0.5 * (g.random(4096)[q2] > 0.55); est = np.clip(np.sin(2 * np.pi * Y * 24) * 1.5, -1, 1) * np.clip(ruido(np.random.default_rng(3), 1.6, 1, 6), 0, 1)
        c = rampa(0.5 + 0.17 * r + 0.05 * f + 0.05 * est, tom(.42, .25, .15), tom(.66, .44, .29)); pd = np.maximum(p1, p2 * 0.8)[..., None] > 0.25; tp = rampa(g.random(900)[q1], tom(.46, .40, .34), tom(.70, .62, .54))
        return np.where(pd, tp * (0.72 + 0.28 * np.maximum(p1, p2))[..., None], c), relevo(0.4 + 0.10 * r + 0.03 * f + 0.05 * est + 0.32 * p1 + 0.16 * p2, 3.0)
    if nome == "asfalto_gasto":  # brita aparecendo, trinca em pele de jacaré e emenda de piche
        n = 120; d1, d2, q = celulas(g, n); h = g.random(n * n)[q]; b = np.clip((d2 - d1) * 2.4, 0, 1); nu = np.clip(0.5 + 0.5 * ruido(g, 1.5, 1, 16), 0, 1)
        a1, a2, _ = celulas(np.random.default_rng(9), 9); w = 0.03 * ruido(g, 1.1, 4, 90); tr = np.clip(1 - (a2 - a1 + w) * 16, 0, 1) * np.clip(ruido(np.random.default_rng(12), 1.6, 1, 5) + 0.3, 0, 1)
        lin = np.abs(X - 0.5 + 0.035 * np.sin(2 * np.pi * Y) + 0.012 * ruido(g, 1.2, 2, 30)); pic = np.clip((0.011 - lin) * 260, 0, 1); c = (0.46 + (0.12 + 0.24 * nu) * h * h) * (0.72 + 0.28 * b) * (1 - 0.42 * tr) * (1 - 0.42 * pic)
        return np.dstack([c, c * 0.985, c * 0.955]), relevo(b * (0.35 + 0.5 * h * nu) * (1 - tr) * (1 - pic) + 0.35 * pic, 2.2)
    if nome == "reboco_velho":  # pintura descascada: a massa crua aparece, com bolha e risco fino
        m1 = ruido(g, 1.25, 2, 120); des = np.clip((m1 - 1.05) * 7, 0, 1); bor = np.clip(1 - np.abs(m1 - 1.05) * 9, 0, 1); f = ruido(g, 0.6, 24); tr = np.clip(1 - np.abs(ruido(np.random.default_rng(5), 1.4, 1, 40)) * 26, 0, 1) * np.clip(ruido(np.random.default_rng(6), 1.6, 1, 6), 0, 1)
        c = rampa(0.55 + 0.06 * ruido(g, 1.5, 1, 20) + 0.04 * f, tom(.70, .69, .66), tom(.84, .83, .80)); massa = rampa(0.5 + 0.2 * f, tom(.47, .43, .38), tom(.58, .54, .48))
        c = (c + (massa - c) * des[..., None]) * (1 - 0.22 * bor * (1 - des) - 0.45 * tr)[..., None]; return c, relevo(0.6 - 0.22 * des + 0.05 * bor + 0.03 * f * (1 + des) - 0.2 * tr, 3.2)
    if nome == "madeira":
        n = 5; fx = X * n; k = fx.astype(int); e = np.clip(np.minimum(fx % 1, 1 - fx % 1) * 30, 0, 1); v = ruido(g, 1.0, 3, N, 1.0, 14.0)
        c = rampa(0.5 + 0.22 * v + 0.35 * (g.random(n)[k] - 0.5), tom(.34, .20, .11), tom(.62, .41, .24)); return c * (0.35 + 0.65 * e)[..., None], relevo(0.7 * e + 0.05 * v, 2.4)
    if nome == "metal":
        o = np.sin(2 * np.pi * Y * 12); c = 0.62 + 0.10 * o + 0.03 * ruido(g, 1.4, 1, 40, 0.3) - 0.05 * np.clip(ruido(g, 1.5, 2, 30) - 1, 0, 2); return np.dstack([c, c, c * 1.01]), relevo(0.5 + 0.4 * o, 3)
    if nome == "casca":
        v = ruido(g, 1.0, 5, N, 1.0, 4.0); f = 1 - np.clip(np.abs(ruido(g, 1.2, 4, 60, 1.0, 5.0)) * 2.2, 0, 1); c = rampa(0.5 + 0.2 * v - 0.5 * f, tom(.30, .22, .15), tom(.62, .52, .42)); return c, relevo(0.6 - 0.45 * f + 0.05 * v, 4)
    if nome == "grama":
        im = Image.new("RGB", (N * 2, N * 2), (46, 58, 24)); h = Image.new("L", im.size, 40); d, dh = ImageDraw.Draw(im), ImageDraw.Draw(h)
        for i in range(15000):
            t = i / 15000; x, y = g.random(2) * N * 2; an, l = g.random() * 6.283, 22 + 40 * g.random(); v = 0.45 + 0.75 * t * (0.6 + 0.4 * g.random()); sec = g.random() < 0.16
            cor = tuple(int(min(255, v * k)) for k in ((186, 168, 96) if sec else (112 + 40 * g.random(), 148, 52)))
            for ox in (0, -N * 2, N * 2):
                for oy in (0, -N * 2, N * 2):
                    q = [(x + ox, y + oy), (x + ox + np.cos(an) * l, y + oy + np.sin(an) * l)]
                    if max(q[0][0], q[1][0]) > -4 and min(q[0][0], q[1][0]) < N * 2 + 4: d.line(q, cor, 3); dh.line(q, int(60 + 190 * t), 3)
        return np.asarray(im.resize((N, N), Image.LANCZOS)) / 255.0, relevo(np.asarray(h.resize((N, N), Image.LANCZOS)) / 255.0, 1.6)
    if nome == "folhagem":
        im, h = Image.new("RGB", (N * 2, N * 2), (18, 28, 10)), Image.new("L", (N * 2, N * 2), 10); fotos = recortes("folha_b", 3, 2)[1:] + recortes("folha_a", 3, 3); colar(im, h, fotos, g, 1500, None, (60, 104)) if fotos else folhas(im, h, g, 1500, None, (30, 62)); return np.asarray(im.resize((N, N), Image.LANCZOS)) / 255.0, relevo(np.asarray(h.resize((N, N), Image.LANCZOS)) / 255.0, 2.2)
    raise SystemExit(f"camada desconhecida: {nome}")


def folhas(im, h, g, quantas, raio, tam, flor=False):
    """Folhas (ou pétalas) com nervura, das de trás (escuras) às da frente. raio = None: enche a imagem e dá a volta; senão um ramo redondo."""
    W = im.size[0]; d = ImageDraw.Draw(im); dh = ImageDraw.Draw(h) if h else None
    for i in range(quantas):
        t = i / quantas; an = g.random() * 6.283
        if raio is None: x, y = g.random(2) * W
        else: r = raio * np.sqrt(g.random()) * (0.80 + 0.20 * np.sin(an * 9 + 1) * np.cos(an * 4)); x, y = W / 2 + np.cos(an) * r, W / 2 + np.sin(an) * r; an += (g.random() - 0.5) * 1.6
        l = tam[0] + (tam[1] - tam[0]) * g.random(); lg = l * (0.62 if flor else 0.27); v = (0.42 + 0.68 * t) * (0.85 + 0.3 * g.random()); u = g.random()
        base = (235 - 20 * u, 225 - 30 * u, 235) if flor else (118 + 50 * u, 156 + 20 * u, 58 + 20 * u); ca, sa = np.cos(an), np.sin(an)
        P = lambda a, b: (x + ca * a * l - sa * b * lg, y + sa * a * l + ca * b * lg)
        lados = [[P(0, 0), P(.25, s * .8), P(.55, s), P(.85, s * .45), P(1.05, 0)] for s in (-1, 1)]
        for ox in ((0, -W, W) if raio is None else (0,)):
            for oy in ((0, -W, W) if raio is None else (0,)):
                for k, q in enumerate(lados):
                    q2 = [(a + ox, b + oy) for a, b in q]; c = tuple(int(min(255, z * v * (1.0 if k else 0.84))) for z in base); d.polygon(q2, c if im.mode == "RGB" else c + (255,))
                    if dh: dh.polygon(q2, int(60 + 150 * t + 30 * k))
                if not flor: d.line([(a + ox, b + oy) for a, b in (P(0, 0), P(.95, 0))], tuple(int(min(255, z * v * 1.25)) for z in base) + (() if im.mode == "RGB" else (255,)), 2)


def recortes(nome, colunas, linhas):
    """Folhas soltas de uma prancha CC0 (fontes/NOME), cada uma aparada, com o cabo para baixo."""
    p = os.path.join(AQUI, "fontes", nome)
    if not os.path.exists(os.path.join(p, "recorte.jpg")): return []
    im = Image.open(os.path.join(p, "cor.jpg")).convert("RGB"); im.putalpha(Image.open(os.path.join(p, "recorte.jpg")).convert("L")); W, H = im.size; r = []
    for b in range(linhas):
        for a in range(colunas):
            q = im.crop((a * W // colunas, b * H // linhas, (a + 1) * W // colunas, (b + 1) * H // linhas)); cx = q.getchannel("A").point(lambda v: 255 if v > 90 else 0).getbbox()
            if cx: r.append(q.crop(cx))
    return r


def colar(im, h, folhas_, g, quantas, raio, tam):
    """Cola folhas de foto, das de trás (escuras) às da frente. raio = None: enche a imagem e dá a volta. h: altura, para o relevo."""
    W = im.size[0]
    for i in range(quantas):
        t = i / quantas; an = g.random() * 6.283
        if raio is None: x, y = g.random(2) * W; gira = g.random() * 360
        else:
            r = raio * np.sqrt(g.random()) * (0.78 + 0.22 * np.sin(an * 6 + 1)); x, y = W / 2 + np.cos(an) * r, W / 2 + np.sin(an) * r; gira = -np.degrees(an) - 90 + (g.random() - 0.5) * 110
        f = folhas_[int(g.random() ** 1.6 * len(folhas_))]; l = tam[0] + (tam[1] - tam[0]) * g.random(); q = f.resize((max(4, int(f.size[0] * l / f.size[1] * (0.6 + 0.4 * g.random()))), int(l)), Image.LANCZOS)
        a = np.asarray(q).astype(float); v = (0.40 + 0.72 * t) * (0.86 + 0.28 * g.random()); u = g.random(); a[..., :3] *= v * np.array([0.88 + 0.34 * u, 1.0, 0.86 + 0.2 * u]); lado = np.linspace(0, 1, a.shape[1]) < 0.5; a[:, lado, :3] *= 0.86
        q = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA").rotate(gira, Image.BICUBIC, True); w, k = q.size
        alt = Image.new("L", q.size, int(50 + 190 * t)) if h else None
        for ox in ((0, -W, W) if raio is None else (0,)):
            for oy in ((0, -W, W) if raio is None else (0,)):
                p = (int(x - w / 2 + ox), int(y - k / 2 + oy))
                if p[0] < W and p[1] < W and p[0] + w > 0 and p[1] + k > 0:
                    if im.mode == "RGBA": im.alpha_composite(q.crop((max(0, -p[0]), max(0, -p[1]), w, k)), (max(0, p[0]), max(0, p[1])))
                    else: im.paste(q, p, q)
                    if h: h.paste(alt, p, q.getchannel("A"))


def sangrar(im):
    """Reduz para N e espalha a cor das folhas para fora do recorte: a redução na placa não puxa preto para a borda."""
    a = np.asarray(im.resize((N, N), Image.LANCZOS)).astype(float); m = a[..., 3] > 128
    for _ in range(24):
        s = sum(np.roll(np.roll(a[..., :3] * m[..., None], i, 0), j, 1) for i in (-1, 0, 1) for j in (-1, 0, 1)); q = sum(np.roll(np.roll(m.astype(float), i, 0), j, 1) for i in (-1, 0, 1) for j in (-1, 0, 1))
        novo = (~m) & (q > 0); a[novo, :3] = (s[novo] / q[novo][:, None]); m |= novo
    a[~m, :3] = a[m, :3].mean(0); return a


def ramo(nome):
    g = np.random.default_rng(97 + (nome == "ramo_flor")); W = N * 2; im = Image.new("RGBA", (W, W), (0, 0, 0, 0)); d = ImageDraw.Draw(im); flor = nome == "ramo_flor"
    if nome == "capim": # touceira: lâminas de foto abrindo em leque do pé
        laminas = recortes("capim", 9, 1)
        for i in range(70):
            t = i / 70; x = W * (0.5 + (g.random() - 0.5) * 0.5); an = (x / W - 0.5) * 70 + (g.random() - 0.5) * 40; l = int(W * (0.45 + 0.45 * g.random())); v = 0.5 + 0.6 * t
            if not laminas: d.line([(x, W), (x + np.sin(np.radians(an)) * l, W - np.cos(np.radians(an)) * l)], (int(110 * v), int(140 * v), int(50 * v), 255), 12); continue
            f = laminas[int(g.random() * len(laminas))]; a = np.asarray(f.resize((max(8, f.size[0] * l // f.size[1]), l), Image.LANCZOS)).astype(float); a[..., :3] *= v * 1.5
            q = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA"); tela = Image.new("RGBA", (2 * l, 2 * l)); tela.paste(q, (l - q.size[0] // 2, 0)); q = tela.rotate(-an, Image.BICUBIC); x0, y0 = int(x - l), W - l
            im.alpha_composite(q.crop((max(0, -x0), 0, 2 * l, l)), (max(0, x0), y0))
        a = sangrar(im); return a[::-1]
    for k in range(16):
        a = k / 16 * 6.283 + g.random() * 0.3; r = W * (0.28 + 0.12 * g.random()); d.line([(W / 2, W / 2), (W / 2 + np.cos(a) * r, W / 2 + np.sin(a) * r)], (74, 58, 40, 255), 5)
    fotos = [] if flor else recortes("folha_b", 3, 2)[1:] + recortes("folha_a", 3, 3)
    if fotos: colar(im, None, fotos, g, 430, W * 0.42, (74, 136))
    else: folhas(im, None, g, 760 if flor else 620, W * 0.44, (22, 44) if flor else (42, 84), flor)
    return sangrar(im)


def de_foto(pasta):
    """Foto CC0: linha 0 da textura = pé da parede (por isso vira de cabeça para baixo; o verde do normal OpenGL já aponta para cima)."""
    abre = lambda f: np.asarray(Image.open(os.path.join(pasta, f)).convert("RGB").resize((N, N), Image.LANCZOS))[::-1] / 255.0
    n = abre("normal.jpg"); ao = abre("ao.jpg")[..., 0] if os.path.exists(os.path.join(pasta, "ao.jpg")) else np.ones((N, N)); return abre("cor.jpg"), np.dstack([n[..., 0], n[..., 1], ao])


def main():
    saida = sys.argv[1] if len(sys.argv) > 1 else os.path.join(AQUI, "../../cpp/data/materiais"); quais = sys.argv[2:] or CAMADAS; os.makedirs(saida, exist_ok=True)
    for nome in quais:
        if nome == "agua":
            Image.fromarray((np.clip(agua(), 0, 1) * 255).astype(np.uint8)).save(os.path.join(saida, "agua_cor.jpg"), quality=92, subsampling=0); continue
        if nome in ("ramo", "ramo_flor", "capim"):
            a = ramo(nome); lum = (a[..., :3] @ [.299, .587, .114])[a[..., 3] > 128].mean(); a[..., :3] *= 128 / lum; Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(saida, nome + "_cor.png"), optimize=True); continue
        foto = os.path.join(AQUI, "fontes", nome); cor, rel = de_foto(foto) if os.path.exists(os.path.join(foto, "cor.jpg")) else desenhar(nome)
        cor = np.clip(cor, 0, 1); lum = cor @ [.299, .587, .114]; larga = borra(lum, 90); cor = cor * (lum.mean() / np.maximum(larga, 0.05))[..., None]  # sem manchas grandes: elas denunciam a repetição
        cor += ((cor @ [.299, .587, .114])[..., None] - cor) * PINTADAS.get(nome, 0); rel[..., 2] = np.clip(rel[..., 2] / np.percentile(rel[..., 2], 85), 0, 1)
        cor *= 0.5 / (cor @ [.299, .587, .114]).mean()
        Image.fromarray((np.clip(cor, 0, 1) * 255).astype(np.uint8)).save(os.path.join(saida, nome + "_cor.jpg"), quality=88)
        Image.fromarray((np.clip(rel, 0, 1) * 255).astype(np.uint8)).save(os.path.join(saida, nome + "_rel.jpg"), quality=90)


if __name__ == "__main__":
    main()
