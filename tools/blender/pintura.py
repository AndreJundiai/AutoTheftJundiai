"""Textura de cada pessoa: percorre o atlas (UV) e pinta cada ponto a partir da posição 3D dele no corpo (pele, boca, sobrancelha,
barba, cabelo, tecido, costuras, botões, estampas e sombra de contato)."""
import functools

import numpy as np
from PIL import Image, ImageFilter

import humano as H
from humano import ruido, suave

PELE, CAMISA, CALCA, SAPATO, SAIA, CABELO, OLHO, CHAPEU, ORBITA, OCULOS, AVENTAL = range(11)


def rgb(h):
    return np.array([int(h[i:i + 2], 16) for i in (1, 3, 5)], float)


@functools.lru_cache(8)
def mascara(nome):
    im = Image.open(f'{H.DADOS}/textures/mpfb_{nome}.jpg').convert('L').resize((1024, 1024)).filter(ImageFilter.GaussianBlur(1.5))
    return np.asarray(im, float) / 255


def amostra(m, uv):
    n = len(m)
    return m[np.clip(((1 - uv[:, 1]) * n).astype(int), 0, n - 1), np.clip((uv[:, 0] * n).astype(int), 0, n - 1)]


def rasteriza(R, uv, tris, atr):
    """uv (n,2) e atributos (n,k) por canto; devolve o atlas (R,R,k) e a máscara do que foi coberto."""
    out = np.zeros((R, R, atr.shape[1]), 'f4')
    tem = np.zeros((R, R), bool)
    P = np.stack([uv[:, 0] * R - 0.5, (1 - uv[:, 1]) * R - 0.5], 1)
    for t in tris:
        a, b, c = P[t]
        x0, x1 = max(int(min(a[0], b[0], c[0])), 0), min(int(max(a[0], b[0], c[0])) + 2, R)
        y0, y1 = max(int(min(a[1], b[1], c[1])), 0), min(int(max(a[1], b[1], c[1])) + 2, R)
        d = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if abs(d) < 1e-9 or x1 <= x0 or y1 <= y0:
            continue
        X, Y = np.meshgrid(np.arange(x0, x1), np.arange(y0, y1))
        w1 = ((X - a[0]) * (c[1] - a[1]) - (Y - a[1]) * (c[0] - a[0])) / d
        w2 = ((b[0] - a[0]) * (Y - a[1]) - (b[1] - a[1]) * (X - a[0])) / d
        m = (w1 > -0.02) & (w2 > -0.02) & (w1 + w2 < 1.02)
        if m.any():
            w1, w2 = w1[m][:, None], w2[m][:, None]
            out[Y[m], X[m]] = (1 - w1 - w2) * atr[t[0]] + w1 * atr[t[1]] + w2 * atr[t[2]]
            tem[Y[m], X[m]] = True
    return out, tem


def mist(c, d, k):
    k = np.clip(k, 0, 1)[:, None]
    return c * (1 - k) + d * k


