"""Põe esqueleto e pele em um personagem parado e o deixa pronto para o jogo: o que o "auto-rigger" do Mixamo faz, sem conta e no seu computador.

    auto_rig.py CORPO.(glb|gltf|fbx|obj|blend) NOME h|m [--altura 1.0] [--marcas marcas.json] [--girar graus] [--rigify] [--saida PASTA]
                [--publicar --credito "autor, licença, endereço"]

O corpo deve estar em pé, com os braços abertos (T ou A). O programa acha as juntas pela forma, cria o esqueleto de 19 ossos e calcula os pesos
da pele por difusão de calor numa cópia fechada do corpo (assim roupa e cabelo soltos também funcionam). O personagem passa a usar todas as
animações do jogo. Se o arquivo já tiver um esqueleto conhecido (_esqueletos.py), a pele dele é aproveitada; --refazer ignora.

  --marcas    corrige juntas achadas erradas: JSON {"cotovelo_e": [x, y, z], ...} nas medidas do arquivo, com os pés em y = 0 e de frente (nomes em _medidas.MARCAS)
  --rigify    grava também blender/characters/NOME.blend com controles do Rigify, para animar à mão (importar_animacao.py traz de volta)
  --publicar  grava NOME.glb no repositório, em vez de NOME.local.glb (só neste computador). Pede --credito: confira a licença antes
"""
import json
import os

import numpy as np

import _comum as C
import _esqueletos as E
import _malhas as L


def abre_corpo(arquivo):
    """Importa o arquivo; devolve (malhas visíveis, armature ou None)."""
    import bpy
    C.precisa(arquivo)
    ext, cam = os.path.splitext(arquivo)[1].lower(), os.path.abspath(arquivo)
    if ext == '.blend':
        bpy.ops.wm.open_mainfile(filepath=cam)
    else:
        C.limpa()
        ops = {'.glb': bpy.ops.import_scene.gltf, '.gltf': bpy.ops.import_scene.gltf, '.fbx': bpy.ops.wm.fbx_import, '.obj': bpy.ops.wm.obj_import}
        if ext not in ops:
            raise SystemExit(f'ERRO: formato {ext} não aceito; use .glb, .gltf, .fbx, .obj ou .blend')
        ops[ext](filepath=cam)
    arm = next((o for o in bpy.data.objects if o.type == 'ARMATURE'), None)
    if arm:
        arm.data.pose_position = 'REST'
        bpy.context.view_layer.update()
    formas = {b.custom_shape for b in arm.pose.bones if b.custom_shape} if arm else set()  # desenho dos ossos não é corpo
    malhas = [o for o in bpy.data.objects if o.type == 'MESH' and o.data.polygons and o not in formas and o.visible_get()]
    if not malhas:
        raise SystemExit(f'ERRO: {arquivo}: sem malha')
    dg = bpy.context.evaluated_depsgraph_get()
    for o in malhas:  # espelho, máscara e outros modificadores valem; o esqueleto está em repouso
        if o.modifiers:
            me = bpy.data.meshes.new_from_object(o.evaluated_get(dg), preserve_all_data_layers=True, depsgraph=dg)
            o.modifiers.clear()
            o.data = me
    return malhas, arm


def copia_fechada(V, F, alt):
    """Objeto com uma casca única e fechada em volta do corpo (voxels), com pontos bem distribuídos."""
    import bpy
    me = bpy.data.meshes.new('casca')
    _, prim, inv = np.unique(np.round(V, 5), axis=0, return_index=True, return_inverse=True)
    T = inv.ravel()[F]
    T = T[(T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])]
    me.from_pydata((V[prim] @ E.B).tolist(), [], T.tolist())
    ob = bpy.data.objects.new('casca', me)
    bpy.context.scene.collection.objects.link(ob)
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    me.remesh_voxel_size = alt / 150
    bpy.ops.object.voxel_remesh()
    return ob


def pontos(ob):
    a = np.empty(len(ob.data.vertices) * 3)
    ob.data.vertices.foreach_get('co', a)
    return a.reshape(-1, 3) @ E.B.T


