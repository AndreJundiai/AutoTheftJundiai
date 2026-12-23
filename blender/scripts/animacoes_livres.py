"""Animações de pessoas de verdade no jogo, sem conta e sem Mixamo: captura de movimento da Universidade Carnegie Mellon (CMU), de uso livre.

    animacoes_livres.py [--lista] [--so andar,correr] [--saida PASTA] [--publicar]

A escolha (qual arquivo vira qual clipe, para homem e para mulher) está em blender/animacoes_livres.json: para trocar um jeito de andar, mude lá.
Baixa só o necessário para mocap/ (fora do Git), confere o SHA-256 e converte com importar_animacao.py. --publicar grava anim_h.glb e
anim_m.glb, os do repositório; sem ele, saem os .local, que valem só neste computador.
"""
import hashlib
import json
import os
import urllib.request

import _comum as C

PASTA = os.path.join(C.RAIZ, 'mocap')
LISTA = os.path.join(C.BLEND, 'animacoes_livres.json')


def baixa(nome, base, sha):
    """Traz mocap/NOME.bvh, se ainda não estiver lá, e confere o conteúdo."""
    os.makedirs(PASTA, exist_ok=True)
    cam = os.path.join(PASTA, nome + '.bvh')
    if not os.path.exists(cam):
        with urllib.request.urlopen(f'{base}/{int(nome.split("_")[0]):03d}/{nome}.bvh', timeout=120) as r:
            dados = r.read()
        with open(cam + '.parte', 'wb') as f:
            f.write(dados)
        os.replace(cam + '.parte', cam)
    achado = hashlib.sha256(open(cam, 'rb').read()).hexdigest()
    if achado != sha:
        raise SystemExit(f'ERRO: mocap/{nome}.bvh não confere (SHA-256 {achado}). Apague o arquivo e tente de novo.')
    return cam


def main(a):
    import argparse
    p = argparse.ArgumentParser(prog='animacoes_livres.py', description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--lista', action='store_true')
    p.add_argument('--so')
    p.add_argument('--saida')
    p.add_argument('--publicar', action='store_true')
    o = p.parse_args(a)
    d = json.load(open(LISTA, encoding='utf-8'))
    so = set(o.so.split(',')) if o.so else None
    if so and so - set(d['h']) - set(d['m']):
        raise SystemExit(f'ERRO: sem captura escolhida para {sorted(so - set(d["h"]) - set(d["m"]))}; há {sorted(d["h"])}')
    if o.lista:
        for g in 'hm':
            for c, x in d[g].items():
                print(f'{g} {c:10s} {x["arquivo"]:8s} {x["descricao"]}')
        return 0
    import importar_animacao as I
    import retarget_animations as R
    lidos = {}
    for g in 'hm':
        lidos[g] = {}
        for c, x in d[g].items():
            if so is None or c in so:
                lidos[g][c] = I.prepara(baixa(x['arquivo'], d['base'], d['sha256'][x['arquivo']]), x.get('trecho'), x.get('ciclo'))
                print(f'{g} {c}: {x["arquivo"]}, {lidos[g][c][0]:.2f} s')
    R.converte_lidos(lidos, pasta=o.saida, publicar=o.publicar, origem='clipes base Scitizia (CC0); ' + ', '.join(sorted({c for g in 'hm' for c in lidos[g]})) + ': mocap.cs.cmu.edu (NSF EIA-0196217)')
    return 0


if __name__ == '__main__':
    C.rodar(main)
