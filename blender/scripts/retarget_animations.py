"""Passa animações de outro esqueleto (Mixamo) para os 19 ossos do jogo, nos corpos de homem e de mulher.

    retarget_animations.py clipe=arquivo.fbx [clipe=arquivo.fbx ...]     ex.: andar=mixamo/animacoes/walking.fbx

Conta de cada osso: rotação no mundo em relação ao repouso de origem × alinhamento do repouso do jogo (braço a 45°) com o de origem
(braço em T). O quadril é escalado pelo comprimento da perna e os pés são recolocados no chão. A animação sai no lugar (sem andar):
quem anda é o jogo, e a passada é medida no próprio clipe (render/Multidao::medirPassada), então o pé não desliza.
Grava public/models/pessoas/anim_{h,m}.local.glb (fora do Git), com os clipes próprios nos nomes que faltarem.
"""
import os

import numpy as np

import _comum as C


def _quat(M):
    from pessoas import _m_quat
    return _m_quat(M)


def adapta(G0, G, fem, no_lugar=True):
    """Repouso (19,4,4) e pose (q,19,4,4) de origem -> rotações locais (q,19,4) e quadril (q,3) no esqueleto do jogo."""
    import humano as H
    J, P = H.esqueleto(fem)
    Jv = G0[:, :3, 3]
    A = np.tile(np.eye(3), (19, 1, 1))
    for i, n in enumerate(H.OSSOS):
        if n[:-2] in ('Braco', 'Antebraco', 'Coxa', 'Canela'):
            A[i] = H.alinha(J[i + 1] - J[i], Jv[i + 1] - Jv[i])
        elif n[:-2] == 'Mao':
            A[i] = H.alinha(P[i] - J[i], Jv[i] - Jv[i - 1])
    chao = min(Jv[15, 1], Jv[18, 1]) - J[15, 1] * (Jv[13, 1] - Jv[15, 1]) / (J[13, 1] - J[15, 1])  # sola da origem, pela altura do tornozelo
    esc = (J[13, 1] - J[15, 1]) / (Jv[13, 1] - Jv[15, 1])
    q = len(G)
    rots, quad = np.zeros((q, 19, 4)), np.zeros((q, 3))
    ini, fim = G[0, 0, :3, 3], G[-1, 0, :3, 3]
    for k in range(q):
        D = np.array([G[k, i, :3, :3] @ G0[i, :3, :3].T @ A[i] for i in range(19)])
        h = G[k, 0, :3, 3].copy()
        if no_lugar:  # tira o avanço constante; o balanço do corpo fica
            h[[0, 2]] -= (fim - ini)[[0, 2]] * k / (q - 1) + ini[[0, 2]] - Jv[0, [0, 2]]
        pos = np.zeros((19, 3))
        pos[0] = [J[0, 0] + (h[0] - Jv[0, 0]) * esc, (h[1] - chao) * esc, J[0, 2] + (h[2] - Jv[0, 2]) * esc]
        for i in range(1, 19):
            p = H.PAI[i]
            pos[i] = pos[p] + D[p] @ (J[i] - J[p])
        # altura: o pé mais baixo fica na mesma altura (escalada) que na origem
        sola = lambda Pj, R, Jx, i, zs: min((R @ np.array([0, -Jx, z]) + Pj)[1] for z in zs)
        velho = min(sola(G[k, i, :3, 3] - [0, chao, 0], G[k, i, :3, :3] @ G0[i, :3, :3].T, Jv[i, 1] - chao, i, (-0.05 / esc, 0.17 / esc)) for i in (15, 18))
        novo = min(sola(pos[i], D[i], J[i, 1], i, (-0.05, 0.17)) for i in (15, 18))
        quad[k] = pos[0] + [0, velho * esc - novo, 0]
        for i in range(19):
            p = H.PAI[i]
            r = _quat(D[i] if p < 0 else D[p].T @ D[i])
            rots[k, i] = -r if k and r @ rots[k - 1, i] < 0 else r
    return rots, quad


