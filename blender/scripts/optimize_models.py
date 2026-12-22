"""Otimiza os .glb sem mudar a forma: solda vértices iguais, tira triângulos sem área e vértices soltos e ordena os triângulos para o
cache de vértices da placa de vídeo.

    optimize_models.py [arquivo.glb ...] [--conferir]     sem arquivos: todos os veículos e peças de rua

Mostra vértices e ACMR (vértices processados por triângulo num cache de 16; menor é melhor) antes e depois. Só regrava se melhorar;
--conferir não grava nada. Modelo de pessoa (com esqueleto) não passa por aqui: já sai soldado de tools/blender.
"""
import glob
import json
import os
import struct

import numpy as np

import _comum as C

CACHE = 16


def acmr(tri):
    fila, erros = [], 0
    for v in tri.ravel().tolist():
        if v not in fila:
            erros += 1
            fila.append(v)
            if len(fila) > CACHE:
                fila.pop(0)
    return erros / max(1, len(tri))


def ordena(tri, nv):
    """Tipsify (Sander, Nehab e Barczak, 2007): leque em volta de um vértice ainda no cache."""
    viz = [[] for _ in range(nv)]
    T = tri.tolist()
    for i, t in enumerate(T):
        for v in t:
            viz[v].append(i)
    vivos = [len(x) for x in viz]
    tempo, saiu, pilha, saida = [0] * nv, [False] * len(T), [], []
    f, s, cursor = 0, CACHE + 1, 0
    while f >= 0:
        cand = []
        for i in viz[f]:
            if saiu[i]:
                continue
            for v in T[i]:
                pilha.append(v)
                cand.append(v)
                vivos[v] -= 1
                if s - tempo[v] > CACHE:
                    tempo[v] = s
                    s += 1
            saiu[i] = True
            saida.append(T[i])
        f, melhor = -1, -1
        for v in cand:
            if vivos[v] > 0:
                p = s - tempo[v] if s - tempo[v] + 2 * vivos[v] <= CACHE else 0
                if p > melhor:
                    f, melhor = v, p
        while f < 0 and pilha:
            v = pilha.pop()
            if vivos[v] > 0:
                f = v
        while f < 0 and cursor < nv:
            if vivos[cursor] > 0:
                f = cursor
            cursor += 1
    return np.array(saida, int).reshape(-1, 3)


def melhora(at, tri):
    chaves = np.concatenate([np.ascontiguousarray(v).view('u1').reshape(len(v), -1) for v in at.values()], 1)
    _, i, inv = np.unique(chaves, axis=0, return_index=True, return_inverse=True)
    t = inv.reshape(-1)[tri]
    P = at['POSITION'][i]
    area = np.linalg.norm(np.cross(P[t[:, 1]] - P[t[:, 0]], P[t[:, 2]] - P[t[:, 0]]), axis=1)
    bons = area > 1e-10
    if not bons.any():
        return at, tri  # malha vazia de propósito (moto sem vidros)
    t = ordena(t[bons], len(i))
    _, prim = np.unique(t.ravel(), return_index=True)
    ordem = t.ravel()[np.sort(prim)]  # vértices na ordem em que são usados
    novo = np.zeros(len(i), int)
    novo[ordem] = np.arange(len(ordem))
    return {k: v[i][ordem] for k, v in at.items()}, novo[t]


def otimiza(arq, grava=True):
    import _glb as G
    from glb import Glb
    d = open(arq, 'rb').read()
    j = json.loads(d[20:20 + struct.unpack('<I', d[12:16])[0]])
    if j.get('skins') or j.get('images'):
        raise SystemExit(f'ERRO: {arq}: tem esqueleto ou imagem; este script só trata modelos rígidos')
    g = Glb(j['asset'].get('generator', 'Auto Theft Jundiai'))
    g.material(j['materials'][0]['name'])
    v0 = v1 = t0 = t1 = 0
    a0 = a1 = 0.0
    for nome, at, tri in G.ler(arq):
        a, t = melhora(at, tri)
        v0, v1, t0, t1 = v0 + len(at['POSITION']), v1 + len(a['POSITION']), t0 + len(tri), t1 + len(t)
        a0, a1 = a0 + acmr(tri) * len(tri), a1 + acmr(t) * len(t)
        g.no(True, mesh=g.malha(nome, a, t))
    vale = v1 < v0 or t1 < t0 or a1 / t1 < a0 / t0 - 0.01
    print(f'{os.path.basename(arq):22s} vértices {v0} -> {v1}  triângulos {t0} -> {t1}  ACMR {a0 / t0:.2f} -> {a1 / t1:.2f}{"" if vale else "  (já estava bom)"}', flush=True)
    if vale and grava:
        g.salvar(arq)
    return vale


def main(a):
    arqs = [x for x in a if not x.startswith('--')] or sorted(glob.glob(os.path.join(C.CARROS, '*.glb')) + glob.glob(os.path.join(C.RUA, '*.glb')))
    for f in arqs:
        otimiza(C.precisa(f), '--conferir' not in a)


if __name__ == '__main__':
    C.rodar(main)