def esqueleto(J, P, nome='Esqueleto'):
    """Armature com os 19 ossos do jogo nas juntas achadas."""
    import bpy
    import humano as H
    arm = bpy.data.objects.new(nome, bpy.data.armatures.new(nome))
    bpy.context.scene.collection.objects.link(arm)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode='EDIT')
    for i, n in enumerate(H.OSSOS):
        b = arm.data.edit_bones.new(n)
        b.head, b.tail = J[i] @ E.B, P[i] @ E.B
        if H.PAI[i] >= 0:
            b.parent = arm.data.edit_bones[H.OSSOS[H.PAI[i]]]
    bpy.ops.object.mode_set(mode='OBJECT')
    return arm


def pesos_calor(casca, arm, nomes):
    """Pesos automáticos do Blender (difusão de calor) na casca: (n, len(nomes)). O que ele não resolver vai para o osso mais perto."""
    import bpy
    bpy.ops.object.select_all(action='DESELECT')
    casca.select_set(True)
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.parent_set(type='ARMATURE_AUTO')
    col = {n: i for i, n in enumerate(nomes)}
    qual = [col.get(g.name, -1) for g in casca.vertex_groups]
    W = np.zeros((len(casca.data.vertices), len(nomes)))
    for v in casca.data.vertices:
        for g in v.groups:
            if qual[g.group] >= 0:
                W[v.index, qual[g.group]] += g.weight
    faltou = W.sum(1) < 0.05
    if faltou.any():
        co = pontos(casca)[faltou] @ E.B
        d = []
        for n in nomes:
            b = arm.data.bones[n]
            a, c = np.array(b.head_local), np.array(b.tail_local)
            t = np.clip(((co - a) @ (c - a)) / max((c - a) @ (c - a), 1e-9), 0, 1)
            d.append(np.linalg.norm(co - a - np.outer(t, c - a), axis=1))
        W[faltou] = 0
        W[np.nonzero(faltou)[0], np.argmin(d, 0)] = 1
    return W / W.sum(1, keepdims=True), float(faltou.mean())


def leva(casca, W, V):
    """Pesos da casca para os pontos V do corpo de verdade (ponto mais perto na superfície, média nos cantos da face)."""
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    casca.data.calc_loop_triangles()
    co = pontos(casca)
    T = [t.vertices[:] for t in casca.data.loop_triangles]
    arv = BVHTree.FromPolygons([Vector(p) for p in co], T)
    unicos, inv = np.unique(np.round(V, 5), axis=0, return_inverse=True)
    S = np.zeros((len(unicos), W.shape[1]))
    for k, p in enumerate(unicos):
        q, _, i, _ = arv.find_nearest(Vector(p))
        a, b, c = T[i]
        q = np.array(q)
        ar = np.array([np.linalg.norm(np.cross(co[b] - q, co[c] - q)), np.linalg.norm(np.cross(co[c] - q, co[a] - q)), np.linalg.norm(np.cross(co[a] - q, co[b] - q))]) + 1e-12
        S[k] = (W[[a, b, c]] * (ar / ar.sum())[:, None]).sum(0)
    return S[inv.ravel()]


def analisa(V, F, fem, marcas=None):
    """Corpo sem esqueleto (pés em y = 0, de frente) -> (juntas, pontas, casca)."""
    import _medidas as M
    casca = copia_fechada(V, F, V[:, 1].max())
    Q = pontos(casca)
    J, P = M.acha(Q - [0, Q[:, 1].min(), 0], fem, {k: np.array(v, float) for k, v in (marcas or {}).items()})
    return J, P, casca


