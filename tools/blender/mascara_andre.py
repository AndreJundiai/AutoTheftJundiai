"""Mapa da textura do André: diz ao jogo o que cada ponto é, para trocar roupa, cabelo, barba e tatuagem sem outro modelo.

    python tools/blender/mascara_andre.py            # lê andre.glb e grava andre_mapa.png ao lado (precisa de numpy, pillow e opencv)

Rode de novo sempre que `andre.glb` mudar. Canais do PNG (512×512, sem perda):
  R = o que é (PARTES abaixo × 32) · G = altura no corpo, posição ao longo do antebraço ou, no cabelo e na barba, o peso da borda (0..255) · B = ângulo em volta do antebraço;
  no cabelo e na barba, distância ao meio do rosto (0..10 cm)
Quem lê: cpp/src/render/Visual.cpp.
"""
import io
import json
import os
import struct
import sys

import cv2
import numpy as np
from PIL import Image

PARTES = {'nada': 0, 'camisa': 1, 'calca': 2, 'tenis': 3, 'cabelo': 4, 'barba': 5, 'braco_d': 6, 'braco_e': 7}
LADO = 512
RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'public', 'models', 'pessoas')


def abrir(arq):
    b = open(arq, 'rb').read(); n = struct.unpack('<I', b[12:16])[0]; j = json.loads(b[20:20 + n]); base = 28 + n
    tipos = {5126: ('<f4', 4), 5123: ('<u2', 2), 5125: ('<u4', 4), 5121: ('u1', 1)}; comp = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}

    def ler(i):
        a = j['accessors'][i]; v = j['bufferViews'][a['bufferView']]; t, q = tipos[a['componentType']]; c = comp[a['type']]; ini = base + v.get('byteOffset', 0) + a.get('byteOffset', 0); passo = v.get('byteStride', q * c)
        return np.stack([np.frombuffer(b, t, c, ini + k * passo) for k in range(a['count'])]) if passo != q * c else np.frombuffer(b, t, c * a['count'], ini).reshape(-1, c)
    v = j['bufferViews'][j['images'][0]['bufferView']]
    img = Image.open(io.BytesIO(b[base + v.get('byteOffset', 0):base + v.get('byteOffset', 0) + v['byteLength']])).convert('RGB')
    return j, ler, np.asarray(img)


def desenhar(uv, tri, valor, tam):
    """Pinta `valor` (por vértice) em cada triângulo da textura."""
    out = np.full((tam, tam, valor.shape[1]), np.nan, np.float32)
    for t in tri:
        p = uv[t] * tam; x0, y0 = np.floor(p.min(0)).astype(int) - 1; x1, y1 = np.ceil(p.max(0)).astype(int) + 1; x0, y0 = max(x0, 0), max(y0, 0); x1, y1 = min(x1, tam - 1), min(y1, tam - 1)
        if x1 < x0 or y1 < y0: continue
        X, Y = np.meshgrid(np.arange(x0, x1 + 1) + .5, np.arange(y0, y1 + 1) + .5); d = (p[1, 1] - p[2, 1]) * (p[0, 0] - p[2, 0]) + (p[2, 0] - p[1, 0]) * (p[0, 1] - p[2, 1])
        if abs(d) < 1e-9: continue
        a = ((p[1, 1] - p[2, 1]) * (X - p[2, 0]) + (p[2, 0] - p[1, 0]) * (Y - p[2, 1])) / d; b = ((p[2, 1] - p[0, 1]) * (X - p[2, 0]) + (p[0, 0] - p[2, 0]) * (Y - p[2, 1])) / d; c = 1 - a - b
        m = (a > -.15) & (b > -.15) & (c > -.15); w = np.stack([a, b, c], -1)[m]; out[y0:y1 + 1, x0:x1 + 1][m] = w @ valor[t]
    return out


