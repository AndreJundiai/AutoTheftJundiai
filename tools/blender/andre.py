"""O protagonista (André) no esqueleto comum das pessoas: python tools/blender/andre.py [saida.glb]

Lê o Nathan (Renderpeople, CC-BY 4.0, public/models/nathan), junta os 88 ossos dele nos 19 do jogo, leva o corpo para a pose de
repouso de humano.esqueleto e grava duas malhas (perto, longe). Assim ele usa os mesmos clipes, a mesma GPU e o mesmo código dos NPCs.
"""
import json
import os
import re
import sys

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import humano as H  # noqa: E402
from glb import Glb  # noqa: E402

AQUI = os.path.dirname(os.path.abspath(__file__))
NATHAN = os.path.join(AQUI, '../../public/models/nathan')
_FAMILIA = [('root|hip', 'Quadril'), ('spine_01', 'Coluna'), ('spine_02|spine_03', 'Peito'), ('neck', 'Pescoco'),
            ('shoulder', 'Ombro'), ('upperarm', 'Braco'), ('lowerarm', 'Antebraco'), ('hand|thumb|index|middle|ring|pinky', 'Mao'),
            ('upperleg', 'Coxa'), ('lowerleg', 'Canela'), ('foot|ball', 'Pe')]


def familia(nome):
    """Osso do Nathan -> osso do jogo."""
    n = re.sub(r'^rp_nathan_animated_003_walking_', '', nome)
    lado = {'l': '_E', 'r': '_D'}.get((re.search(r'_([lr])_', n + '_') or [0, ''])[1], '')
    for padrao, osso in _FAMILIA:
        if re.match(padrao, n):
            return H.O[osso + (lado if osso + lado in H.O else '')]
    return H.O['Cabeca']  # rosto


def ler():
    g = json.load(open(os.path.join(NATHAN, 'scene.gltf')))
    b = open(os.path.join(NATHAN, 'scene.bin'), 'rb').read()

    def acc(i):
        a = g['accessors'][i]
        v = g['bufferViews'][a['bufferView']]
        k = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]
        t = np.dtype({5126: '<f4', 5125: '<u4', 5123: '<u2', 5121: 'u1'}[a['componentType']])
        ini, passo = v.get('byteOffset', 0) + a.get('byteOffset', 0), v.get('byteStride', 0) or t.itemsize * k
        return np.ndarray((a['count'], k), t, b, ini, (passo, t.itemsize)).copy()
    p = g['meshes'][0]['primitives'][0]
    at = p['attributes']
    V, N, uv, Jt, Wt = (acc(at[k]).astype(float) for k in ('POSITION', 'NORMAL', 'TEXCOORD_0', 'JOINTS_0', 'WEIGHTS_0'))
    skin = g['skins'][0]
    juntas = np.array([np.linalg.inv(m.reshape(4, 4).T)[:3, 3] for m in acc(skin['inverseBindMatrices'])])
    nomes = [g['nodes'][j].get('name', '') for j in skin['joints']]
    W = np.zeros((len(V), 19))
    mapa = np.array([H.O['Quadril'] if n == '_rootJoint' else familia(n) for n in nomes])
    for c in range(4):
        np.add.at(W, (np.arange(len(V)), mapa[Jt[:, c].astype(int)]), Wt[:, c])
    W /= W.sum(1, keepdims=True)
    pos = lambda trecho: next(juntas[i] for i, n in enumerate(nomes) if 'walking_' + trecho in n)
    return V, N, uv, acc(p['indices']).reshape(-1, 3), W, pos


def main():
    saida = sys.argv[1] if len(sys.argv) > 1 else os.path.join(AQUI, '../../public/models/pessoas/andre.glb')
    V, N, uv, F, W, pos = ler()
    J0 = np.array([pos(k) for k in ('hip_', 'spine_01', 'spine_02', 'neck', 'head_0', 'shoulder_l', 'upperarm_l', 'lowerarm_l', 'hand_l', 'shoulder_r', 'upperarm_r',
                                    'lowerarm_r', 'hand_r', 'upperleg_l', 'lowerleg_l', 'foot_l', 'upperleg_r', 'lowerleg_r', 'foot_r')])
    # eixos do jogo: y = cima, z = frente, x = esquerda da pessoa
    cima = J0[H.O['Cabeca']] - J0[H.O['Quadril']]
    ey = np.eye(3)[np.abs(cima).argmax()] * np.sign(cima[np.abs(cima).argmax()])
    esq = J0[H.O['Braco_E']] - J0[H.O['Braco_D']]
    ex = np.eye(3)[np.abs(esq).argmax()] * np.sign(esq[np.abs(esq).argmax()])
    B = np.array([ex, ey, np.cross(ex, ey)])
    V, N, J0 = V @ B.T, N @ B.T, J0 @ B.T
    chao = V[:, 1].min()
    V, J0 = V - [0, chao, 0], J0 - [0, chao, 0]
    P0 = np.array([J0[i + 1] for i in range(18)] + [J0[18]])
    P0[H.O['Peito']], P0[H.O['Pescoco']] = J0[H.O['Pescoco']], J0[H.O['Cabeca']]
    for l in 'lr':
        i = H.O['Mao_' + ('E' if l == 'l' else 'D')]
        P0[i] = (pos(f'middle_01_{l}') @ B.T) - [0, chao, 0]
    img = open(os.path.join(NATHAN, 'textures/rp_nathan_animated_003_mat_baseColor.jpeg'), 'rb').read()
    converte(V, N, uv, F, W, J0, P0, False, (img, 'image/jpeg'), 'andre', 'corpo "Nathan Animated 003" por Renderpeople (CC-BY 4.0), modificado', saida)


