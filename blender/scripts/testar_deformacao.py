"""Prova contra o "homem elástico": deforma cada pessoa em cada clipe com a MESMA conta do jogo (Multidao.cpp + Fog.hpp) e mede.

    testar_deformacao.py [--pessoas marta andre] [--clipes andar correr] [--detalhe]

Mede, em todos os quadros amostrados: quanto a pele estica ou encolhe (aresta deformada / aresta em repouso), a torção de cada junta em torno
do próprio osso, joelho e cotovelo dobrados ao contrário e dobra do pescoço. O comprimento dos ossos é conferido na pose que o jogo monta.
"""
import argparse
import os
import sys

import numpy as np

import _comum as C
import _glb as G

PAI = [-1, 0, 1, 2, 3, 2, 5, 6, 7, 2, 9, 10, 11, 0, 13, 14, 0, 16, 17]
OSSOS = ['Quadril', 'Coluna', 'Peito', 'Pescoco', 'Cabeca', 'Ombro_E', 'Braco_E', 'Antebraco_E', 'Mao_E', 'Ombro_D', 'Braco_D', 'Antebraco_D', 'Mao_D',
         'Coxa_E', 'Canela_E', 'Pe_E', 'Coxa_D', 'Canela_D', 'Pe_D']


def quat_m(q):
    q = q / np.linalg.norm(q, axis=-1, keepdims=True)
    x, y, z, w = np.moveaxis(q, -1, 0)
    return np.stack([np.stack([1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], -1),
                     np.stack([2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], -1),
                     np.stack([2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)], -1)], -2)


def globais(loc):
    D = np.zeros((19, 3, 3))
    for i in range(19):
        D[i] = loc[i] if PAI[i] < 0 else D[PAI[i]] @ loc[i]
    return D


def juntas(D, J, quadril):
    p = np.zeros((19, 3))
    p[0] = quadril
    for i in range(1, 19):
        p[i] = p[PAI[i]] + D[PAI[i]] @ (J[i] - J[PAI[i]])
    return p


def torcao(R, eixo):
    """Ângulo (graus) de R em torno de `eixo`: a parte que torce a pele como um pano."""
    v = np.array([R[2, 1] - R[1, 2], R[0, 2] - R[2, 0], R[1, 0] - R[0, 1]])
    w = 1 + np.trace(R)
    return np.degrees(2 * np.arctan2(v @ eixo, w)) if w > 1e-9 else 180.0


def repouso(caminho):
    """Juntas de repouso (19,3) pelas matrizes inversas de ligação, conferidas contra os nós."""
    import json
    import struct
    d = open(caminho, 'rb').read()
    n = struct.unpack('<I', d[12:16])[0]
    g, b = json.loads(d[20:20 + n]), d[28 + n:]
    sk = g['skins'][0]
    a = g['accessors'][sk['inverseBindMatrices']]
    o = g['bufferViews'][a['bufferView']].get('byteOffset', 0) + a.get('byteOffset', 0)
    M = np.frombuffer(b, '<f4', 19 * 16, o).reshape(19, 4, 4).transpose(0, 2, 1)
    J = np.array([np.linalg.inv(m)[:3, 3] for m in M])
    nos = np.zeros((19, 3))
    for i, k in enumerate(sk['joints']):
        x = g['nodes'][k]
        nos[i] = np.array(x.get('translation', [0, 0, 0])) + (nos[PAI[i]] if PAI[i] >= 0 else 0)
        if any(abs(s - 1) > 1e-6 for s in x.get('scale', [1, 1, 1])) or abs(x.get('rotation', [0, 0, 0, 1])[3] - 1) > 1e-6:
            raise SystemExit(f'ERRO: {caminho}: osso {x.get("name")} com escala ou rotação no repouso')
    if np.abs(M[:, :3, :3] - np.eye(3)).max() > 1e-5 or np.abs(J - nos).max() > 1e-4:
        raise SystemExit(f'ERRO: {caminho}: as matrizes de ligação não batem com o esqueleto')
    return J


def pele(V, I, W, D, p, J):
    """Mistura linear, como o shader do jogo."""
    T = p - np.einsum('bij,bj->bi', D, J)
    return np.einsum('vk,vkij,vj->vi', W, D[I], V) + np.einsum('vk,vki->vi', W, T[I])


