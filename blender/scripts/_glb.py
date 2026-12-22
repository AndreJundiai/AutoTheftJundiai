"""Leitura dos .glb do jogo e conversa com objetos do Blender (jogo: y = cima, z = frente; Blender: z = cima, -y = frente)."""
import json
import struct

import numpy as np

_T = {5126: '<f4', 5125: '<u4', 5123: '<u2', 5121: 'u1'}
_K = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}


def ler(caminho):
    """[(nome, atributos, triângulos)] de um .glb gravado por tools/blender/glb.py."""
    d = open(caminho, 'rb').read()
    if d[:4] != b'glTF':
        raise ValueError(f'{caminho}: não é .glb')
    n = struct.unpack('<I', d[12:16])[0]
    g, b = json.loads(d[20:20 + n]), d[28 + n:]

    def acc(i):
        a = g['accessors'][i]
        v = g['bufferViews'][a['bufferView']]
        k, t = _K[a['type']], np.dtype(_T[a['componentType']])
        passo = v.get('byteStride', 0) or t.itemsize * k
        return np.ndarray((a['count'], k), t, b, v.get('byteOffset', 0) + a.get('byteOffset', 0), (passo, t.itemsize)).copy()
    return [(m['name'], {k: acc(i) for k, i in m['primitives'][0]['attributes'].items()}, acc(m['primitives'][0]['indices']).reshape(-1, 3).astype(int)) for m in g['meshes']]


def para_blender(P):
    return np.stack([P[:, 0], -P[:, 2], P[:, 1]], 1)


def para_jogo(P):
    return np.stack([P[:, 0], P[:, 2], -P[:, 1]], 1)


def objeto(nome, at, tri, pivo=(0, 0, 0), materiais=None):
    """Objeto do Blender com normais, cor, UV e `info` (TEXCOORD_1); `pivo` (eixos do jogo) vira a origem."""
    import bpy
    usados = np.unique(tri)
    novo = np.zeros(len(at['POSITION']), int)
    novo[usados] = np.arange(len(usados))
    tri = novo[tri]
    at = {k: v[usados] for k, v in at.items()}
    pivo = np.array(pivo, float)
    me = bpy.data.meshes.new(nome)
    me.from_pydata(para_blender(at['POSITION'] - pivo).tolist(), [], tri.tolist())
    lv = np.array([l.vertex_index for l in me.loops])
    uv = me.uv_layers.new(name='UVMap')
    uv.data.foreach_set('uv', at['TEXCOORD_0'][lv].astype('f4').ravel())
    inf = me.uv_layers.new(name='info')  # material do shader + peça móvel, pintura: não apagar
    inf.data.foreach_set('uv', at['TEXCOORD_1'][lv].astype('f4').ravel())
    cor = me.color_attributes.new('Cor', 'BYTE_COLOR', 'CORNER')
    cor.data.foreach_set('color_srgb', (at['COLOR_0'][lv] / 255.0).astype('f4').ravel())
    me.uv_layers.active = uv
    if materiais:
        ids = np.floor(at['TEXCOORD_1'][tri[:, 0], 0] + 0.5).astype(int)
        ordem = sorted(set(ids.tolist()))
        for i in ordem:
            me.materials.append(materiais(i))
        me.polygons.foreach_set('material_index', [ordem.index(i) for i in ids])
    me.polygons.foreach_set('use_smooth', [True] * len(me.polygons))
    me.normals_split_custom_set_from_vertices(para_blender(at['NORMAL']).tolist())
    ob = bpy.data.objects.new(nome, me)
    ob.location = para_blender(pivo[None])[0]
    bpy.context.scene.collection.objects.link(ob)
    return ob


