"""Lê os FBX baixados do Mixamo e os converte para o esqueleto de 19 ossos do jogo.

    import_mixamo.py                          converte todas as animações de mixamo/animacoes/*.fbx e as põe no jogo
    import_mixamo.py --lista                  mostra o que baixar e o que já está na pasta
    import_mixamo.py --personagem X.fbx nome h|m [altura]   corpo do Mixamo como pessoa da rua

O Mixamo pede conta da Adobe e a licença não permite publicar os arquivos dele soltos: por isso os FBX (mixamo/) e o resultado
(anim_*.local.glb, personagens .local.glb) ficam fora do Git. Sem eles, o jogo usa os clipes próprios (tools/blender/clipes.py).
Lista e passo a passo: docs/mixamo.md
"""
import os

import _comum as C

PASTA = os.path.join(C.RAIZ, 'mixamo')
# clipe do jogo -> (arquivo esperado, o que procurar no Mixamo, opções do download)
CLIPES = {'parado': ('idle', 'Idle', ''), 'andar': ('walking', 'Walking', 'In Place'), 'correr': ('running', 'Running', 'In Place'), 'fugir': ('sprinting', 'Sprint', 'In Place'),
          'pular': ('jumping', 'Jump', 'In Place'), 'cair': ('falling', 'Falling Idle', ''), 'pousar': ('landing', 'Landing', ''), 'virar': ('turning', 'Left Turn', 'In Place'),
          'sentar': ('sitting', 'Sitting Idle', ''), 'conversar': ('talking', 'Talking', ''), 'olhar': ('looking', 'Looking Around', ''), 'telefone': ('texting', 'Texting', ''),
          'ligacao': ('phone', 'Talking On Phone', ''), 'espera': ('waiting', 'Waiting Idle', ''), 'reagir': ('reacting', 'Reacting', ''), 'acenar': ('waving', 'Waving', ''),
          'apontar': ('pointing', 'Pointing', ''), 'torcer': ('cheering', 'Cheering', ''), 'comemorar': ('victory', 'Victory', ''), 'empurrar': ('pushing', 'Pushing', 'In Place')}
# dirigir, pilotar, entrar e deitar não entram: são sincronizados com o volante, a porta e a queda do jogo


def le_animacao(fbx, fps=30):
    """(segundos, repouso (19,4,4), pose (q,19,4,4)) em metros e nos eixos do jogo."""
    import importar_animacao as I
    return I.le(fbx, fps)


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