def rig_de_controle(casca, V, F, U, N, imagem, J, P, destino):
    """.blend com o rig completo do Rigify encaixado nas juntas e a pele pronta: para animar à mão."""
    import bpy

    import _extensoes
    import humano as H
    _extensoes.rigify()
    O = H.O
    bpy.ops.object.select_all(action='DESELECT')
    bpy.ops.object.armature_basic_human_metarig_add()
    meta = bpy.context.object
    bpy.ops.object.mode_set(mode='EDIT')
    eb = meta.data.edit_bones
    p = lambda v: np.asarray(v) @ E.B

    def poe(nome, a, b):
        eb[nome].head, eb[nome].tail = p(a), p(b)
    col = lambda t: J[O['Peito']] + (J[O['Pescoco']] - J[O['Peito']]) * t
    pesc = lambda t: J[O['Pescoco']] + (J[O['Cabeca']] - J[O['Pescoco']]) * t
    for n, a, b in (('spine', J[0], J[1]), ('spine.001', J[1], J[2]), ('spine.002', J[2], col(.5)), ('spine.003', col(.5), J[3]), ('spine.004', J[3], pesc(.5)), ('spine.005', pesc(.5), J[4]),
                    ('spine.006', J[4], P[4])):
        poe(n, a, b)
    for l, s in (('E', '.L'), ('D', '.R')):
        o, c = O['Ombro_' + l], O['Coxa_' + l]
        sx = 1 if l == 'E' else -1
        poe('shoulder' + s, J[o], J[o + 1] - [sx * 0.02, 0, 0])
        cot = J[o + 2] - [0, 0, 0.008]  # cotovelo um tico para trás e joelho para a frente: dizem ao IK para que lado dobrar
        poe('upper_arm' + s, J[o + 1], cot)
        poe('forearm' + s, cot, J[o + 3])
        poe('hand' + s, J[o + 3], P[o + 3])
        joe = J[c + 1] + [0, 0, 0.008]
        bola = np.array([P[c + 2][0], 0.02, P[c + 2][2]])
        poe('thigh' + s, J[c], joe)
        poe('shin' + s, joe, J[c + 2])
        poe('foot' + s, J[c + 2], bola)
        poe('toe' + s, bola, bola + [0, 0, 0.07])
        cal = np.array([J[c + 2][0], 0, J[c + 2][2] - 0.05])
        poe('heel.02' + s, cal - [sx * 0.04, 0, 0], cal + [sx * 0.04, 0, 0])
        poe('pelvis' + s, J[0], J[0] + (J[c] - J[0]) * [1, 0, 1] + [0, 0.12, 0.06])
        pei = col(.45) + [sx * 0.09, 0, 0.02]
        poe('breast' + s, pei, pei + [0, 0, 0.11])
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.pose.rigify_generate()
    rig = bpy.context.object
    rig.name = 'Rig'
    nomes = [b.name for b in rig.data.bones if b.use_deform]
    casca.vertex_groups.clear()
    casca.modifiers.clear()
    W, _ = pesos_calor(casca, rig, nomes)
    # malha final, soldada, com a textura
    _, prim, inv = np.unique(np.round(V, 5), axis=0, return_index=True, return_inverse=True)
    inv = inv.ravel()
    T = inv[F]
    bons = (T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])
    me = bpy.data.meshes.new('Corpo')
    me.from_pydata((V[prim] @ E.B).tolist(), [], T[bons].tolist())
    uv = U[F[bons].ravel()]
    me.uv_layers.new(name='UVMap').data.foreach_set('uv', np.stack([uv[:, 0], 1 - uv[:, 1]], 1).astype('f4').ravel())
    me.shade_smooth()
    corpo = bpy.data.objects.new('Corpo', me)
    bpy.context.scene.collection.objects.link(corpo)
    S = leva(casca, W, V[prim])
    for i, n in enumerate(nomes):
        g = corpo.vertex_groups.new(name=n)
        for v in np.nonzero(S[:, i] > 0.004)[0]:
            g.add([int(v)], float(S[v, i]), 'REPLACE')
    corpo.parent = rig
    corpo.modifiers.new('Esqueleto', 'ARMATURE').object = rig
    img = bpy.data.images.new('cor', 8, 8)
    img.source = 'FILE'
    img.pack(data=imagem[0], data_len=len(imagem[0]))
    mt = bpy.data.materials.new('Corpo')
    mt.use_nodes = True
    nt = mt.node_tree
    tx = nt.nodes.new('ShaderNodeTexImage')
    tx.image = img
    bs = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
    bs.inputs['Roughness'].default_value = 0.8
    nt.links.new(tx.outputs['Color'], bs.inputs['Base Color'])
    me.materials.append(mt)
    fica = {corpo.name, rig.name, meta.name} | {o.name for o in bpy.data.objects if o.name.startswith('WGT-')}
    for o in list(bpy.data.objects):
        if o.name not in fica:
            bpy.data.objects.remove(o)
    meta.hide_set(True)
    bpy.context.scene.render.fps = 30
    os.makedirs(os.path.dirname(destino), exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=destino, compress=True)
    print(f'{os.path.relpath(destino, C.RAIZ)}: rig do Rigify com {len(rig.data.bones)} ossos ({len(nomes)} de deformação)')


