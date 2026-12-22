"""Peças soltas (mobiliário e partes de prédio): .glb do jogo + .blend editável em blender/environment."""
import os

import _comum as C


def blend(nome):
    import bpy
    import _glb as G
    C.limpa()
    malhas = G.ler(C.precisa(os.path.join(C.RUA, nome + '.glb'), 'Rode sem --sem-glb.'))
    for k, (m, at, tri) in enumerate(malhas):
        ob = G.objeto(f'{nome}_{m}', at, tri, materiais=G.material)
        ob['malha'] = m
        bpy.context.scene['ordem_' + m] = k  # ordem das malhas no .glb (export_glb.py)
        if m == 'longe':
            ob.hide_render = True
            ob.hide_set(True)
    bpy.context.scene.unit_settings.system = 'METRIC'
    arq = os.path.join(C.BLEND, 'environment', nome + '.blend')
    os.makedirs(os.path.dirname(arq), exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=arq, compress=True)
    print(f'{os.path.relpath(arq, C.RAIZ)}: {len(malhas)} malhas · {os.path.getsize(arq) // 1024} KB', flush=True)


def gera(gerador, existentes, a):
    """Comando comum: [nomes...] [--sem-glb] [--sem-blend]."""
    nomes = [x for x in a if not x.startswith('--')] or list(existentes)
    ruins = set(nomes) - set(existentes)
    if ruins:
        raise SystemExit(f'ERRO: peça desconhecida {sorted(ruins)}; existem: {", ".join(existentes)}')
    if '--sem-glb' not in a:
        C.chamar(gerador, [C.RUA] + nomes)
    if '--sem-blend' not in a:
        for n in nomes:
            blend(n)