def malha(ob):
    """Contrário de objeto(): atributos e triângulos no espaço do jogo, com as transformações do objeto aplicadas."""
    import bpy
    dg = bpy.context.evaluated_depsgraph_get()
    ev = ob.evaluated_get(dg)
    me = ev.to_mesh()
    me.calc_loop_triangles()
    for c in ('UVMap', 'info'):
        if c not in me.uv_layers:
            raise ValueError(f'{ob.name}: falta a camada de UV "{c}"')
    n = len(me.loops)
    M = np.array(ev.matrix_world)
    vi = np.zeros(n, int)
    me.loops.foreach_get('vertex_index', vi)
    V = np.zeros(len(me.vertices) * 3)
    me.vertices.foreach_get('co', V)
    P = V.reshape(-1, 3)[vi] @ M[:3, :3].T + M[:3, 3]
    N = np.array([c.vector[:] for c in me.corner_normals]) @ np.linalg.inv(M[:3, :3])
    N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-12
    uv, inf, cor = np.zeros(n * 2, 'f4'), np.zeros(n * 2, 'f4'), np.zeros(n * 4, 'f4')
    me.uv_layers['UVMap'].data.foreach_get('uv', uv)
    me.uv_layers['info'].data.foreach_get('uv', inf)
    me.color_attributes['Cor'].data.foreach_get('color_srgb', cor)
    tri = np.array([t.loops[:] for t in me.loop_triangles]).reshape(-1, 3)
    if np.linalg.det(M[:3, :3]) < 0:
        tri = tri[:, ::-1]
    tudo = np.concatenate([para_jogo(P), para_jogo(N), uv.reshape(-1, 2), np.round(inf.reshape(-1, 2), 4), cor.reshape(-1, 4)], 1)
    _, i, inv = np.unique(np.round(tudo, 3), axis=0, return_index=True, return_inverse=True)
    t = tudo[i]
    ev.to_mesh_clear()
    return {'POSITION': t[:, :3].astype('f4'), 'NORMAL': t[:, 3:6].astype('f4'), 'TEXCOORD_0': t[:, 6:8].astype('f4'), 'COLOR_0': np.round(t[:, 10:14] * 255).astype('u1'),
            'TEXCOORD_1': t[:, 8:10].astype('f4')}, inv.reshape(-1)[tri]


def junta(partes):
    """Une [(atributos, triângulos)] em uma malha só."""
    at, tri, n = {}, [], 0
    for a, t in partes:
        for k, v in a.items():
            at.setdefault(k, []).append(v)
        tri.append(t + n)
        n += len(a['POSITION'])
    return {k: np.concatenate(v) for k, v in at.items()}, np.concatenate(tri)


_PBR = {0: ('Peca', None, 0.6, 0.0), 22: ('Lataria', None, 0.28, 0.35), 23: ('Vidro_fume', None, 0.06, 0.0), 26: ('Vidro', 0.35, 0.03, 0.0),
        24: ('Farol', None, 0.08, 0.0), 25: ('Lanterna', None, 0.15, 0.0), 17: ('Placa_luminosa', None, 0.5, 0.0)}


def material(i):
    """Material PBR (Principled) de um id do shader do jogo; a cor e a oclusão (AO) vêm da cor dos vértices."""
    import bpy
    nome, alfa, rug, met = _PBR.get(i, (f'Material_{i}', None, 0.7, 0.0))
    if nome in bpy.data.materials:
        return bpy.data.materials[nome]
    m = bpy.data.materials.new(nome)
    m.use_nodes = True
    bs = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    c = m.node_tree.nodes.new('ShaderNodeVertexColor')
    c.layer_name = 'Cor'
    m.node_tree.links.new(c.outputs['Color'], bs.inputs['Base Color'])
    bs.inputs['Roughness'].default_value, bs.inputs['Metallic'].default_value = rug, met
    if alfa:
        bs.inputs['Alpha'].default_value = alfa
    return m


def ler_anim(caminho):
    """{clipe: (tempos, rotações locais (q,19,4), posição do quadril (q,3))} de um anim_*.glb do jogo."""
    d = open(caminho, 'rb').read()
    n = struct.unpack('<I', d[12:16])[0]
    g, b = json.loads(d[20:20 + n]), d[28 + n:]

    def acc(i):
        a = g['accessors'][i]
        k = _K[a['type']]
        return np.frombuffer(b, '<f4', a['count'] * k, g['bufferViews'][a['bufferView']].get('byteOffset', 0)).reshape(a['count'], k)
    saida = {}
    for an in g['animations']:
        ts, rots, quad = None, None, None
        for c in an['channels']:
            s = an['samplers'][c['sampler']]
            v = acc(s['output'])
            if ts is None:
                ts = acc(s['input'])[:, 0].copy()
                rots = np.zeros((len(ts), 19, 4))
            if c['target']['path'] == 'rotation':
                rots[:, c['target']['node']] = v
            else:
                quad = v.astype(float).copy()
        saida[an['name']] = (ts, rots, quad)
    return saida
