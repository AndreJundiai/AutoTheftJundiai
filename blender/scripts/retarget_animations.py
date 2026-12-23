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


def _pes(rots, fem):
    """Vaivém dos tornozelos (esquerdo menos direito, para a frente) em cada quadro: diz em que ponto da passada o clipe está."""
    import humano as H
    from pessoas import _quat_m
    J, _ = H.esqueleto(fem)
    s = np.zeros(len(rots))
    for k, r in enumerate(rots):
        D0 = _quat_m(r[0])
        for c, sinal in ((13, 1), (16, -1)):
            D1 = D0 @ _quat_m(r[c])
            s[k] += sinal * (D1 @ (J[c + 1] - J[c]) + D1 @ _quat_m(r[c + 1]) @ (J[c + 2] - J[c + 1]))[2]
    return s


def alinha_fase(rots, quad, modelo, fem):
    """Gira o ciclo para começar com o mesmo pé do clipe `modelo`: o jogo troca andar por correr mantendo a fase."""
    n = len(rots) - 1  # o último quadro repete o primeiro
    a, b = _pes(rots[:-1], fem), _pes(modelo, fem)
    b = np.interp(np.arange(n) / n, np.linspace(0, 1, len(b)), b)
    a, b = a - a.mean(), b - b.mean()
    k = int(np.argmax([np.roll(a, -i) @ b for i in range(n)]))
    i = np.r_[np.arange(k, k + n) % n, k]
    r = rots[i].copy()
    for q in range(1, n + 1):  # o sinal dos quaternions segue contínuo na emenda
        r[q] *= np.where((r[q] * r[q - 1]).sum(1, keepdims=True) < 0, -1, 1)
    return r, quad[i].copy()


PASSADA = {'andar', 'correr', 'fugir'}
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


def converte_lidos(lidos, pasta=None, publicar=False, origem=''):
    """{'h': {clipe: (segundos, repouso, pose)}, 'm': {...}} -> anim_h e anim_m. publicar: grava no arquivo do repositório, e não no .local."""
    import _glb as G
    import humano as H
    import pisada
    for s in 'hm':
        if not lidos.get(s):
            continue
        fem = s == 'm'
        fim = '.glb' if publicar else '.local.glb'
        local = os.path.join(pasta or C.PESSOAS, f'anim_{s}{fim}')
        # parte do que já está instalado (assim as importações se somam)
        clipes = G.ler_anim(local if os.path.exists(local) else C.precisa(os.path.join(C.PESSOAS, f'anim_{s}.glb')))
        ruins = set(lidos[s]) - set(clipes)
        if ruins:
            raise SystemExit(f'ERRO: clipe desconhecido {sorted(ruins)}; existem {sorted(clipes)}')
        for c, (dur, G0, P) in lidos[s].items():
            r, q = adapta(G0, P, fem)
            if c not in UMA_VEZ:
                fecha_ciclo(r, q, max(5, len(r) // 10))
            if c in PASSADA:
                r, q = alinha_fase(r, q, clipes[c][1], fem)
                r, q = pisada.planta(r, q, H.esqueleto(fem)[0])
            clipes[c] = (np.linspace(0, dur, len(P)), r, q)
        grava(local, clipes, fem, 'Auto Theft Jundiai: blender/scripts/retarget_animations.py; ' + origem)


def converte(arquivos, pasta=None):
    """{clipe: fbx do Mixamo} -> anim_h.local.glb e anim_m.local.glb."""
    import import_mixamo as M
    lidos = {}
    for c, f in arquivos.items():
        lidos[c] = M.le_animacao(f)
        print(f'{c}: {os.path.basename(f)}, {lidos[c][0]:.2f} s, {len(lidos[c][2])} quadros')
    converte_lidos({'h': lidos, 'm': lidos}, pasta, origem='contém animações do Mixamo: não redistribuir')
    return 0


def personagem(fbx, nome, genero, altura):
    """Corpo com pele do Mixamo -> pessoa do jogo (duas malhas, 19 ossos), em public/models/pessoas/NOME.local.glb."""
    import bpy
    import andre
    import _esqueletos as E
    import _malhas as L
    import importar_animacao as I
    if genero not in ('h', 'm'):
        raise SystemExit('ERRO: o gênero do esqueleto é h ou m')
    arm, _, ossos = I.abre(fbx)
    arm.data.pose_position = 'REST'
    bpy.context.view_layer.update()
    base = np.array(arm.matrix_world)
    J0 = np.array([(E.B @ (base @ np.append(np.array(arm.data.bones[n].head_local), 1))[:3]) for n in ossos])
    dedo = {l: next((b for b in arm.data.bones if E.curto(b.name) == f'{l}HandMiddle1'), None) for l in ('Left', 'Right')}
    P0 = np.array([J0[i + 1] for i in range(18)] + [J0[18]])
    P0[2], P0[3], P0[4] = J0[3], J0[4], J0[4] + [0, 0.2, 0]
    for i, l in ((8, 'Left'), (12, 'Right')):
        P0[i] = E.B @ (base @ np.append(np.array(dedo[l].head_local), 1))[:3] if dedo[l] else 2 * J0[i] - J0[i - 1]
    corpos = [o for o in bpy.data.objects if o.type == 'MESH' and o.vertex_groups]
    if not corpos:
        raise SystemExit(f'ERRO: {fbx}: sem malha com pele (baixe "With Skin")')
    V, N, U, F, W, dados = L.le_corpo(corpos, L.pesos_dos_grupos(arm, ossos))
    chao = V[:, 1].min()
    destino = os.path.join(C.PESSOAS, nome + '.local.glb')
    andre.converte(V - [0, chao, 0], N, U, F, W, J0 - [0, chao, 0], P0 - [0, chao, 0], genero == 'm', dados, nome, 'Mixamo (não redistribuir o arquivo)', destino)
    C.registra_pessoa(nome, genero, altura)
    return 0


def main(a):
    pares = dict(x.split('=', 1) for x in a if '=' in x)
    if not pares:
        raise SystemExit(__doc__)
    return converte(pares)


if __name__ == '__main__':
    C.rodar(main)
