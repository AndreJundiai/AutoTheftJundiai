"""Põe no jogo uma animação de qualquer esqueleto conhecido: BVH (CMU e outros), FBX, glTF/GLB ou .blend (Rigify, MPFB2).

    importar_animacao.py CLIPE ARQUIVO [--trecho 2.0 6.0] [--ciclo 0.9 1.3] [--genero h|m|hm] [--saida PASTA] [--publicar]

CLIPE é um nome do jogo (parado, andar, correr, conversar...). --trecho usa só esses segundos; --ciclo procura dentro do trecho o pedaço
que melhor repete, com duração entre os dois valores. Sem --publicar, grava anim_*.local.glb (só neste computador, fora do Git);
com --publicar, grava anim_*.glb, que vai para o repositório: use só com arquivos cuja licença permite.
Esqueletos: ver _esqueletos.py. A rotação da pessoa é corrigida: ela sempre olha (ou anda) para a frente do jogo.
"""
import os

import numpy as np

import _comum as C
import _esqueletos as E


def abre(arquivo):
    """Importa o arquivo numa cena vazia; devolve (armature, família, nomes dos 19 ossos)."""
    import bpy
    C.precisa(arquivo)
    ext = os.path.splitext(arquivo)[1].lower()
    cam = os.path.abspath(arquivo)
    if ext == '.blend':
        bpy.ops.wm.open_mainfile(filepath=cam)
    else:
        C.limpa()
        if ext == '.fbx':
            bpy.ops.wm.fbx_import(filepath=cam, ignore_leaf_bones=False)
        elif ext == '.bvh':
            import addon_utils
            addon_utils.enable('io_anim_bvh')
            bpy.ops.import_anim.bvh(filepath=cam, axis_forward='-Z', axis_up='Y', use_fps_scale=False, update_scene_fps=True, update_scene_duration=True)
        elif ext in ('.glb', '.gltf'):
            bpy.ops.import_scene.gltf(filepath=cam)
        else:
            raise SystemExit(f'ERRO: {arquivo}: formato {ext} não aceito (use .bvh, .fbx, .glb, .gltf ou .blend)')
    dica = 'sem esqueleto'
    for o in sorted((o for o in bpy.data.objects if o.type == 'ARMATURE'), key=lambda o: o.animation_data is None or o.animation_data.action is None):
        fam, ossos = E.identifica([b.name for b in o.data.bones])
        if fam:
            return o, fam, ossos
        falta = [n for n in E.FAMILIAS[ossos[0]] if n not in {E.curto(b.name) for b in o.data.bones}]
        dica = f'esqueleto desconhecido; o mais parecido é "{ossos[0]}", mas faltam {falta}'
    raise SystemExit(f'ERRO: {arquivo}: {dica}')


def le(arquivo, fps=30, trecho=None):
    """(segundos, repouso (19,4,4), pose (q,19,4,4)) em metros e nos eixos do jogo."""
    import bpy
    arm, fam, ossos = abre(arquivo)
    if arm.animation_data is None or arm.animation_data.action is None:
        raise SystemExit(f'ERRO: {arquivo}: sem animação')
    M = np.eye(4)
    M[:3, :3] = E.B
    Mi = np.linalg.inv(M)
    cena = bpy.context.scene
    cps = cena.render.fps / cena.render.fps_base
    ini, fim = (float(x) for x in arm.animation_data.action.frame_range)

    def pose(f):
        cena.frame_set(int(f), subframe=f - int(f))
        base = np.array(arm.matrix_world)
        return [M @ base @ np.array(arm.pose.bones[n].matrix) @ Mi for n in ossos]
    if fam == 'cmu':  # no BVH da CMU o repouso não tem rotação; a pose em T é o primeiro quadro
        G0 = np.array(pose(ini))
        ini += 1
    else:
        base = np.array(arm.matrix_world)
        G0 = np.array([M @ base @ np.array(arm.data.bones[n].matrix_local) @ Mi for n in ossos])
    if trecho:
        ini, fim = max(ini, ini + trecho[0] * cps), min(fim, ini + trecho[1] * cps)
    dur = (fim - ini) / cps
    if dur <= 0:
        raise SystemExit(f'ERRO: {arquivo}: o trecho pedido está fora da animação')
    q = max(2, int(round(dur * fps)) + 1)
    G = np.array([pose(ini + (fim - ini) * k / (q - 1)) for k in range(q)])
    for X in (G0, G.reshape(-1, 4, 4)):  # tira a escala (FBX em centímetros)
        X[:, :3, :3] /= np.linalg.norm(X[:, :3, :3], axis=1, keepdims=True)
    if fam in ('mixamo', 'cmu'):
        for a, b in ((6, 7), (10, 11)):  # arquivo sem pele pode trazer a 1ª pose como repouso: o resultado sairia torto
            d = G0[b, :3, 3] - G0[a, :3, 3]
            if abs(d[1]) > 0.5 * np.linalg.norm(d):
                raise SystemExit(f'ERRO: {arquivo}: o repouso não é a pose em T' + ('. Baixe de novo com a opção "With Skin".' if fam == 'mixamo' else ''))
    return dur, G0, G


