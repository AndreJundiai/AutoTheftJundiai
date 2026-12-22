"""Exporta um .blend editado para o .glb do jogo.

    export_glb.py blender/vehicles/sedan.blend [saida.glb]
    export_glb.py blender/environment/banco.blend

Une as peças de volta nas malhas que o jogo espera (propriedade `malha` de cada objeto), com as transformações aplicadas. Peça nova: duplique
uma existente (herda `malha`, a camada `info` e a cor). As medidas de juntas saem das posições das peças e vão para carros.txt.
"""
import os

import _comum as C

ORDEM_CARRO = ['corpo_perto', 'vidros_perto', 'corpo_longe', 'roda_perto', 'roda_longe']


def exporta(origem, destino=None):
    import bpy
    import numpy as np
    import _glb as G
    from glb import Glb
    bpy.ops.wm.open_mainfile(filepath=os.path.abspath(C.precisa(origem)))
    for o in bpy.data.objects:
        o.hide_set(False)
    bpy.context.view_layer.update()
    nome = os.path.basename(origem)[:-6]
    obs = [o for o in bpy.data.objects if o.type == 'MESH' and 'malha' in o]
    if not obs:
        raise SystemExit(f'ERRO: {origem}: nenhum objeto com a propriedade "malha"')
    raiz = bpy.data.objects.get('VehicleRoot')
    carro = raiz is not None
    ordem = ORDEM_CARRO if carro else sorted({o['malha'] for o in obs}, key=lambda n: (int(bpy.context.scene.get('ordem_' + n, 99)), n))
    g = Glb('Auto Theft Jundiai: blender/scripts/export_glb.py')
    g.material('carro' if carro else 'rua')
    for m in ordem:
        partes = []
        for o in sorted((o for o in obs if o['malha'] == m), key=lambda o: o.name):
            a, t = G.malha(o)
            if m.startswith('roda'):  # a roda vai para o jogo centrada no eixo, sem a posição dela no carro
                q = np.linalg.inv(np.array(o.matrix_world))
                B = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]], float)
                R = B @ q[:3, :3] @ B.T
                P = a['POSITION'] - B @ np.array(o.matrix_world)[:3, 3]
                a['POSITION'], a['NORMAL'] = (P @ R.T).astype('f4'), (a['NORMAL'] @ R.T).astype('f4')
            partes.append((a, t))
        if not partes:
            if m != 'vidros_perto':
                raise SystemExit(f'ERRO: {origem}: falta a malha "{m}"')
            partes = [({'POSITION': np.zeros((3, 3), 'f4'), 'NORMAL': np.tile(np.array([0, 1, 0], 'f4'), (3, 1)), 'TEXCOORD_0': np.zeros((3, 2), 'f4'),
                        'COLOR_0': np.zeros((3, 4), 'u1'), 'TEXCOORD_1': np.zeros((3, 2), 'f4')}, np.array([[0, 1, 2]]))]
        a, t = G.junta(partes)
        g.no(True, mesh=g.malha(m, a, t))
        print(f'  {m}: {len(t)} triângulos, {len(a["POSITION"])} vértices')
    if carro:
        def jogo(n):
            v = bpy.data.objects[n].matrix_world.translation
            return [v.x, v.z, -v.y]
        antes = list(raiz['juntas'])
        dob = jogo('Door_FL') if 'Door_FL' in bpy.data.objects else antes[:3]
        vol = jogo('SteeringWheel') if 'SteeringWheel' in bpy.data.objects else antes[3:6]
        juntas = dob + vol + jogo('DriverSeat')
        arq = os.path.join(C.CARROS, 'carros.txt')
        if destino is None:
            linhas = [nome + ' ' + ' '.join('%.3f' % v for v in juntas) if l.split()[:1] == [nome] else l.rstrip('\n') for l in open(arq)]
            open(arq, 'w').write('\n'.join(linhas) + '\n')
    destino = destino or os.path.join(C.CARROS if carro else C.RUA, nome + '.glb')
    g.salvar(destino)
    print(f'{destino}: {os.path.getsize(destino) // 1024} KB')
    return destino


def main(a):
    if not a:
        raise SystemExit(__doc__)
    exporta(a[0], a[1] if len(a) > 1 else None)


if __name__ == '__main__':
    C.rodar(main)
