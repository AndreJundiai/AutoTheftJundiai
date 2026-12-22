"""Refaz os modelos 3D do jogo do zero, na ordem certa, e confere tudo no fim.

    blender --background --python blender/scripts/build_assets.py
    blender --background --python blender/scripts/build_assets.py -- --etapas veiculos,colisores
    python blender/scripts/build_assets.py --sem-blend

Etapas: veiculos, predios, rua, colisores, otimiza, mixamo (só se houver FBX em mixamo/), valida. Cada etapa roda num processo
separado; se uma falhar, para e sai com código 1. As pessoas são geradas por tools/blender/pessoas.py (docs/blender.md).
"""
import os
import subprocess
import sys
import time

import _comum as C

ETAPAS = {'veiculos': 'generate_vehicles', 'predios': 'generate_buildings', 'rua': 'generate_urban_props', 'colisores': 'generate_colliders', 'otimiza': 'optimize_models',
          'mixamo': 'import_mixamo', 'valida': 'validate_assets'}


def comando(script, extra):
    arq = os.path.join(C.BLEND, 'scripts', script + '.py')
    import bpy
    if bpy.app.binary_path:  # dentro do Blender
        return [bpy.app.binary_path, '--background', '--factory-startup', '--python', arq, '--', *extra]
    return [sys.executable, arq, *extra]


def main(a):
    pedidas = a[a.index('--etapas') + 1].split(',') if '--etapas' in a else list(ETAPAS)
    ruins = set(pedidas) - set(ETAPAS)
    if ruins:
        raise SystemExit(f'ERRO: etapa desconhecida {sorted(ruins)}; existem: {", ".join(ETAPAS)}')
    for e in pedidas:
        t = time.time()
        extra = ['--sem-blend'] if '--sem-blend' in a and e in ('veiculos', 'predios', 'rua') else []
        print(f'== {e}', flush=True)
        r = subprocess.run(comando(ETAPAS[e], extra))
        if r.returncode:
            raise SystemExit(f'ERRO: a etapa "{e}" falhou (código {r.returncode})')
        print(f'== {e}: pronto em {time.time() - t:.0f} s', flush=True)
    return 0


if __name__ == '__main__':
    C.rodar(main)
