"""Gera os veículos: .glb do jogo + .blend editável com a hierarquia de peças.

    generate_vehicles.py [nomes...] [--sem-glb] [--sem-blend]

Hierarquia do .blend: VehicleRoot > Body, Door_FL/FR/RL/RR, SteeringWheel, Headlights, BrakeLights, Indicator_L/R, Wheel_FL/FR/RL/RR,
Glass_*, Body_LOD1, Wheel_LOD1, Collider_*, DriverSeat, PassengerSeat. Origem das portas na dobradiça, das rodas no eixo, do volante no centro.
Depois de editar: export_glb.py blender/vehicles/NOME.blend
"""
import os

import _comum as C

NOMES_PARTE = {0: 'Body', 1: 'Door_FL', 2: 'Door_FR', 3: 'SteeringWheel', 4: 'Door_RL', 5: 'Door_RR', 6: 'BrakeLights', 7: 'Indicator_L', 8: 'Indicator_R'}


def juntas_txt():
    r = {}
    for l in open(os.path.join(C.CARROS, 'carros.txt')):
        p = l.split()
        if len(p) == 10 and p[0] != '#':
            v = [float(x) for x in p[1:]]
            r[p[0]] = (v[0:3], v[3:6], v[6:9])
    return r


def rodas(nome):
    """(x, z da frente, z de trás, altura do eixo) de cada veículo, das mesmas medidas do gerador."""
    import carros
    if nome in carros.PESADOS:
        P = carros.PESADOS[nome]
        zf, zt = max(P['rZs']), min(P['rZs'])
        return P.get('rX', 0.0), zf, zt, P['cy']
    t = carros.TIPOS[carros.BASE.get(nome, nome)]
    return t['rX'], t['rZ'], -t['rZ'], t['base'] + 0.08 if 'rY' not in t else t['rY']


def blend(nome):
    import bpy
    import numpy as np
    import _glb as G
    C.limpa()
    m = {n: (a, t) for n, a, t in G.ler(C.precisa(os.path.join(C.CARROS, nome + '.glb'), 'Rode sem --sem-glb.'))}
    dob, vol, quadril = juntas_txt()[nome]
    raiz = bpy.data.objects.new('VehicleRoot', None)
    bpy.context.scene.collection.objects.link(raiz)
    raiz['modelo'] = nome
    raiz['juntas'] = [float(x) for x in (*dob, *vol, *quadril)]

    def filho(ob, pai=raiz):
        ob.parent = pai
        ob.matrix_parent_inverse = pai.matrix_world.inverted()
        return ob
    pivo = {1: dob, 2: (-dob[0], dob[1], dob[2]), 3: vol}
    feitos = {}
    for malha, vidro in (('corpo_perto', False), ('vidros_perto', True)):
        a, t = m[malha]
        x = a['TEXCOORD_1'][t[:, 0], 0]
        mat = np.floor(x + 0.5)
        parte = np.round((x - mat) * 20).astype(int)
        for p in sorted(set(parte.tolist())):
            for farol in ((False, True) if p == 0 and not vidro else (False,)):
                q = t[(parte == p) & ((mat == 24) == farol)] if p == 0 and not vidro else t[parte == p]
                if not len(q) or len(t) == 1:
                    continue
                n = 'Headlights' if farol else ('Glass_' if vidro else '') + NOMES_PARTE.get(p, f'Parte_{p}')
                if p in (4, 5) and p not in pivo:  # porta de trás: dobradiça na borda da frente dela
                    v = a['POSITION'][np.unique(q)]
                    pivo[p] = (float(v[np.abs(v[:, 0]).argmax(), 0]), 0.0, float(v[:, 2].max()))
                ob = filho(G.objeto(n, a, q, pivo.get(p, (0, 0, 0)), G.material), feitos.get(p, raiz) if vidro and p else raiz)
                ob['malha'] = malha
                if not vidro and not farol:
                    feitos[p] = ob
                    bpy.context.view_layer.update()
    lod = filho(G.objeto('Body_LOD1', *m['corpo_longe'], materiais=G.material))
    lod['malha'] = 'corpo_longe'
    lod.hide_render = True
    lod.hide_set(True)
    x, zf, zt, y = rodas(nome)
    from mathutils import Euler
    import math
    fonte = None
    for n, sx, z in ((('Wheel_F', 0, zf), ('Wheel_R', 0, zt)) if x < 0.1 else (('Wheel_FL', 1, zf), ('Wheel_FR', -1, zf), ('Wheel_RL', 1, zt), ('Wheel_RR', -1, zt))):
        if fonte is None:
            ob = fonte = G.objeto(n, *m['roda_perto'], materiais=G.material)
            ob['malha'] = 'roda_perto'
        else:
            ob = bpy.data.objects.new(n, fonte.data)  # as quatro usam a mesma malha
            bpy.context.scene.collection.objects.link(ob)
        ob.location = (sx * x, -z, y)
        ob.rotation_euler = Euler((0, math.pi / 2, 0))
        filho(ob)
    r1 = filho(G.objeto('Wheel_LOD1', *m['roda_longe'], materiais=G.material))
    r1['malha'] = 'roda_longe'
    r1.hide_render = True
    r1.hide_set(True)
    for n, s in (('DriverSeat', 1), ('PassengerSeat', -1)):
        e = bpy.data.objects.new(n, None)
        bpy.context.scene.collection.objects.link(e)
        e.empty_display_size = 0.2
        e.location = (s * quadril[0], -quadril[2], quadril[1])
        filho(e)
    # colisor simplificado: duas caixas (carroceria e cabine), como o jogo usa
    from generate_colliders import caixas_carro
    for n, (c, h) in zip(('Collider_Body', 'Collider_Cabin'), caixas_carro(m['corpo_longe'][0]['POSITION'])):
        me = bpy.data.meshes.new(n)
        v = [(c[0] + i * h[0], -(c[2] + k * h[2]), c[1] + j * h[1]) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)]
        me.from_pydata(v, [], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)])
        ob = bpy.data.objects.new(n, me)
        bpy.context.scene.collection.objects.link(ob)
        ob.display_type = 'WIRE'
        ob.hide_render = True
        filho(ob)
    bpy.context.scene.unit_settings.system = 'METRIC'
    arq = os.path.join(C.BLEND, 'vehicles', nome + '.blend')
    os.makedirs(os.path.dirname(arq), exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0  # sem .blend1
    bpy.ops.wm.save_as_mainfile(filepath=arq, compress=True)
    print(f'{os.path.relpath(arq, C.RAIZ)}: {len(raiz.children)} peças · {os.path.getsize(arq) // 1024} KB', flush=True)


def main(a):
    import carros
    nomes = [x for x in a if not x.startswith('--')] or list(carros.TODOS)
    ruins = set(nomes) - set(carros.TODOS)
    if ruins:
        raise SystemExit(f'ERRO: veículo desconhecido {sorted(ruins)}; existem: {", ".join(carros.TODOS)}')
    if '--sem-glb' not in a:
        C.chamar(carros, [C.CARROS] + nomes)
    if '--sem-blend' not in a:
        for n in nomes:
            blend(n)


if __name__ == '__main__':
    C.rodar(main)
