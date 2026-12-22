"""Lê os FBX baixados do Mixamo e os converte para o esqueleto de 19 ossos do jogo.

    import_mixamo.py                          converte todas as animações de mixamo/animacoes/*.fbx e as põe no jogo
    import_mixamo.py --lista                  mostra o que baixar e o que já está na pasta
    import_mixamo.py --personagem X.fbx nome h|m [altura]   corpo do Mixamo como pessoa da rua

O Mixamo pede conta da Adobe e a licença não permite publicar os arquivos dele soltos: por isso os FBX (mixamo/) e o resultado
(anim_*.local.glb, personagens .local.glb) ficam fora do Git. Sem eles, o jogo usa os clipes próprios (tools/blender/clipes.py).
Lista e passo a passo: docs/mixamo.md
"""
import os
import re

import numpy as np

import _comum as C

PASTA = os.path.join(C.RAIZ, 'mixamo')
# clipe do jogo -> (arquivo esperado, o que procurar no Mixamo, opções do download)
CLIPES = {'parado': ('idle', 'Idle', ''), 'andar': ('walking', 'Walking', 'In Place'), 'correr': ('running', 'Running', 'In Place'), 'fugir': ('sprinting', 'Sprint', 'In Place'),
          'pular': ('jumping', 'Jump', 'In Place'), 'cair': ('falling', 'Falling Idle', ''), 'pousar': ('landing', 'Landing', ''), 'virar': ('turning', 'Left Turn', 'In Place'),
          'sentar': ('sitting', 'Sitting Idle', ''), 'conversar': ('talking', 'Talking', ''), 'olhar': ('looking', 'Looking Around', ''), 'telefone': ('texting', 'Texting', ''),
          'ligacao': ('phone', 'Talking On Phone', ''), 'espera': ('waiting', 'Waiting Idle', ''), 'reagir': ('reacting', 'Reacting', ''), 'acenar': ('waving', 'Waving', ''),
          'apontar': ('pointing', 'Pointing', ''), 'torcer': ('cheering', 'Cheering', ''), 'comemorar': ('victory', 'Victory', ''), 'empurrar': ('pushing', 'Pushing', 'In Place')}
# dirigir, pilotar, entrar e deitar não entram: são sincronizados com o volante, a porta e a queda do jogo
_MAPA = [('Hips', 'Quadril'), ('Spine2|Spine3', 'Peito'), ('Spine1', 'Peito'), ('Spine', 'Coluna'), ('Neck', 'Pescoco'), ('Head', 'Cabeca'), ('LeftShoulder', 'Ombro_E'),
         ('LeftArm', 'Braco_E'), ('LeftForeArm', 'Antebraco_E'), ('LeftHand', 'Mao_E'), ('RightShoulder', 'Ombro_D'), ('RightArm', 'Braco_D'), ('RightForeArm', 'Antebraco_D'),
         ('RightHand', 'Mao_D'), ('LeftUpLeg', 'Coxa_E'), ('LeftLeg', 'Canela_E'), ('LeftFoot|LeftToe', 'Pe_E'), ('RightUpLeg', 'Coxa_D'), ('RightLeg', 'Canela_D'), ('RightFoot|RightToe', 'Pe_D')]
# osso do Mixamo que dá a posição e a rotação de cada osso do jogo
_PRINCIPAL = ['Hips', 'Spine', 'Spine2', 'Neck', 'Head', 'LeftShoulder', 'LeftArm', 'LeftForeArm', 'LeftHand', 'RightShoulder', 'RightArm', 'RightForeArm', 'RightHand',
              'LeftUpLeg', 'LeftLeg', 'LeftFoot', 'RightUpLeg', 'RightLeg', 'RightFoot']
B = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]], float)  # Blender (z = cima, -y = frente) -> jogo (y = cima, z = frente)


def curto(nome):
    return re.sub(r'^mixamorig\d*[:_]?', '', nome)


def familia(nome):
    """Osso do Mixamo -> osso do jogo (dedos vão para a mão, o resto para o osso acima)."""
    n = curto(nome)
    for p, osso in _MAPA:
        if re.fullmatch(p + ('.*' if 'Toe' in p or 'Hand' in p or p == 'Head' else ''), n):
            return osso
    return None