def main(a):
    import argparse
    p = argparse.ArgumentParser(prog='auto_rig.py', description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('corpo')
    p.add_argument('nome')
    p.add_argument('genero', choices=('h', 'm'))
    p.add_argument('--altura', type=float, default=1.0)
    p.add_argument('--marcas')
    p.add_argument('--girar', type=float)
    p.add_argument('--rigify', action='store_true')
    p.add_argument('--refazer', action='store_true')
    p.add_argument('--saida')
    p.add_argument('--publicar', action='store_true')
    p.add_argument('--credito', default='')
    o = p.parse_args(a)
    if o.publicar and not o.credito:
        raise SystemExit('ERRO: --publicar pede --credito "autor, licença, endereço". Só publique corpo cuja licença permite.')
    import andre
    import humano as H
    import _medidas as M
    malhas, arm = abre_corpo(o.corpo)
    fam, ossos = E.identifica([b.name for b in arm.data.bones]) if arm and not o.refazer else (None, None)
    V, N, U, F, W, imagem = L.le_corpo(malhas, L.pesos_dos_grupos(arm, ossos) if fam else None)
    if fam:
        print(f'esqueleto "{fam}" reconhecido: aproveito a pele dele (--refazer para ignorar)')
    # de pé, de frente e com os pés no chão
    R = H.rot(np.array([0, 1.0, 0]), np.radians(o.girar)) if o.girar is not None else M.endireita(V)
    V, N = V @ R.T, N @ R.T
    desl = np.array([(V[:, 0].max() + V[:, 0].min()) / 2, V[:, 1].min(), 0])
    V = V - desl
    alt = V[:, 1].max()
    esc = 1.0 if 0.9 < alt < 2.6 else (1.64 if o.genero == 'm' else 1.76) / alt  # arquivo em centímetros, polegadas...
    if esc != 1:
        print(f'altura de {alt:.2f} no arquivo: passo para {alt * esc:.2f} m')
    V = V * esc
    if fam:
        base = np.array(arm.matrix_world)
        J = np.array([R @ E.B @ (base @ np.append(np.array(arm.data.bones[n].head_local), 1))[:3] for n in ossos])
        J = (J - desl) * esc
        P = M.pontas(J, V)
        casca = copia_fechada(V, F, V[:, 1].max()) if o.rigify else None
    else:
        marcas = json.load(open(C.precisa(o.marcas))) if o.marcas else {}
        ruins = set(marcas) - set(M.MARCAS)
        if ruins:
            raise SystemExit(f'ERRO: marcas desconhecidas {sorted(ruins)}; use {M.MARCAS}')
        J, P, casca = analisa(V, F, o.genero == 'm', {k: np.array(v, float) * esc for k, v in marcas.items()})
        Wc, sem = pesos_calor(casca, esqueleto(J, P), H.OSSOS)
        W = leva(casca, Wc, V)
        print(f'juntas achadas; pele calculada em {len(Wc)} pontos ({sem:.1%} sem solução, no osso mais perto)')
    destino = os.path.join(o.saida or C.PESSOAS, o.nome + ('.glb' if o.publicar else '.local.glb'))
    andre.converte(V, N, U, F, W, J, P, o.genero == 'm', imagem, o.nome, o.credito or 'corpo importado (confira a licença antes de publicar)', destino)
    print(f'{os.path.relpath(destino, C.RAIZ)}: {os.path.getsize(destino) // 1024} KB')
    if not o.saida:
        C.registra_pessoa(o.nome, o.genero, o.altura, o.publicar)
    if o.rigify:
        rig_de_controle(casca, V, F, U, N, imagem, J, P, os.path.join(o.saida or os.path.join(C.BLEND, 'characters'), o.nome + '.blend'))
    return 0


if __name__ == '__main__':
    C.rodar(main)
