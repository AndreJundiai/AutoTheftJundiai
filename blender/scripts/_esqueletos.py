"""Esqueletos conhecidos e a tradução de cada um para os 19 ossos do jogo (humano.OSSOS). Só dados e nomes: quem lê o arquivo é
importar_animacao.py; quem converte é retarget_animations.py.

Cada família diz, na ordem de humano.OSSOS, qual osso dela dá a posição e a rotação de cada osso do jogo.
"""
import re

import numpy as np

B = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]], float)  # Blender (z = cima, -y = frente) -> jogo (y = cima, z = frente)


def _lados(meio, e, d):
    """Tronco (5 ossos) + braço e perna, repetidos para a esquerda e a direita."""
    braco, perna = meio[5:9], meio[9:12]
    return meio[:5] + [e(n) for n in braco] + [d(n) for n in braco] + [e(n) for n in perna] + [d(n) for n in perna]


_mx = lambda lado: (lambda n: lado + n)
_suf = lambda s: (lambda n: n + s)
_MEMBROS = ['Shoulder', 'Arm', 'ForeArm', 'Hand', 'UpLeg', 'Leg', 'Foot']
_UE = ['clavicle', 'upperarm', 'lowerarm', 'hand', 'thigh', 'calf', 'foot']
_RIG = ['DEF-shoulder', 'DEF-upper_arm', 'DEF-forearm', 'DEF-hand', 'DEF-thigh', 'DEF-shin', 'DEF-foot']
_META = [n[4:] for n in _RIG]
FAMILIAS = {
    'mixamo': _lados(['Hips', 'Spine', 'Spine2', 'Neck', 'Head'] + _MEMBROS, _mx('Left'), _mx('Right')),
    # captura da CMU em BVH: Neck fica no meio das costas; o pescoço de verdade é Neck1
    'cmu': _lados(['Hips', 'Spine', 'Spine1', 'Neck1', 'Head'] + _MEMBROS, _mx('Left'), _mx('Right')),
    # MPFB2 "game_engine" (os mesmos nomes do manequim da Unreal)
    'game_engine': _lados(['pelvis', 'spine_01', 'spine_02', 'neck_01', 'head'] + _UE, _suf('_l'), _suf('_r')),
    # Rigify gerado (ossos DEF-) e o metarig dele; no Rigify a coluna vai de spine (quadril) a spine.006 (cabeça)
    'rigify': _lados(['DEF-spine', 'DEF-spine.001', 'DEF-spine.002', 'DEF-spine.004', 'DEF-spine.006'] + _RIG, _suf('.L'), _suf('.R')),
    'metarig': _lados(['spine', 'spine.001', 'spine.002', 'spine.004', 'spine.006'] + _META, _suf('.L'), _suf('.R')),
}

def curto(nome):
    return re.sub(r'^mixamorig\d*[:_]?', '', nome)


def identifica(nomes):
    """Nomes dos ossos de um arquivo -> (família, [nome real de cada um dos 19 ossos]); família None se não reconhecer."""
    import humano as H
    por = {curto(n): n for n in nomes}
    # a primeira família completa vence; "mixamo" vem antes de "cmu", que não tem Spine2
    for fam, lista in {'jogo': H.OSSOS, **FAMILIAS}.items():
        if all(n in por for n in lista):
            return fam, [por[n] for n in lista]
    return None, sorted(FAMILIAS, key=lambda f: sum(n not in por for n in FAMILIAS[f]))[:1]


def osso_do_jogo(nome, pai_de, reais):
    """Índice do osso do jogo que recebe os pesos de `nome`: ele mesmo ou o parente conhecido mais próximo (dedo -> mão, rosto -> cabeça)."""
    idx = {n: i for i, n in enumerate(reais)}
    while nome is not None and nome not in idx:
        nome = pai_de(nome)
    return idx.get(nome, 0)
