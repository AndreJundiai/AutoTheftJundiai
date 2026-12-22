"""Refaz as versões simples (LOD) a partir da detalhada, para modelo editado à mão.

    generate_lods.py arquivo.glb [...] [--alvo TRIANGULOS]

Veículo: corpo_perto -> corpo_longe (900) e roda_perto -> roda_longe (200). Peça de rua: perto -> longe (25 %).
Os geradores de tools/blender já desenham o LOD de cada modelo do jogo (mais limpo que a redução automática): use este só no que foi editado.
"""
import os

import _comum as C

PARES = {'corpo_perto': ('corpo_longe', 900), 'roda_perto': ('roda_longe', 200), 'perto': ('longe', None)}


def reduz(nome, at, tri, alvo):
    """Decimate do Blender, guardando cor, UV e material de cada canto."""
    import bpy
    import _glb as G
    C.limpa()
    ob = G.objeto(nome, at, tri)
    s = ob.modifiers.new('solda', 'WELD')
    s.merge_threshold = 0.004
    m = ob.modifiers.new('reduz', 'DECIMATE')
    m.ratio = min(1.0, alvo / len(tri))
    m.use_collapse_triangulate = True
    bpy.context.view_layer.update()
    a, t = G.malha(ob)
    # a peça móvel (parte decimal) não existe de longe: porta e volante viram carroceria parada
    import numpy as np
    x = a['TEXCOORD_1'][:, 0]
    k = np.floor(x + 0.5)
    p = np.round((x - k) * 20)
    a['TEXCOORD_1'][:, 0] = np.where(np.isin(p, (1, 2, 3, 4, 5)), k, x)
    return a, t


def main(a):
    import _glb as G
    from glb import Glb
    alvo = int(a[a.index('--alvo') + 1]) if '--alvo' in a else None
    arqs = [x for i, x in enumerate(a) if x.endswith('.glb')]
    if not arqs:
        raise SystemExit(__doc__)
    for f in arqs:
        malhas = G.ler(C.precisa(f))
        m = {n: (at, t) for n, at, t in malhas}
        pares = {p: v for p, v in PARES.items() if p in m and v[0] in m}
        if not pares:
            raise SystemExit(f'ERRO: {f}: não achei as malhas {list(PARES)}')
        for perto, (longe, padrao) in pares.items():
            antes = len(m[longe][1])
            m[longe] = reduz(longe, *m[perto], alvo if alvo and perto != 'roda_perto' else padrao or max(12, len(m[perto][1]) // 4))
            print(f'{os.path.basename(f)}: {longe}: {antes} -> {len(m[longe][1])} triângulos (de {len(m[perto][1])})', flush=True)
        g = Glb('Auto Theft Jundiai: blender/scripts/generate_lods.py')
        g.material('carro' if 'corpo_perto' in m else 'rua')
        for n, _, _ in malhas:
            g.no(True, mesh=g.malha(n, *m[n]))
        g.salvar(f)


if __name__ == '__main__':
    C.rodar(main)
