"""Confere todos os modelos do jogo; sai com código 1 se algo estiver errado.

    validate_assets.py            (não precisa do Blender: python3 blender/scripts/validate_assets.py)

Além de tools/blender/conferir.py (existência, malhas, ossos, clipes, orçamento de triângulos e tamanho), abre a geometria dos veículos e peças:
números inválidos, índice fora, normal que não é unitária, face virada contra a normal, escala e apoio no chão.
"""
import glob
import os
import subprocess
import sys

import numpy as np

import _comum as C


def geometria(arq, erros):
    import _glb as G
    nome = os.path.basename(arq)
    carro = os.path.dirname(arq) == C.CARROS
    for m, at, tri in G.ler(arq):
        P, N = at['POSITION'], at['NORMAL']
        if len(tri) <= 1:
            continue  # malha vazia de propósito (moto sem vidros)
        if not all(np.isfinite(v).all() for v in at.values()):
            erros.append(f'{nome}/{m}: número inválido')
            continue
        if tri.max() >= len(P):
            erros.append(f'{nome}/{m}: índice fora da malha')
            continue
        faltam = {'TEXCOORD_0', 'TEXCOORD_1', 'COLOR_0'} - set(at)
        if faltam:
            erros.append(f'{nome}/{m}: faltam {sorted(faltam)}')
        c = np.linalg.norm(N, axis=1)
        if np.abs(c - 1).max() > 0.02:
            erros.append(f'{nome}/{m}: normal com comprimento {c.min():.2f} a {c.max():.2f}')
        g = np.cross(P[tri[:, 1]] - P[tri[:, 0]], P[tri[:, 2]] - P[tri[:, 0]])
        a = np.linalg.norm(g, axis=1)
        ok = a > 1e-8
        contra = ((g[ok] / a[ok, None]) * N[tri[ok]].mean(1)).sum(1) < -0.2
        k = float(a[ok][contra].sum() / a[ok].sum())
        if k > 0.01:
            erros.append(f'{nome}/{m}: {k:.1%} da área com a face virada contra a normal')
        tam = P.max(0) - P.min(0)
        if carro and m == 'corpo_perto' and not (0.5 < tam[0] < 3.3 and 0.7 < tam[1] < 4.2 and 1.7 < tam[2] < 13):
            erros.append(f'{nome}: medidas fora da escala real: {np.round(tam, 2)} m')
        if carro and m == 'corpo_perto':
            try:
                from generate_vehicles import rodas
                eixo = rodas(nome[:-4])[3]
            except ImportError:
                eixo = None  # sem o Blender não há como ler as medidas do gerador
            R = float(np.abs({n: a for n, a, _ in G.ler(arq)}['roda_perto']['POSITION'][:, [0, 1]]).max())
            if eixo is not None and P[:, 1].min() < eixo - R:
                erros.append(f'{nome}: a carroceria desce {eixo - R - P[:, 1].min():.2f} m abaixo dos pneus')
        if not carro and tam.max() > 7:
            erros.append(f'{nome}/{m}: peça de {tam.max():.1f} m')


def main(_a):
    erros = []
    if subprocess.run([sys.executable if 'python' in os.path.basename(sys.executable) else 'python3', os.path.join(C.GERADORES, 'conferir.py')]).returncode:
        erros.append('tools/blender/conferir.py reprovou (veja acima)')
    arqs = sorted(glob.glob(os.path.join(C.CARROS, '*.glb')) + glob.glob(os.path.join(C.RUA, '*.glb')))
    for f in arqs:
        geometria(f, erros)
    print('\n'.join('ERRO ' + e for e in erros) or f'geometria: {len(arqs)} modelos, tudo certo')
    return 1 if erros else 0


if __name__ == '__main__':
    C.rodar(main)