def ciclo(G, menor, maior, fps=30):
    """(i, j): o pedaço do clipe que melhor repete, com duração entre menor e maior (s). Compara posição e velocidade das juntas e
    dá preferência a pedaços com gesto (senão uma conversa viraria o trecho em que a pessoa está parada)."""
    P = G[:, :, :3, 3] - G[:, :1, :3, 3]
    esc = np.linalg.norm(P[0, 4]) or 1.0
    X = np.concatenate([P, np.gradient(P, axis=0) * fps * 0.12], 2).reshape(len(P), -1) / esc
    anda = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P[:, [8, 12]], axis=0), axis=2).mean(1))]) / esc  # caminho das mãos
    melhor = None
    for n in range(max(2, int(menor * fps)), min(len(X) - 1, int(maior * fps)) + 1):
        d = np.linalg.norm(X[n:] - X[:-n], axis=1) / (0.2 + (anda[n:] - anda[:-n]) / n * fps)
        i = int(d.argmin())
        if melhor is None or d[i] < melhor[0]:
            melhor = (float(d[i]), i, i + n)
    if melhor is None:
        raise SystemExit('ERRO: o trecho é menor que o ciclo pedido')
    return melhor[1], melhor[2]


def apruma(G0, G):
    """Em alguns atores da CMU o quadril foi marcado para a frente e a pessoa parada fica "caindo" para a frente. Gira as pernas em volta do
    quadril até os pés ficarem, na média, embaixo dele. Só para quem está de pé e parado."""
    perna = np.linalg.norm(G0[13, :3, 3] - G0[15, :3, 3])
    lado = G[:, 13, :3, 3] - G[:, 16, :3, 3]
    lado = lado / np.linalg.norm(lado, axis=1, keepdims=True)
    frente = np.cross(lado, [0, 1, 0])
    d = (((G[:, 15, :3, 3] + G[:, 18, :3, 3]) / 2 - G[:, 0, :3, 3]) * frente).sum(1).mean() / perna
    alto = (G[:, 0, 1, 3] - np.minimum(G[:, 15, 1, 3], G[:, 18, 1, 3])).mean() / perna
    if alto < 0.95 or not 0.03 < abs(d) < 0.2:
        return G
    from humano import rot
    G = G.copy()
    for k in range(len(G)):
        R = rot(lado[k], float(np.arcsin(d)))
        for c in (13, 16):
            o = G[k, c, :3, 3].copy()
            for i in (c, c + 1, c + 2):
                G[k, i, :3, 3] = R @ (G[k, i, :3, 3] - o) + o
                if i < c + 2:  # o pé continua como estava em relação ao chão
                    G[k, i, :3, :3] = R @ G[k, i, :3, :3]
    return G


def cabeca_reta(G0, G):
    """Tira a inclinação média da cabeça em relação ao peito (marcador da touca fora do lugar em alguns atores); os movimentos ficam."""
    D = lambda i: G[:, i, :3, :3] @ G0[i, :3, :3].T
    M = (np.transpose(D(2), (0, 2, 1)) @ D(4)).mean(0)
    u, _, v = np.linalg.svd(M)  # rotação mais próxima da média
    m = u @ np.diag([1, 1, np.linalg.det(u @ v)]) @ v
    G = G.copy()
    for i in (3, 4):
        G[:, i, :3, :3] = D(i) @ m.T @ G0[i, :3, :3]
    return G


def de_frente(G0, G):
    """Gira tudo em volta do eixo vertical para a pessoa andar (ou, parada, olhar) para +z."""
    vai = (G[-1, 0, :3, 3] - G[0, 0, :3, 3])[[0, 2]]
    alt = G0[4, 1, 3] - min(G0[15, 1, 3], G0[18, 1, 3])
    if np.linalg.norm(vai) < 0.35 * alt:  # parada: a frente é a média da direção do quadril
        lado = (G[:, 13, :3, 3] - G[:, 16, :3, 3]).mean(0)
        vai = np.array([-lado[2], lado[0]])
    a = -np.arctan2(vai[0], vai[1])
    R = np.eye(4)
    R[:3, :3] = [[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]]
    return R @ G


def prepara(arquivo, trecho=None, faixa=None):
    """Lê, acha o ciclo e põe de frente: (segundos, repouso, pose) pronto para retarget_animations.converte_lidos."""
    dur, G0, G = le(arquivo, trecho=trecho)
    if faixa:
        i, j = ciclo(G, *faixa)
        G, dur = G[i:j + 1], (j - i) / 30
        F = G[:, :, :3, 3] - G[:, :1, :3, 3]
        salto = float(np.linalg.norm(F[0] - F[-1], axis=1).max() / np.linalg.norm(G0[13, :3, 3] - G0[15, :3, 3]))
        print(f'ciclo: quadros {i} a {j} do trecho; diferença entre o fim e o começo: {salto:.0%} da perna'
              + (' (AVISO: não repete bem; tente outro --trecho, outra faixa de --ciclo ou outro arquivo)' if salto > 0.2 else ''))
    G = de_frente(G0, G)
    if os.path.splitext(arquivo)[1].lower() == '.bvh':  # correções de captura; animação feita à mão entra como está
        G = cabeca_reta(G0, apruma(G0, G))
    return dur, G0, G


def main(a):
    import argparse
    p = argparse.ArgumentParser(prog='importar_animacao.py', description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('clipe')
    p.add_argument('arquivo')
    p.add_argument('--trecho', nargs=2, type=float)
    p.add_argument('--ciclo', nargs=2, type=float)
    p.add_argument('--genero', choices=('h', 'm', 'hm'), default='hm')
    p.add_argument('--saida')
    p.add_argument('--publicar', action='store_true')
    o = p.parse_args(a)
    import retarget_animations as R
    lido = prepara(o.arquivo, o.trecho, o.ciclo)
    print(f'{o.clipe}: {os.path.basename(o.arquivo)}, {lido[0]:.2f} s, {len(lido[2])} quadros')
    R.converte_lidos({g: {o.clipe: lido} for g in o.genero}, pasta=o.saida, publicar=o.publicar, origem='animação importada de ' + os.path.basename(o.arquivo))
    return 0


if __name__ == '__main__':
    C.rodar(main)
