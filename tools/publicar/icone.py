#!/usr/bin/env python3
"""
Ícones do jogo (navegador e Android): balão de conversa com "RJ" e o cacho de uva, sobre a serra no pôr do sol.
É o mesmo desenho do letreiro do título (cpp/src/ui/Titulo.hpp, logo).   pip install pillow; python3 tools/publicar/icone.py
"""
import os
from PIL import Image, ImageDraw, ImageFont
RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
N = 2048
CEU = [(0.0, (36, 18, 74)), (0.45, (150, 45, 110)), (0.75, (240, 110, 70)), (1.0, (255, 190, 90))]
im = Image.new('RGB', (N, N)); d = ImageDraw.Draw(im)
for y in range(N):
    t = min(1, y / (N * 0.8)); k = next(i for i in range(3) if t <= CEU[i + 1][0]); (a, ca), (b, cb) = CEU[k], CEU[k + 1]; f = (t - a) / (b - a)
    d.line([(0, y), (N, y)], fill=tuple(round(p + (q - p) * f) for p, q in zip(ca, cb)))
u = N / 100
d.polygon([(p[0] * u, p[1] * u) for p in [(0, 84), (16, 74), (30, 80), (48, 70), (66, 79), (82, 72), (100, 80), (100, 100), (0, 100)]], fill=(28, 14, 54))
def balao(dx, cor):
    d.rounded_rectangle([(12 + dx) * u, (18 + dx) * u, (88 + dx) * u, (64 + dx) * u], radius=14 * u, fill=cor)
    d.polygon([((22 + dx) * u, (60 + dx) * u), ((19 + dx) * u, (80 + dx) * u), ((40 + dx) * u, (62 + dx) * u)], fill=cor)
balao(1.6, (28, 12, 48)); balao(0, (255, 200, 61))
f = ImageFont.truetype(os.path.join(RAIZ, 'cpp/data/fonts/Inter-Bold.otf'), int(44 * u))
d.text((50 * u, 41 * u), 'RJ', font=f, fill=(42, 22, 80), anchor='mm')
r, x0, y0 = 3.4, 67.5, 70.5
d.polygon([((x0 + 6) * u, (y0 - 2) * u), ((x0 + 13) * u, (y0 - 8.5) * u), ((x0 + 4) * u, (y0 - 8) * u)], fill=(111, 191, 74))
for l in range(3):
    for k in range(3 - l):
        x, y = x0 + r * (1.7 * k + 0.85 * l), y0 + r * 1.5 * l
        d.ellipse([(x - r) * u, (y - r) * u, (x + r) * u, (y + r) * u], fill=(123, 63, 181), outline=(42, 22, 80), width=int(0.5 * u))
        d.ellipse([(x - r * .6) * u, (y - r * .6) * u, (x - r * .1) * u, (y - r * .1) * u], fill=(217, 184, 245))
for n in (192, 512): im.resize((n, n), Image.LANCZOS).save(os.path.join(RAIZ, f'public/icons/icon-{n}.png'))
