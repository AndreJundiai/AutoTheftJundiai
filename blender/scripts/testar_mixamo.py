"""Prova do importador sem arquivo do Mixamo: monta um FBX com os nomes e o repouso em T do Mixamo (em centímetros), anima com um clipe do
jogo, importa de volta e mede o erro de direção de cada osso.   testar_mixamo.py [pasta]"""
import os
import sys

import numpy as np

import _comum as C


def fabrica(caminho, nome_clipe, corpo=False):
    """FBX sintético: esqueleto do jogo com braços em T, ossos mixamorig:*, animado com `nome_clipe`."""
    import bpy
    import humano as H
    import _glb as G
    import import_mixamo as M
    from mathutils import Matrix
    from pessoas import _quat_m
    C.limpa()
    J, P = H.esqueleto(False)
    T, R0 = J.copy(), np.tile(np.eye(3), (19, 1, 1))  # R0: leva o repouso do jogo ao repouso em T
    for i0, s in ((6, 1), (10, -1)):
        R = H.alinha(J[i0 + 1] - J[i0], np.array([s, 0, 0.0]))
        for i in (i0, i0 + 1, i0 + 2):
            R0[i] = R
            T[i] = T[i0] + R @ (J[i] - J[i0])
    Pt = np.array([T[i] + R0[i] @ (P[i] - J[i]) for i in range(19)])
    arm = bpy.data.armatures.new('Armature')
    ob = bpy.data.objects.new('Armature', arm)
    bpy.context.scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    ob.scale = (0.01,) * 3
    bpy.ops.object.mode_set(mode='EDIT')
    bl = lambda p: (np.array(p) @ M.B) * 100
    for i in range(19):
        b = arm.edit_bones.new('mixamorig:' + M._PRINCIPAL[i])
        b.head, b.tail = bl(T[i]), bl(Pt[i] if np.linalg.norm(Pt[i] - T[i]) > 0.02 else T[i] + [0, 0.1, 0])
        b.roll = 0.3 * i  # rolagem qualquer: não pode influir
        if H.PAI[i] >= 0:
            b.parent = arm.edit_bones['mixamorig:' + M._PRINCIPAL[H.PAI[i]]]
    bpy.ops.object.mode_set(mode='POSE')
    ts, rots, quad = G.ler_anim(os.path.join(C.PESSOAS, 'anim_h.glb'))[nome_clipe]
    cena = bpy.context.scene
    cena.render.fps = 30
    cena.frame_start, cena.frame_end = 0, len(ts) - 1
    verdade = []
    for k in range(len(ts)):
        D, pos = np.zeros((19, 3, 3)), np.zeros((19, 3))
        for i in range(19):
            p = H.PAI[i]
            q = _quat_m(rots[k, i] / np.linalg.norm(rots[k, i]))
            D[i] = q if p < 0 else D[p] @ q
            pos[i] = quad[k] if p < 0 else pos[p] + D[p] @ (J[i] - J[p])
        verdade.append(D)
        for i in range(19):
            pb = ob.pose.bones['mixamorig:' + M._PRINCIPAL[i]]
            X = np.eye(4)
            X[:3, :3] = M.B.T @ (D[i] @ R0[i].T) @ M.B @ np.array(pb.bone.matrix_local)[:3, :3]
            X[:3, 3] = bl(pos[i])
            pb.matrix = Matrix(X.tolist())
            bpy.context.view_layer.update()
            pb.keyframe_insert('rotation_quaternion', frame=k)
            if i == 0:
                pb.keyframe_insert('location', frame=k)
    bpy.ops.object.mode_set(mode='OBJECT')
    if corpo:  # boneco de caixas com pele, para testar --personagem
        import bmesh
        bm, w = bmesh.new(), []
        for i in range(19):
            c = (T[i] + Pt[i]) / 2 if np.linalg.norm(Pt[i] - T[i]) > 0.02 else T[i]
            for v in bmesh.ops.create_cube(bm, size=1)['verts']:
                v.co = bl(c + (np.array(v.co[:]) @ M.B.T) * 0.12)
                w.append(i)
        me = bpy.data.meshes.new('Body')
        bm.to_mesh(me)
        me.uv_layers.new(name='UVMap')
        bo = bpy.data.objects.new('Body', me)
        cena.collection.objects.link(bo)
        bo.parent = ob
        for i in range(19):
            bo.vertex_groups.new(name='mixamorig:' + M._PRINCIPAL[i]).add([v for v, x in enumerate(w) if x == i], 1.0, 'REPLACE')
        bo.modifiers.new('a', 'ARMATURE').object = ob
    bpy.ops.export_scene.fbx(filepath=caminho, add_leaf_bones=True, bake_anim=True, bake_anim_simplify_factor=0, object_types={'ARMATURE', 'MESH'})
    return np.array(verdade), np.array(quad)


def main(a):
    import humano as H
    import import_mixamo as M
    import retarget_animations as R
    from pessoas import _quat_m
    pasta = a[0] if a else os.path.join(M.PASTA, 'teste')
    os.makedirs(pasta, exist_ok=True)
    ruim = 0
    for clipe, corpo in (('andar', True), ('acenar', True), ('sentar', True)):
        fbx = os.path.join(pasta, clipe + '.fbx')
        D, quad = fabrica(fbx, clipe, corpo)
        dur, G0, G = M.le_animacao(fbx)
        r, q = R.adapta(G0, G, False)
        J, P = H.esqueleto(False)
        erro = 0.0
        n = min(len(D), len(r))
        for k in range(n):
            E = np.zeros((19, 3, 3))
            for i in range(19):
                p = H.PAI[i]
                m = _quat_m(r[k, i])
                E[i] = m if p < 0 else E[p] @ m
                d = P[i] - J[i]
                if np.linalg.norm(d) > 0.02:
                    u, v = E[i] @ d, D[k][i] @ d
                    erro = max(erro, float(np.degrees(np.arccos(np.clip(u @ v / (np.linalg.norm(u) * np.linalg.norm(v)), -1, 1)))))
        alt = float(np.abs(q[:n, 1] - quad[:n, 1]).max())
        ok = erro < 2.0 and alt < 0.02 and len(D) == len(r)
        ruim += not ok
        print(f'{clipe}: {len(D)} quadros -> {len(r)}; maior erro de direção {erro:.2f} graus; altura do quadril {alt * 100:.1f} cm: {"ok" if ok else "REPROVADO"}')
    # caminho completo: os três FBX viram anim_*.local.glb, e o boneco de caixas vira uma pessoa de 19 ossos (numa pasta de teste)
    R.converte({c: os.path.join(pasta, c + '.fbx') for c in ('andar', 'acenar', 'sentar')}, pasta)
    antes, C.PESSOAS = C.PESSOAS, pasta
    try:
        R.personagem(os.path.join(pasta, 'sentar.fbx'), 'boneco', 'h', 1.0)
    finally:
        C.PESSOAS = antes
    for f in ('anim_h.local.glb', 'anim_m.local.glb', 'boneco.local.glb'):
        ruim += not os.path.exists(os.path.join(pasta, f))
    return 1 if ruim else 0


if __name__ == '__main__':
    C.rodar(main)
