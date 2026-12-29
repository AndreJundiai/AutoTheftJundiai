"""Colisores simplificados: carros (duas caixas) e mobiliário (uma caixa por peça sólida).

    generate_colliders.py            grava cpp/data/models/rua/colisores.txt e confere as caixas dos carros
O jogo lê colisores.txt para as peças de rua (ai/Mobiliario); as caixas dos carros ficam em CarSpec (game/CarModels.cpp).
"""
import glob
import os

import numpy as np

import _comum as C


def caixas_carro(P):
    """((centro, meia medida) da carroceria, (centro, meia medida) da cabine) a partir dos vértices do modelo simples."""
    mn, mx = P.min(0), P.max(0)
    cintura = mn[1] + (mx[1] - mn[1]) * 0.55
    alto = P[P[:, 1] > cintura + (mx[1] - cintura) * 0.35]
    lar = float(np.quantile(np.abs(P[:, 0]), 0.93))  # sem os espelhos
    corpo = ((0.0, float(mn[1] + cintura) / 2, float(mn[2] + mx[2]) / 2), (lar, float(cintura - mn[1]) / 2, float(mx[2] - mn[2]) / 2))
    z0, z1 = float(alto[:, 2].min()), float(alto[:, 2].max())
    return corpo, ((0.0, float(cintura + mx[1]) / 2, (z0 + z1) / 2), (lar * 0.88, float(mx[1] - cintura) / 2, (z1 - z0) / 2))


SEM_COLISOR = {'tabua', 'caco', 'bueiro', 'boca_lobo', 'rampa', 'semaforo', 'placa_pare', 'placa_40', 'placa_60', 'placa_pedestre'}  # no nível do chão ou haste fina


def main(_a):
    import _glb as G
    linhas = ['# gerado por blender/scripts/generate_colliders.py: peça | centro x y z | meia medida x y z (metros, no espaço da peça)']
    for f in sorted(glob.glob(os.path.join(C.RUA, '*.glb'))):
        nome = os.path.basename(f)[:-4]
        if nome in SEM_COLISOR:
            continue
        _, at, tri = G.ler(f)[0]
        T = at['POSITION'][tri]
        T = T[(T[:, :, 1].max(1) > 0.02) & (T[:, :, 1].min(1) < 1.6)].reshape(-1, 3)  # só o que alcança pessoa e carro
        if not len(T):
            continue
        mn, mx = T.min(0), T.max(0)
        mn[1] = max(mn[1], 0.0)
        linhas.append(nome + ' ' + ' '.join('%.3f' % v for v in (*((mn + mx) / 2), *((mx - mn) / 2))))
    with open(os.path.join(C.RUA, 'colisores.txt'), 'w') as f:
        f.write('\n'.join(linhas) + '\n')
    print('\n'.join(linhas))
    for f in sorted(glob.glob(os.path.join(C.CARROS, '*.glb'))):
        c, k = caixas_carro({n: a for n, a, _ in G.ler(f)}['corpo_longe']['POSITION'])
        print(f'{os.path.basename(f):16s} carroceria {np.round(c[1], 2)}  cabine {np.round(k[1], 2)} z {k[0][2]:.2f}')


if __name__ == '__main__':
    C.rodar(main)