def fecha_ciclo(rots, quad, n=5):
    """Mistura o fim com o começo: o clipe repete sem salto."""
    q = len(rots)
    n = min(n, q // 4)
    for k in range(n):
        w = (k + 1) / (n + 1)
        i = q - n + k
        alvo_r, alvo_q = rots[0], quad[0]
        for b in range(19):
            a = rots[i, b]
            t = alvo_r[b] if a @ alvo_r[b] >= 0 else -alvo_r[b]
            r = a * (1 - w) + t * w
            rots[i, b] = r / np.linalg.norm(r)
        quad[i] = quad[i] * (1 - w) + alvo_q * w
    rots[-1], quad[-1] = np.where((rots[-1] * rots[0]).sum(1, keepdims=True) < 0, -rots[0], rots[0]), quad[0]


UMA_VEZ = {'pousar', 'reagir', 'pular'}


def grava(caminho, clipes, fem, origem):
    from glb import Glb
    from pessoas import nos_esqueleto
    import humano as H
    g = Glb(origem)
    nos_esqueleto(g, H.esqueleto(fem)[0])
    g.g['animations'] = []
    for nome, (ts, rots, quad) in clipes.items():
        ent = g.acessor(np.asarray(ts, 'f4'), limites=True)
        sam = [{'input': ent, 'output': g.acessor(rots[:, i].astype('f4')), 'interpolation': 'LINEAR'} for i in range(19)]
        ch = [{'sampler': i, 'target': {'node': i, 'path': 'rotation'}} for i in range(19)]
        sam.append({'input': ent, 'output': g.acessor(np.asarray(quad, 'f4')), 'interpolation': 'LINEAR'})
        ch.append({'sampler': 19, 'target': {'node': 0, 'path': 'translation'}})
        g.g['animations'].append({'name': nome, 'samplers': sam, 'channels': ch})
    del g.g['meshes'], g.g['materials']
    g.salvar(caminho)
    print(f'{os.path.relpath(caminho, C.RAIZ)}: {len(clipes)} clipes, {os.path.getsize(caminho) // 1024} KB')


def converte(arquivos, pasta=None):
    """{clipe: fbx} -> anim_h.local.glb e anim_m.local.glb."""
    import _glb as G
    import import_mixamo as M
    lidos = {}
    for c, f in arquivos.items():
        dur, G0, P = M.le_animacao(f)
        lidos[c] = (dur, G0, P)
        print(f'{c}: {os.path.basename(f)}, {dur:.2f} s, {len(P)} quadros')
    for s, fem in (('h', False), ('m', True)):
        clipes = G.ler_anim(C.precisa(os.path.join(C.PESSOAS, f'anim_{s}.glb')))
        ruins = set(lidos) - set(clipes)
        if ruins:
            raise SystemExit(f'ERRO: clipe desconhecido {sorted(ruins)}; existem {sorted(clipes)}')
        for c, (dur, G0, P) in lidos.items():
            r, q = adapta(G0, P, fem)
            if c not in UMA_VEZ:
                fecha_ciclo(r, q)
            clipes[c] = (np.linspace(0, dur, len(P)), r, q)
        grava(os.path.join(pasta or C.PESSOAS, f'anim_{s}.local.glb'), clipes, fem, 'Auto Theft Jundiai: blender/scripts/retarget_animations.py (contém animações do Mixamo: não redistribuir)')
    return 0


def personagem(fbx, nome, genero, altura):
    """Corpo com pele do Mixamo -> pessoa do jogo (duas malhas, 19 ossos), em public/models/pessoas/NOME.local.glb."""
    import bpy
    import andre
    import humano as H
    import import_mixamo as M
    if genero not in ('h', 'm'):
        raise SystemExit('ERRO: o gênero do esqueleto é h ou m')
    arm, ossos = M.abre(fbx)
    arm.data.pose_position = 'REST'
    bpy.context.view_layer.update()
    base = np.array(arm.matrix_world)
    J0 = np.array([(M.B @ (base @ np.append(np.array(arm.data.bones[n].head_local), 1))[:3]) for n in ossos])
    dedo = {l: next((b for b in arm.data.bones if M.curto(b.name) == f'{l}HandMiddle1'), None) for l in ('Left', 'Right')}
    P0 = np.array([J0[i + 1] for i in range(18)] + [J0[18]])
    P0[2], P0[3], P0[4] = J0[3], J0[4], J0[4] + [0, 0.2, 0]
    for i, l in ((8, 'Left'), (12, 'Right')):
        P0[i] = M.B @ (base @ np.append(np.array(dedo[l].head_local), 1))[:3] if dedo[l] else 2 * J0[i] - J0[i - 1]
    Vs, Ns, Us, Fs, Ws, n0, imagem = [], [], [], [], [], 0, None
    for o in bpy.data.objects:
        if o.type != 'MESH' or not o.vertex_groups:
            continue
        me = o.data
        me.calc_loop_triangles()
        Mw = np.array(o.matrix_world)
        co = np.array([v.co[:] for v in me.vertices]) @ Mw[:3, :3].T + Mw[:3, 3]
        W = np.zeros((len(co), 19))
        alvo = {}
        for g in o.vertex_groups:
            f = M.familia(g.name)
            b = arm.data.bones.get(g.name)
            while f is None and b is not None and b.parent:
                b = b.parent
                f = M.familia(b.name)
            alvo[g.index] = H.O[f] if f else 0
        for v in me.vertices:
            for g in v.groups:
                W[v.index, alvo[g.group]] += g.weight
        W[W.sum(1) < 1e-6, 0] = 1
        W /= W.sum(1, keepdims=True)
        li = np.array([l.vertex_index for l in me.loops])
        uv = np.array([d.uv[:] for d in me.uv_layers[0].data]) if me.uv_layers else np.zeros((len(li), 2))
        uv = np.stack([uv[:, 0], 1 - uv[:, 1]], 1)  # glTF conta v de cima para baixo
        nor = np.array([c.vector[:] for c in me.corner_normals]) @ np.linalg.inv(Mw[:3, :3])
        Vs.append(co[li] @ M.B.T); Ns.append(nor @ M.B.T); Us.append(uv); Ws.append(W[li])
        Fs.append(np.array([t.loops[:] for t in me.loop_triangles]) + n0)
        n0 += len(li)
        for mt in me.materials:
            for nd in (mt.node_tree.nodes if mt and mt.node_tree else []):
                if nd.type == 'TEX_IMAGE' and nd.image and imagem is None and any(l.to_socket.name == 'Base Color' for s in nd.outputs for l in s.links):
                    imagem = nd.image
    if not Vs:
        raise SystemExit(f'ERRO: {fbx}: sem malha com pele (baixe "With Skin")')
    V, N, U, F, W = (np.concatenate(x) for x in (Vs, Ns, Us, Fs, Ws))
    dados = None
    if imagem:
        tmp = os.path.join(M.PASTA, nome + '_cor.png')
        if max(imagem.size) > 1024:
            k = 1024 / max(imagem.size)
            imagem.scale(int(imagem.size[0] * k), int(imagem.size[1] * k))
        imagem.filepath_raw, imagem.file_format = tmp, 'PNG'
        imagem.save()
        dados = (open(tmp, 'rb').read(), 'image/png')
    chao = V[:, 1].min()
    destino = os.path.join(C.PESSOAS, nome + '.local.glb')
    andre.converte(V - [0, chao, 0], N, U, F, W, J0 - [0, chao, 0], P0 - [0, chao, 0], genero == 'm', dados, nome, 'Mixamo (não redistribuir o arquivo)', destino)
    print(f'Acrescente em public/models/pessoas/pessoas.local.txt:  {nome}.local.glb {genero} {altura:.3f}')
    return 0


def main(a):
    pares = dict(x.split('=', 1) for x in a if '=' in x)
    if not pares:
        raise SystemExit(__doc__)
    return converte(pares)


if __name__ == '__main__':
    C.rodar(main)