def pinta(pessoa, medidas, A, tem, parte):
    """A: (R,R,...) com pos 0:3, normal 3:6, uv original 6:8, sombra 8, local u,v 9:11. Devolve a imagem (R,R,3) uint8."""
    R = len(A)
    img = np.full((R, R, 3), 128.0)
    q = pessoa
    ey, ex, ez = medidas['olho'][1], medidas['olho'][0], medidas['olho'][2]
    J = medidas['J']
    for k in range(11):
        sel = tem & (parte == k)
        if not sel.any():
            continue
        a = A[sel]
        P, N, uv0, ao, L = a[:, :3], a[:, 3:6], a[:, 6:8], a[:, 8], a[:, 9:11]
        ax = np.abs(P[:, 0])
        n1 = ruido(P, 0.045, 1)
        fino = ruido(P, 0.0032, 2)
        if k in (PELE, ORBITA):
            tom = rgb(q['pele'])
            c = np.tile(tom, (len(P), 1)) * (0.955 + 0.06 * n1 + 0.05 * fino)[:, None]
            sangue = tom * [1.04, 0.80, 0.78]
            dy, frente = P[:, 1] - ey, suave(ez - 0.055, ez - 0.02, P[:, 2])
            rosto = suave(J[4, 1] - 0.02, J[4, 1], P[:, 1])
            for cx, cy, r, f in ((0.040, -0.037, 0.024, 0.22), (0.0, -0.036, 0.013, 0.28), (0.0, -0.105, 0.02, 0.2)):  # bochechas, nariz, queixo
                c = mist(c, sangue, f * np.exp(-((ax - cx) ** 2 + (dy - cy) ** 2) / r**2) * frente * rosto)
            c = mist(c, sangue, 0.6 * amostra(mascara('ears'), uv0))
            c = mist(c, sangue, 0.35 * suave(0.6, 0.95, np.abs(P @ [0, 0, 0] + ruido(P, 0.02, 5))) * (P[:, 1] < J[8, 1] + 0.02))  # dedos
            c = mist(c, tom * 0.62, 0.35 * np.exp(-(((ax - ex) / 0.018) ** 2 + ((dy + 0.017) / 0.007) ** 2)) * frente)  # olheiras
            # olhos: pálpebra e cílios
            do = np.linalg.norm(P - [0, 0, 0] - np.stack([np.sign(P[:, 0]) * ex, np.full(len(P), ey), np.full(len(P), medidas['olhoC'])], 1), axis=1)
            perto = suave(1.28, 1.06, do / medidas['olhoR']) * frente
            c = mist(c, tom * (0.32 if q.get('mulher') else 0.5), perto * np.where(dy > -0.002, 0.95, 0.45))
            c = mist(c, tom * 0.72, 0.5 * suave(1.75, 1.25, do / medidas['olhoR']) * frente * (dy > 0))
            if q.get('mulher') and q.get('sombra'):
                c = mist(c, rgb(q['sombra']), 0.5 * suave(1.7, 1.2, do / medidas['olhoR']) * frente * (dy > 0.002))
            # boca
            lab = amostra(mascara('lips'), uv0)
            c = mist(c, rgb(q['batom']) if q.get('batom') else tom * [0.90, 0.60, 0.60], lab * (0.85 if q.get('batom') else 0.75))
            cb = rgb(q.get('barbaCor', q['cabelo']['cor']))
            cs = rgb(q.get('sobrancelha', q['cabelo']['cor'])) * 0.85
            # sobrancelha
            u = (ax - (ex - 0.017)) / 0.046
            esp = (0.0033 if q.get('mulher') else 0.0052) * (1 - 0.55 * np.clip(u, 0, 1)) * suave(-0.08, 0.10, u) * suave(1.02, 0.85, u)
            arco = 0.0185 + 0.0060 * np.sin(np.clip(u, 0, 1) * 2.4)
            pelo = 0.75 + 0.5 * ruido(P * [1, 0.4, 1], 0.0016, 3)
            c = mist(c, cs, suave(1.25, 0.7, np.abs(dy - arco) / np.maximum(esp, 1e-4)) * (esp > 4e-4) * pelo * 0.9 * suave(ez - 0.05, ez - 0.03, P[:, 2]))
            # barba
            b = q.get('barba', 0)
            if b:
                cont = suave(-0.030, -0.052, dy) * suave(J[3, 1] + 0.015, J[3, 1] + 0.045, P[:, 1] + 0.25 * (P[:, 2] - J[3, 2] - 0.05)) * suave(ez - 0.115, ez - 0.095, P[:, 2])
                lado = np.where(P[:, 2] > ez - 0.045, suave(-0.045, -0.058, dy + 0.35 * np.maximum(ax - 0.022, 0)), 1)
                bigode = suave(0.031, 0.019, ax) * suave(-0.0475, -0.0535, dy + 0.16 * ax) * suave(-0.0675, -0.0625, dy + 0.22 * ax) * (0.55 + 0.45 * suave(0.0, 0.004, ax))
                m = np.maximum(cont * lado, bigode) if b < 2 else bigode
                m = m * (1 - lab)
                dens = {0.5: 0.30, 1: 0.72, 2: 0.80}.get(b, b)
                c = mist(c, cb, m * dens * np.clip(0.35 + 1.0 * ruido(P * [1, 0.35, 1], 0.0018, 4), 0, 1))
            # cabelo na própria pele da cabeça (a mesma malha, com volume)
            ch = medidas['cabelo'](P, amostra(mascara('ears'), uv0))
            m = suave(0.30, 0.62, ch + 0.30 * (ruido(P * [1, 0.35, 1], 0.0045, 6) - 0.5))
            if m.max() > 0:
                c = mist(c, fios(P, q, medidas), m * (0.80 if q['cabelo']['estilo'] == 'raspado' else 1.0))
            if k == ORBITA:
                c *= 0.45
            c *= (0.60 + 0.40 * ao)[:, None]
        elif k == CABELO:
            c = fios(P, q, medidas) * (0.78 + 0.22 * ao)[:, None]
        elif k == OLHO:
            d = np.degrees(np.arccos(np.clip(N[:, 2], -1, 1)))
            c = np.tile([226.0, 220, 214], (len(P), 1))
            iris = rgb(q.get('olhos', '#4a2f1c'))
            c = mist(c, iris * 0.45, suave(29, 25, d))
            c = mist(c, iris * (0.85 + 0.5 * ruido(N, 0.08, 7))[:, None], suave(25, 22, d))
            c = mist(c, rgb('#0a0808'), suave(12, 9.5, d))
            c *= (0.62 + 0.38 * suave(0.55, 0.15, N[:, 1]))[:, None]
            c = mist(c, rgb('#ffffff'), 0.8 * suave(0.065, 0.045, np.hypot(N[:, 0] - 0.12, N[:, 1] - 0.15)))
        elif k == SAPATO:
            s = q['sapato']
            c = np.tile(rgb(s['cor']), (len(P), 1)) * (0.93 + 0.12 * fino)[:, None]
            sola = suave(0.027, 0.023, P[:, 1])
            c = mist(c, rgb(s.get('sola', '#d8d8d4')), sola)
            c *= (1 - 0.35 * np.exp(-((P[:, 1] - 0.0255) / 0.0022) ** 2))[:, None]
            if s.get('tenis'):  # cadarço e biqueira
                pe = L[:, 0]
                lace = (np.abs(L[:, 1] - 0.5) < 0.085) & (pe > 0.40) & (pe < 0.70) & (np.sin(pe * 150) > 0.2)
                c = np.where(lace[:, None], rgb('#eeeeea'), c)
                c = mist(c, rgb(s.get('faixa', s['cor'])), suave(0.03, 0.02, np.abs(pe - 0.45 - 0.35 * (P[:, 1] - 0.05) / 0.05 * 0.3)) * (np.abs(L[:, 1] - 0.5) > 0.2) * (P[:, 1] > 0.03))
            c *= (0.55 + 0.45 * ao)[:, None]
        elif k == OCULOS:
            c = np.tile(rgb('#1c1c20'), (len(P), 1))
        elif k == CHAPEU:
            h = q['chapeu']
            c = np.tile(rgb(h['cor']), (len(P), 1))
            if h['tipo'] == 'palha':
                r, an = np.hypot(P[:, 0], P[:, 2] - J[4, 2]), np.arctan2(P[:, 0], P[:, 2] - J[4, 2])
                c *= (0.80 + 0.14 * (np.sin(r * 900 + P[:, 1] * 900) > 0) + 0.10 * (np.sin(an * 60) > 0))[:, None]
                c = mist(c, rgb(h.get('fita', '#5a2a1c')), (np.abs(P[:, 1] - medidas['aba'] - 0.018) < 0.012) * (r < 0.125))
            else:
                an = np.arctan2(P[:, 0], P[:, 2] - J[4, 2])
                c *= (1 - 0.25 * (np.abs(np.sin(an * 3)) < 0.03) + 0.05 * fino)[:, None]
                if h.get('logo'):
                    c = mist(c, rgb(h['logo']), suave(0.024, 0.021, np.hypot(P[:, 0], (P[:, 1] - ey - 0.088) * 1.4)) * (P[:, 2] > ez - 0.06))
            c *= (0.6 + 0.4 * ao)[:, None]
        else:
            c = tecido(k, q, medidas, P, N, ax, n1, fino, ao)
        img[sel] = c
    # sangria: espalha a cor para fora das ilhas (evita borda cinza nos mipmaps)
    im = Image.fromarray(np.clip(img, 0, 255).astype('u1'))
    cheio = tem.copy()
    arr = np.asarray(im).astype(float)
    for _ in range(10):
        s = np.zeros_like(arr)
        n = np.zeros(cheio.shape)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            s += np.roll(arr * cheio[..., None], (dy, dx), (0, 1))
            n += np.roll(cheio, (dy, dx), (0, 1))
        novo = ~cheio & (n > 0)
        arr[novo] = s[novo] / n[novo][:, None]
        cheio |= novo
    return np.clip(arr, 0, 255).astype('u1')