def abre(fbx):
    """Importa o FBX numa cena vazia e devolve o esqueleto."""
    import bpy
    C.limpa()
    C.precisa(fbx, 'Veja docs/mixamo.md.')
    bpy.ops.wm.fbx_import(filepath=os.path.abspath(fbx), ignore_leaf_bones=False)
    arm = [o for o in bpy.data.objects if o.type == 'ARMATURE']
    if not arm:
        raise SystemExit(f'ERRO: {fbx}: sem esqueleto (baixe em FBX Binary, With Skin)')
    nomes = {curto(b.name): b.name for b in arm[0].data.bones}
    falta = [p for p in _PRINCIPAL if p not in nomes]
    if falta:
        raise SystemExit(f'ERRO: {fbx}: não é esqueleto do Mixamo; faltam {falta}')
    return arm[0], [nomes[p] for p in _PRINCIPAL]


def le_animacao(fbx, fps=30):
    """(segundos, repouso (19,4,4), pose (q,19,4,4)) em metros e nos eixos do jogo."""
    import bpy
    arm, ossos = abre(fbx)
    M = np.eye(4)
    M[:3, :3] = B
    base = np.array(arm.matrix_world)
    if arm.animation_data is None or arm.animation_data.action is None:
        raise SystemExit(f'ERRO: {fbx}: sem animação')
    Mi = np.linalg.inv(M)
    conv = lambda X: M @ X @ Mi
    G0 = np.array([conv(base @ np.array(arm.data.bones[n].matrix_local)) for n in ossos])
    cena = bpy.context.scene
    ini, fim = (float(x) for x in arm.animation_data.action.frame_range)
    dur = (fim - ini) / (cena.render.fps / cena.render.fps_base)
    q = max(2, int(round(dur * fps)) + 1)
    poses = []
    for k in range(q):
        f = ini + (fim - ini) * k / (q - 1)
        cena.frame_set(int(f), subframe=f - int(f))
        base = np.array(arm.matrix_world)
        poses.append([conv(base @ np.array(arm.pose.bones[n].matrix)) for n in ossos])
    G = np.array(poses)
    for X in (G0, G.reshape(-1, 4, 4)):  # tira a escala (FBX em centímetros)
        X[:, :3, :3] /= np.linalg.norm(X[:, :3, :3], axis=1, keepdims=True)
    for a, b in ((6, 7), (10, 11)):  # FBX sem pele pode trazer a 1ª pose como repouso: o retarget sairia torto
        d = G0[b, :3, 3] - G0[a, :3, 3]
        if abs(d[1]) > 0.5 * np.linalg.norm(d):
            raise SystemExit(f'ERRO: {fbx}: o repouso não é a pose em T. Baixe de novo com a opção "With Skin".')
    return dur, G0, G


def esperados():
    d = os.path.join(PASTA, 'animacoes')
    achados = {f.lower()[:-4]: os.path.join(d, f) for f in os.listdir(d) if f.lower().endswith('.fbx')} if os.path.isdir(d) else {}
    return {c: achados.get(a) for c, (a, _, _) in CLIPES.items()}


def lista():
    e = esperados()
    print('clipe do jogo  arquivo em mixamo/animacoes  procurar no Mixamo      opção       situação')
    for c, (a, busca, op) in CLIPES.items():
        print(f'{c:14s} {a + ".fbx":28s} {busca:22s} {op:11s} {"ok" if e[c] else "falta (o jogo usa o clipe próprio)"}')
    return e


def main(a):
    os.makedirs(os.path.join(PASTA, 'animacoes'), exist_ok=True)
    if '--lista' in a:
        lista()
        return 0
    if '--personagem' in a:
        i = a.index('--personagem')
        if len(a) < i + 4:
            raise SystemExit(__doc__)
        import retarget_animations as R
        return R.personagem(a[i + 1], a[i + 2], a[i + 3], float(a[i + 4]) if len(a) > i + 4 else 1.0)
    e = {c: f for c, f in lista().items() if f}
    if not e:
        print('Nada a converter: ponha os FBX em mixamo/animacoes (docs/mixamo.md).')
        return 0
    import retarget_animations as R
    return R.converte(e)


if __name__ == '__main__':
    C.rodar(main)