def converte(V, N, uv, F, W, J0, P0, mulher, img, nome_mat, credito, saida):
    """Corpo com pele em qualquer repouso (eixos do jogo, pés em y = 0) -> .glb do jogo. J0/P0: juntas e pontas dos 19 ossos no repouso dele;
    img: (bytes, mime) da cor ou None. Usado também por blender/scripts/import_mixamo.py."""
    J, P = H.esqueleto(mulher)
    s = (J[4, 1] - J[15, 1]) / (J0[4, 1] - J0[15, 1])
    out, nor = np.zeros_like(V), np.zeros_like(V)
    for i, n in enumerate(H.OSSOS):
        X, R = (V - J0[i]) * s, np.eye(3)
        d0, d1 = P0[i] - J0[i], P[i] - J[i]
        if n[:-2] in ('Braco', 'Antebraco', 'Mao', 'Coxa', 'Canela'):
            R = H.alinha(d0, d1)
            X = X @ R.T
            if n[:-2] != 'Mao':
                u = d1 / np.linalg.norm(d1)
                X = X + np.outer(X @ u, u) * (np.linalg.norm(d1) / (np.linalg.norm(d0) * s) - 1)
        elif i < 4:
            X = X * [1, d1[1] / (d0[1] * s), 1]
        out += W[:, i:i + 1] * (X + J[i])
        nor += W[:, i:i + 1] * (N @ R.T)
    out[:, 1] -= out[:, 1].min()
    nor /= np.linalg.norm(nor, axis=1, keepdims=True)

    from pessoas import nos_esqueleto
    g = Glb('Auto Theft Jundiai: tools/blender/andre.py; ' + credito)
    nos_esqueleto(g, J)
    mat = g.material(nome_mat, g.imagem(*img) if img else None)
    # solda os vértices repetidos nas emendas da textura (senão a redução abre buracos)
    _, prim, inv = np.unique(np.round(out, 5), axis=0, return_index=True, return_inverse=True)
    inv = inv.ravel()
    for nome, alvo in (('perto', 12500), ('longe', 1300)):
        me = bpy.data.meshes.new(nome)
        T = inv[F]
        bons = (T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])
        me.from_pydata(out[prim].tolist(), [], T[bons].tolist())
        lu = me.uv_layers.new(name='uv')
        lu.data.foreach_set('uv', uv[F[bons].ravel()].astype('f4').ravel())
        ob = bpy.data.objects.new(nome, me)
        bpy.context.scene.collection.objects.link(ob)
        for i, n in enumerate(H.OSSOS):
            vg = ob.vertex_groups.new(name=n)
            for v in np.nonzero(W[prim, i] > 0.003)[0]:
                vg.add([int(v)], float(W[prim[v], i]), 'REPLACE')
        md = ob.modifiers.new('reduz', 'DECIMATE')
        md.ratio = min(1.0, alvo / len(me.polygons))
        me = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
        me.calc_loop_triangles()
        co = np.array([v.co for v in me.vertices])
        Wv = np.zeros((len(co), 19))
        for v in me.vertices:
            for gr in v.groups:
                Wv[v.index, gr.group] = gr.weight
        ordem = np.argsort(-Wv, 1)[:, :4]
        pw = np.take_along_axis(Wv, ordem, 1)
        pw /= pw.sum(1, keepdims=True)
        nv = np.array([v.normal for v in me.vertices])
        # direção da normal original (o lado de fora), forma da reduzida
        mapa, idx, sel, suv = {}, [], [], []
        for t in me.loop_triangles:
            for l, v in zip(t.loops, t.vertices):
                u = me.uv_layers[0].data[l].uv
                k = (v, round(u[0], 4), round(u[1], 4))
                if k not in mapa:
                    mapa[k] = len(sel)
                    sel.append(v)
                    suv.append((u[0], u[1]))
                idx.append(mapa[k])
        at = {'POSITION': co[sel].astype('f4'), 'NORMAL': nv[sel].astype('f4'), 'TEXCOORD_0': np.array(suv, 'f4'), 'JOINTS_0': ordem[sel].astype('u1'), 'WEIGHTS_0': pw[sel].astype('f4')}
        m = g.malha(nome, at, np.array(idx).reshape(-1, 3), mat)
        g.no(True, name=nome, mesh=m, skin=0)
        print(nome, len(idx) // 3, 'triângulos', len(sel), 'vértices')
    g.salvar(saida)


if __name__ == '__main__':
    main()