def main():
    j, ler, tex = abrir(os.path.join(RAIZ, 'andre.glb'))
    pr = j['meshes'][0]['primitives'][0]; at = pr['attributes']; pos, uv = ler(at['POSITION']), ler(at['TEXCOORD_0']); tri = ler(pr['indices']).reshape(-1, 3)
    osso, peso = ler(at['JOINTS_0']), ler(at['WEIGHTS_0']); nomes = [j['nodes'][k]['name'] for k in j['skins'][0]['joints']]
    dono = osso[np.arange(len(osso)), peso.argmax(1)]
    inv = ler(j['skins'][0]['inverseBindMatrices']).reshape(-1, 4, 4).transpose(0, 2, 1); juntas = np.array([np.linalg.inv(m)[:3, 3] for m in inv])
    tam = 1024; campo = desenhar(uv, tri, np.concatenate([pos, np.eye(len(nomes), dtype=np.float32)[dono]], 1), tam); tem = ~np.isnan(campo[..., 0]); campo = np.nan_to_num(campo)
    x, y, z = campo[..., 0], campo[..., 1], campo[..., 2]; de = lambda *q: sum(campo[..., 3 + nomes.index(n)] for n in q) > .5
    hsv = cv2.cvtColor(cv2.GaussianBlur(tex, (5, 5), 0), cv2.COLOR_RGB2HSV); h, s, v = hsv[..., 0].astype(int), hsv[..., 1].astype(int), hsv[..., 2].astype(int)
    pele = ((h < 20) | (h > 168)) & (s > 60) & (v > 80)
    # tecido, pele e cabelo se separam pelo osso, pela altura e pela cor da foto original
    cab, mao, pe, perna = de('Cabeca', 'Pescoco'), de('Mao_E', 'Mao_D'), de('Pe_E', 'Pe_D'), de('Quadril', 'Coxa_E', 'Coxa_D', 'Canela_E', 'Canela_D')
    claro = (v > 135) & (s < 75); m = np.zeros((tam, tam), np.uint8); boca = np.zeros_like(tem); boca[905:1015, 485:590] = True  # dentes e língua ficam como estão
    lingua = np.zeros_like(tem); lingua[750:825, 935:1024] = True
    jeans = (h > 95) & (h < 135) & (s > 45)
    m[tem & (y > 0.80) & (y < 1.60) & ~mao & ~de('Antebraco_E', 'Antebraco_D') & claro & ~pele] = PARTES['camisa']
    m[tem & (y > 0.05) & (y < 1.12) & (m == 0) & ~mao & (perna | (pe & jeans)) & ((y > 0.13) | jeans)] = PARTES['calca']  # na perna, tudo que não é camisa é calça (costura e botão também)
    m[tem & (y < 0.16) & (m == 0) & (s < 90) & (pe | perna) & (y < 0.13)] = PARTES['tenis']
    escuro = (v < 120) & tem & cab & ~boca & ~lingua
    m[escuro & ((y > 1.66) | ((z < 0.02) & (y > 1.52)))] = PARTES['cabelo']  # a nuca desce mais que a testa
    # barba: a parte de baixo do rosto, menos lábios (vermelhos) e pele clara
    m[tem & cab & ~boca & ~lingua & (y > 1.50) & (y < 1.655) & (z > 0.02) & (v < 165) & (s < 150)] = PARTES['barba']
    for lado in 'DE': m[tem & de('Antebraco_' + lado, 'Braco_' + lado) & pele] = PARTES['braco_' + lado.lower()]
    # limpa os pontos soltos e fecha os furos de cada parte
    k3 = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5)); limpo = np.zeros_like(m)
    for p in range(1, 8):
        q = (m == p).astype(np.uint8); q = cv2.morphologyEx(cv2.morphologyEx(q, cv2.MORPH_CLOSE, k3), cv2.MORPH_OPEN, k3 if p not in (4, 5) else np.ones((2, 2), np.uint8)); limpo[(q > 0) & (limpo == 0) & ((m == p) | (m == 0))] = p
    m = limpo; nc, rot, est, _ = cv2.connectedComponentsWithStats((m == PARTES['cabelo']).astype(np.uint8)); 
    if '--ver' in sys.argv: print([(est[k].tolist(), round(float(y[rot == k].mean()), 3)) for k in range(1, nc) if est[k, 4] > 20])
    m[(rot > 0) & (est[rot, cv2.CC_STAT_AREA] < 140)] = 0  # íris, cílio e sobrancelha não são cabelo
    # além da borda de cada pedaço, a cor vazaria nos mipmaps: a parte vizinha avança alguns pontos para fora
    _, viz = cv2.distanceTransformWithLabels((~tem).astype(np.uint8), cv2.DIST_L2, 5, labelType=cv2.DIST_LABEL_PIXEL); yy, xx = np.nonzero(tem); ord_ = np.zeros(viz.max() + 1, int); ord_[viz[yy, xx]] = np.arange(len(yy)); perto = cv2.dilate(tem.astype(np.uint8), np.ones((15, 15), np.uint8)) > 0
    G = np.clip(y / 1.85, 0, 1); B = np.zeros_like(y)
    for lado in 'DE':
        a, b = juntas[nomes.index('Antebraco_' + lado)], juntas[nomes.index('Mao_' + lado)]; ax = b - a; comp = np.linalg.norm(ax); ax = ax / comp; q = np.stack([x - a[0], y - a[1], z - a[2]], -1); ao = q @ ax
        u = np.cross(ax, [0, 0, 1.0]); u /= np.linalg.norm(u); w = np.cross(ax, u); r = q - ao[..., None] * ax; c = m == PARTES['braco_' + lado.lower()]
        G = np.where(c, np.clip((ao / comp + 0.6) / 1.6, 0, 1), G); B = np.where(c, (np.arctan2(r @ w, r @ u) / (2 * np.pi)) % 1, B)
    B = np.where((m == PARTES['barba']) | (m == PARTES['cabelo']), np.clip(np.abs(x) / 0.1, 0, 1), B)
    for n in ('barba', 'cabelo'):  # borda macia: quanto do cabelo novo vale em cada ponto
        c = m == PARTES[n]; larga = cv2.dilate(c.astype(np.uint8), np.ones((9, 9), np.uint8)) > 0; larga &= (m == 0) | c
        peso_ = cv2.GaussianBlur(c.astype(np.float32), (0, 0), 4) / np.maximum(cv2.GaussianBlur(tem.astype(np.float32), (0, 0), 4), .05); m = np.where(larga & tem, PARTES[n], m)
        G = np.where(m == PARTES[n], np.clip((peso_ - .12) / .7, 0, 1), G); B = np.where(m == PARTES[n], np.clip(np.abs(x) / 0.1, 0, 1), B)
    if '--ver' in sys.argv: rosto = tem & de('Cabeca') & (m == 0) & (y > 1.62) & (y < 1.73) & (z > .05) & pele & (v > 150); print('pele do rosto', tex[rosto].mean(0) / 255)
    campos = [np.where(tem, c, np.where(perto, c[yy[ord_[viz]], xx[ord_[viz]]], 0)) for c in (m, G, B)]; m, G, B = campos
    fim = np.stack([m.astype(np.float32) * 32, G * 255, B * 255], -1)[::2, ::2]
    im = Image.fromarray(np.round(fim).clip(0, 255).astype(np.uint8)); im.save(sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, 'andre_mapa.png'), optimize=True)
    print({n: int((m == p).sum()) for n, p in PARTES.items()})
    return tex, m


if __name__ == '__main__':
    main()