def fios(P, q, med):
    J, h = med['J'], q['cabelo']
    an = np.arctan2(P[:, 0], P[:, 2] - J[4, 2])
    y = P[:, 1]
    if h['estilo'] in ('black', 'crespo', 'raspado'):
        r = ruido(P, 0.0055, 8) * 0.6 + ruido(P, 0.0025, 9) * 0.4
        k = 0.62 + 0.75 * r
    else:
        r = 0.5 * ruido(np.stack([an * 9 + 0.8 * ruido(P, 0.05, 11), y * 2.0, an * 0], 1), 0.11, 9) + 0.5 * ruido(np.stack([an * 26, y * 3.0, an * 0], 1), 0.13, 10)
        k = 0.60 + 0.80 * r
        k = k * (1 + 0.22 * np.exp(-((y - med['topo'] + 0.045 + 0.012 * r) / 0.018) ** 2))  # brilho
    c = rgb(h['cor'])[None] * k[:, None]
    if h.get('grisalho'):
        c = mist(c, rgb('#c9c6c0') * k[:, None], h['grisalho'] * suave(0.35, 0.7, ruido(np.stack([an * 14, y * 2, an * 0], 1), 0.12, 12)))
    return c


def tecido(k, q, med, P, N, ax, n1, fino, ao):
    J = med['J']
    y, z = P[:, 1], P[:, 2]
    frente = N[:, 2] > 0
    larg = np.array([1.0, 0.42, 1.0])
    # dobras do pano: ruído achatado, visto como se a luz viesse de cima
    dob = lambda Q: ruido(Q * larg, 0.030, 13) + 0.5 * ruido(Q * larg, 0.014, 14)
    luz = dob(P + [0, 0.004, 0]) - dob(P - [0, 0.004, 0])
    joelho, cot = J[14], J[7]
    R3 = np.stack([ax, y, z], 1)

    def prega(c, raio, giro, passo, forca):
        # vincos em leque a partir de um ponto de tração: claro de um lado, escuro do outro
        d = R3 - np.asarray(c)
        dist = np.linalg.norm(d, axis=1)
        an = np.arctan2(d[:, 1], d[:, 0] * giro + 0.5 * d[:, 2])
        fase = an * passo + 5.0 * ruido(P, 0.05, 31) + dist * 30
        return forca * np.sin(fase) * np.abs(np.sin(fase)) * np.exp(-((dist - raio * 0.55) / (raio * 0.5)) ** 2)
    axila = [J[6, 0] * 0.85, J[6, 1] - 0.09, J[6, 2] + 0.02]
    pregas = prega(axila, 0.17, 1, 6, 0.13) + prega(cot, 0.10, 1, 5, 0.17) if k == CAMISA else prega(joelho, 0.13, 1, 5, 0.13) + prega([0.02, J[0, 1] - 0.05, J[0, 2] + 0.06], 0.16, 1, 7, 0.15)
    if k == CAMISA:  # o pano se junta em ondas deitadas logo acima da barra
        pregas = pregas + 0.10 * np.sin(y * 150 + 6 * ruido(P, 0.06, 33) + 5 * ax) * np.exp(-((y - med['cintura'] - 0.03) / 0.05) ** 2) * (med['braco'](P) <= 0)
    else:  # e em volta do tornozelo
        pregas = pregas + 0.12 * np.sin(y * 170 + 6 * ruido(P, 0.05, 33) + 9 * P[:, 0]) * suave(J[15, 1] + 0.14, J[15, 1] + 0.02, y) * (k == CALCA)
    onde = 0.35 + 0.65 * np.exp(-((y - joelho[1]) / 0.07) ** 2) * (ax > 0.03) + 0.9 * np.exp(-((np.linalg.norm(np.stack([ax, y, z], 1) - cot, axis=1)) / 0.07) ** 2) + 0.4 * np.exp(-((y - J[0, 1] - 0.05) / 0.05) ** 2)
    if k == CAMISA:
        r = q['camisa']
        base = rgb(r['cor'])
        c = np.tile(base, (len(P), 1))
        e = r.get('estampa')
        braco = med['braco'](P)
        if e == 'listra':
            c = np.where((np.sin(y * 2 * np.pi / 0.052) > 0)[:, None], c, rgb(r['cor2']))
        elif e == 'xadrez':
            a1, a2 = np.sin(y * 2 * np.pi / 0.045) > 0.1, np.sin((P[:, 0] + 0.4 * z) * 2 * np.pi / 0.045) > 0.1
            c = c * (1 - 0.28 * a1 - 0.28 * a2)[:, None] + rgb(r['cor2']) * (0.20 * a1 * a2)[:, None]
        elif e == 'flor':
            f = ruido(P, 0.016, 21)
            c = np.where((f > 0.66)[:, None], rgb(r['cor2']), np.where((f < 0.27)[:, None], rgb(r.get('cor3', r['cor2'])), c))
        elif e == 'faixa':
            c = np.where((np.abs(y - J[2, 1] - 0.10) < 0.035)[:, None], rgb(r['cor2']), c)
        elif e == 'logo':
            m = suave(0.050, 0.047, np.hypot(P[:, 0], (y - J[2, 1] - 0.13) * 1.25)) * frente * (z > 0.04)
            c = mist(c, rgb(r['cor2']), m * (0.6 + 0.4 * (np.sin(P[:, 0] * 180) * np.sin(y * 210) > -0.2)))
        elif e == 'mangas':
            c = np.where((braco > 0.02)[:, None], rgb(r['cor2']), c)
        elif e == 'colete':  # colete de proteção por cima da farda: placa, costuras deitadas e bolsos na barriga
            alto, baixo = med['gola'] - 0.055, med['cintura'] + 0.015
            m = (braco <= 0.0) & (y > baixo) & (y < alto) & (ax < 0.175 - 0.055 * suave(alto - 0.10, alto, y))
            pano = rgb(r['cor2'])[None] * (1 - 0.22 * (np.abs((y - baixo) % 0.045 - 0.0225) < 0.0022) - 0.20 * ((ax % 0.062 < 0.003) & (y < baixo + 0.13)))[:, None]
            c = np.where(m[:, None], pano, c)
            c = np.where((m & (np.abs(y - J[2, 1] - 0.115) < 0.017) & (ax < 0.075))[:, None], rgb(r.get('cor3', '#c9ccd2')), c)  # faixa lisa no peito, sem letras nem brasão
        t = r['tipo']
        peito, pesc = J[2, 1], med['gola']
        if t in ('social', 'jaqueta', 'polo'):
            meio = np.abs(P[:, 0]) < 0.013
            ate = -9 if t != 'polo' else pesc - 0.13
            m = frente & (z > 0) & (y > ate) & (braco <= 0)
            c = np.where((m & (np.abs(ax - 0.013) < 0.0014))[:, None], c * 0.68, c)
            if t == 'jaqueta':
                c = np.where((m & (ax < 0.004))[:, None], rgb('#8d9096'), c)
            else:
                bot = np.hypot(P[:, 0], (y + 0.02) % 0.078 - 0.039) < 0.0048
                c = np.where((m & meio & bot)[:, None], rgb('#e9e6de') if base.mean() < 150 else base * 0.55, c)
        if t in ('social', 'jaqueta', 'uniforme') and not r.get('semBolso'):
            for s in ((1, -1) if t != 'social' else (1,)):  # bolso do peito
                bx, by = P[:, 0] - s * 0.080, y - peito - 0.105
                bd = np.maximum(np.abs(bx) - 0.036, np.abs(by) - 0.042)
                c = np.where((frente & (z > 0.02) & (np.abs(bd) < 0.0016))[:, None], c * 0.66, c)
        if t in ('blazer', 'aberta'):  # abertura em V com a peça de baixo, lapelas e gravata
            vy = peito - 0.02 if t == 'blazer' else -9
            abre = np.clip((y - vy) * 0.36, 0, 0.075) if t == 'blazer' else np.full(len(P), 0.048)
            m = frente & (z > 0) & (braco <= 0)
            dentro = m & (ax < abre)
            c = np.where((m & (ax < abre + 0.035) & (ax >= abre) & (t == 'blazer') & (y > vy + 0.05))[:, None], c * 0.86, c)
            c = np.where((m & (np.abs(ax - abre) < 0.0022))[:, None], c * 0.45, c)
            c = np.where((m & (t == 'blazer') & (np.abs(ax - abre - 0.035) < 0.0014) & (y > vy + 0.05))[:, None], c * 0.6, c)
            c = np.where(dentro[:, None], rgb(r['baixo']), c)
            if r.get('gravata'):
                gl = 0.013 + 0.10 * np.clip(pesc - 0.06 - y, 0, 0.13)
                c = np.where((dentro & (ax < gl))[:, None], rgb(r['gravata']) * (1 + 0.12 * np.sign(np.sin((P[:, 0] + y) * 420)))[:, None], c)
            c = np.where((m & (t == 'blazer') & (np.abs(y - med['cintura'] - 0.005) < 0.0022) & (ax > 0.06) & (ax < 0.13))[:, None], c * 0.5, c)
        if t == 'moletom':
            bd = np.maximum(ax - 0.115 + 0.35 * np.clip(y - med['cintura'] - 0.02, 0, 1), np.abs(y - med['cintura'] - 0.04) - 0.060)
            c = np.where((frente & (z > 0.02) & (np.abs(bd) < 0.0022))[:, None], c * 0.65, c)
        # gola e punhos
        g = med['corteGola'](P)
        if t in ('polo', 'social', 'uniforme', 'jaqueta'):  # a gola é malha (pessoas._gola): só um tom acima, com pesponto
            c = np.where((g < -0.004)[:, None], c * 1.06, c)
            ao = np.where(g < -0.004, np.maximum(ao, 0.80), ao)
        else:
            c = np.where((g < 0.017)[:, None], (rgb(r['cor2']) if e == 'mangas' else c * 0.88), c)
        if r.get('avental'):
            m = frente & (z > 0.01) & (braco <= 0) & (y < pesc - 0.10) & (ax < 0.12)
            c = np.where(m[:, None], rgb(r['avental']), c)
        solto = 1.0
    elif k == CALCA:
        r = q['calca']
        c = np.tile(rgb(r['cor']), (len(P), 1))
        t = r.get('tipo', 'jeans')
        if t == 'jeans':
            gasto = np.exp(-((y - J[14, 1] - 0.13) / 0.16) ** 2) * suave(0.2, 0.9, N[:, 2])
            c = c * (0.90 + 0.17 * ruido(P * [1, 0.3, 1], 0.0024, 15))[:, None]
            c = mist(c, rgb(r['cor']) * 1.35 + 22, 0.42 * gasto * (0.6 + 0.8 * n1))
        lado = np.abs(N[:, 2]) < 0.10
        c = np.where((lado & (np.abs(N[:, 0]) > 0.8) & (np.abs(N[:, 2]) < 0.035))[:, None], c * 0.72, c)
        cin = med['cintura']
        bolso = np.abs((ax - 0.085) * 0.75 + (y - cin + 0.055) * 1.0) < 0.0016
        c = np.where((frente & bolso & (ax > 0.06) & (ax < 0.15))[:, None], c * 0.6, c)
        if t in ('jeans', 'social'):
            bt = np.maximum(np.abs(ax - 0.075) - 0.045, np.abs(y - cin + 0.10) - 0.05)
            c = np.where((~frente & (np.abs(bt) < 0.0018))[:, None], c * 0.62, c)
        c = np.where((frente & (ax < 0.0016) & (y > cin - 0.17))[:, None], c * 0.55, c)
        if t == 'social':
            c = mist(c, c * 1.18, suave(0.0035, 0.001, np.abs(ax - J[14, 0] - (y - J[14, 1]) * -0.09)) * suave(0.6, 0.95, N[:, 2]) * (y < cin - 0.2))
        if t == 'treino':
            c = np.where((np.abs(N[:, 2]) < 0.16)[:, None], rgb(r.get('cor2', '#f0f0f0')), c)
        solto = 1.0 if t != 'legging' else 0.25
    else:  # saia
        r = q['saia']
        c = np.tile(rgb(r['cor']), (len(P), 1))
        if r.get('estampa') == 'flor':
            f = ruido(P, 0.018, 21)
            c = np.where((f > 0.66)[:, None], rgb(r['cor2']), np.where((f < 0.27)[:, None], rgb(r.get('cor3', r['cor2'])), c))
        an = np.arctan2(P[:, 0], z)
        c = c * (1 + 0.16 * np.sin(an * 16 + 3 * n1) * suave(med['cintura'], med['cintura'] - 0.25, y))[:, None]
        solto = 0.4
    c = c * (0.955 + 0.09 * fino)[:, None]
    c = c * np.clip(1 + 0.75 * luz * onde * solto, 0.66, 1.25)[:, None]
    c = c * (1 + pregas * (1.0 if solto > 0.3 else 0.3))[:, None]
    return c * (0.50 + 0.50 * ao)[:, None]