def mede(nome, fem, anims, clipes, quadros=9, deforma=pele):
    """[(clipe, p99 estica, pior, % de arestas ruins, osso pior, quadro pior)] de uma pessoa."""
    arq = os.path.join(C.PESSOAS, nome + '.glb')
    J = repouso(arq)
    _, at, tri = G.ler(arq)[0]
    V, I, W = at['POSITION'].astype(float), at['JOINTS_0'].astype(int), at['WEIGHTS_0'].astype(float)
    if np.abs(W.sum(1) - 1).max() > 2e-3:
        print(f'AVISO: {nome}: pesos não somam 1')
    e = np.unique(np.sort(np.concatenate([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]]), 1), axis=0)
    L = np.linalg.norm(V[e[:, 0]] - V[e[:, 1]], axis=1)
    e, L = e[L > 0.008], L[L > 0.008]
    forte = I[np.arange(len(V)), W.argmax(1)]
    r = []
    for c in clipes:
        _, rots, quad = anims[c]
        pior = (0,)
        for q in np.unique(np.linspace(0, len(rots) - 1, quadros).astype(int)):
            D = globais(quat_m(rots[q]))
            X = deforma(V, I, W, D, juntas(D, J, quad[q]), J)
            k = np.linalg.norm(X[e[:, 0]] - X[e[:, 1]], axis=1) / L
            est = np.maximum(k, 1 / np.maximum(k, 1e-3))
            ruim = est > 1.6
            alvo = (ruim.mean() * 100, np.percentile(est, 99), k.max(), k.min(), OSSOS[np.bincount(forte[e[ruim, 0]], minlength=19).argmax()] if ruim.any() else '-', q)
            pior = max(pior, alvo)
        r.append((c,) + pior)
    return r


def angulos(anims, J):
    """Por clipe: maior torção de cada junta, maior dobra para o lado errado de joelho e cotovelo e maior dobra do pescoço (graus)."""
    r = {}
    for c, (_, rots, quad) in anims.items():
        tor, inv = np.zeros(19), dict(joelho=0.0, cotovelo=0.0, pescoco=0.0)
        for q in range(len(rots)):
            R = quat_m(rots[q])
            for i in range(1, 19):
                f = i + 1 if i < 18 and PAI[i + 1] == i else None
                eixo = (J[f] - J[i]) if f else (J[i] - J[PAI[i]])
                t = torcao(R[i], eixo / np.linalg.norm(eixo))
                tor[i] = max(tor[i], abs(t))
            for k, b, s in (('joelho', 13, -1), ('joelho', 16, -1), ('cotovelo', 6, 1), ('cotovelo', 10, 1)):
                a, d = J[b + 1] - J[b], J[b + 2] - J[b + 1]
                f = R[b + 1] @ d  # canela no espaço da coxa; +z = para a frente
                inv[k] = max(inv[k], -s * np.degrees(np.arcsin(np.clip(f[2] / np.linalg.norm(f), -1, 1))))
            ang = np.degrees(np.arccos(np.clip((np.trace(R[3] @ R[4]) - 1) / 2, -1, 1)))
            inv['pescoco'] = max(inv['pescoco'], ang)
        r[c] = tor, inv
    return r


def main(a):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--pessoas', nargs='*')
    p.add_argument('--clipes', nargs='*')
    p.add_argument('--detalhe', action='store_true')
    o = p.parse_args(a)
    lista = [li.split()[:2] for li in open(os.path.join(C.PESSOAS, 'pessoas.txt'), encoding='utf-8') if li.strip() and li[0] != '#']
    A = {g: G.ler_anim(os.path.join(C.PESSOAS, f'anim_{g}.glb')) for g in 'hm'}
    geral = {}
    for g in 'hm':
        J = repouso(os.path.join(C.PESSOAS, next(n for n, x in lista if x == g)))
        print(f'== ângulos ({g}): torção máxima no próprio osso; dobra invertida; pescoço')
        for c, (t, i) in angulos(A[g], J).items():
            print(f'  {c:10s} ' + ' '.join(f'{OSSOS[k][:9]}={t[k]:.0f}' for k in np.argsort(-t)[:5]) + f' | joelho {i["joelho"]:.0f} cotovelo {i["cotovelo"]:.0f} pescoço {i["pescoco"]:.0f}')
    for n, g in lista:
        n = n[:-4]
        if o.pessoas and n not in o.pessoas:
            continue
        for x in mede(n, g == 'm', A[g], o.clipes or list(A[g])):
            geral.setdefault(x[0], []).append((x[1], n) + x[2:])
            if o.detalhe:
                print(f'  {n:14s} {x[0]:10s} ruins {x[1]:5.2f}% p99 {x[2]:.2f} max {x[3]:.2f} min {x[4]:.2f} {x[5]} q{x[6]}')
    print('== pele: % de arestas que mudam mais de 1,6x (média das pessoas; pior pessoa)')
    for c, v in sorted(geral.items(), key=lambda kv: -np.mean([x[0] for x in kv[1]])):
        m = max(v)
        print(f'  {c:10s} média {np.mean([x[0] for x in v]):5.2f}%  pior {m[0]:5.2f}% {m[1]} (p99 {m[2]:.2f}, de {m[4]:.2f}x a {m[3]:.2f}x, {m[5]}, quadro {m[6]})')
    return 0


if __name__ == '__main__':
    C.rodar(main)
