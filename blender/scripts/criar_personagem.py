"""Cria e modifica as pessoas do jogo por comando: corpo do MakeHuman (MPFB2), roupa, cabelo e textura, já com esqueleto e animações.

    criar_personagem.py novo NOME h|m [--semente 7] [campo=valor ...]        inventa uma pessoa (a semente decide) e aplica os campos dados
    criar_personagem.py modificar NOME campo=valor [campo=valor ...]         muda alguém que já existe; os outros campos ficam
    criar_personagem.py multidao QUANTOS [--semente 7]                       várias pessoas novas para andar na rua
    criar_personagem.py refazer NOME [NOME ...]                              gera de novo a partir da ficha
    criar_personagem.py mostrar NOME                                         mostra a ficha completa
    criar_personagem.py editar NOME                                          grava blender/characters/NOME.blend: corpo do MPFB2 com rig do Rigify

Campos (docs/personagens.md): altura=1.03 pele=#9a6543 corpo.idade=0.4 corpo.peso=0.7 corpo.musculo=0.5 cabelo.estilo=curto cabelo.cor=#1b1614
barba=1 oculos=sim camisa.tipo=polo camisa.cor=#c0392b calca.tipo=jeans saia=nada ... ; "nada" apaga o campo.
Opções: --saida PASTA (não mexe no jogo).
A ficha fica em blender/characters/NOME.json e o modelo em public/models/pessoas/NOME.glb. Quem se chama multidao_* anda na rua; outros nomes
servem para personagens da história.
"""
import json
import os
import random
import re

import _comum as C

ESCOLHAS = {'cabelo.estilo': ('raspado', 'curto', 'topete', 'medio', 'longo', 'coque', 'rabo', 'black', 'crespo', 'careca'),
            'camisa.tipo': ('camiseta', 'regata', 'polo', 'social', 'uniforme', 'jaqueta', 'moletom', 'blazer', 'aberta'), 'calca.tipo': ('jeans', 'social', 'treino', 'legging'),
            'camisa.estampa': ('listra', 'xadrez', 'flor', 'faixa', 'logo', 'mangas'), 'saia.estampa': ('flor',), 'chapeu.tipo': ('bone', 'palha')}
FAIXAS = {'altura': (0.85, 1.12), 'corpo.idade': (0, 1), 'corpo.peso': (0, 1), 'corpo.musculo': (0, 1), 'barba': (0, 1), 'camisa.manga': (0.1, 1.96), 'camisa.folga': (0.004, 0.03),
          'calca.folga': (0.004, 0.03), 'calca.compr': (0.2, 1), 'saia.compr': (-0.9, -0.1), 'saia.abre': (0, 0.12), 'cabelo.compr': (0.05, 0.4), 'cabelo.volume': (0, 0.03),
          'cabelo.entradas': (0, 2), 'cabelo.grisalho': (0, 1)}


def ficha_de(nome):
    return os.path.join(C.BLEND, 'characters', nome + '.json')


def valor(texto):
    t = texto.strip()
    if t.lower() in ('nada', 'none', 'null'):
        return None
    if t.lower() in ('sim', 'true'):
        return True
    if t.lower() in ('nao', 'não', 'false'):
        return False
    try:
        return float(t)
    except ValueError:
        return t


def campos(pares):
    """['camisa.cor=#fff000', ...] -> dicionário aninhado, já conferido."""
    r = {}
    for p in pares:
        if '=' not in p:
            raise SystemExit(f'ERRO: "{p}": use campo=valor')
        k, v = p.split('=', 1)
        v = valor(v)
        no = r
        *pais, fim = k.split('.')
        for x in pais:
            no = no.setdefault(x, {})
        no[fim] = v
    return r


def confere(q, conhecidos):
    """Recusa campo, cor, estilo ou número que o gerador não entende (senão o erro só apareceria no meio da geração)."""
    erros = []

    def anda(d, pre):
        for k, v in d.items():
            n = pre + k
            if isinstance(v, dict):
                if n not in ('corpo.raca', 'corpo.rosto'):
                    anda(v, n + '.')
                continue
            if n not in conhecidos:
                erros.append(f'campo desconhecido "{n}"')
            elif n in ESCOLHAS and v not in ESCOLHAS[n]:
                erros.append(f'{n}={v}: use {", ".join(ESCOLHAS[n])}')
            elif n in FAIXAS and not (isinstance(v, (int, float)) and FAIXAS[n][0] <= v <= FAIXAS[n][1]):
                erros.append(f'{n}={v}: use de {FAIXAS[n][0]} a {FAIXAS[n][1]}')
            elif re.search(r'(^|\.)(cor\d?|pele|batom|sobrancelha|barbaCor|baixo|sola|logo|gravata|avental|fita)$', n) and v is not True and not re.fullmatch(r'#[0-9a-fA-F]{6}', str(v)):
                erros.append(f'{n}={v}: a cor é #rrggbb')
    anda(q, '')
    for k in ('pele', 'corpo', 'cabelo', 'camisa', 'sapato'):
        if k not in q:
            erros.append(f'falta "{k}"')
    if 'calca' not in q and 'saia' not in q:
        erros.append('falta "calca" ou "saia"')
    if erros:
        raise SystemExit('ERRO: ' + '; '.join(erros))


def _folhas(d, pre=''):
    for k, v in d.items():
        if isinstance(v, dict) and pre + k not in ('corpo.raca', 'corpo.rosto'):
            yield from _folhas(v, pre + k + '.')
        else:
            yield pre + k


def conhecidos():
    from catalogo import PESSOAS
    return {n for q in PESSOAS.values() for n in _folhas(q)} | set(ESCOLHAS) | set(FAIXAS)


def inventa(mulher, semente):
    """Ficha completa sorteada, com combinações que existem na rua (idade puxa cabelo grisalho, social não vai com chinelo...)."""
    import catalogo as K
    r = random.Random(f'{semente}-{mulher}')
    e = r.choice
    pele, raca = e([(K.CLARA, K.BR), (K.CLARA, K.MIX2), (K.MEDIA, K.MIX2), (K.MEDIA, K.MIX), (K.MORENA, K.MIX), (K.PARDA, K.MIX), (K.PARDA, K.MIX), (K.ESCURA, K.AF), (K.NEGRA, K.AF), ('#dcae88', K.AS)])
    afro = raca is K.AF
    idade = round(max(0.0, r.gauss(0.28, 0.27)), 2)
    idade = min(idade, 0.95)
    velho = idade > 0.6
    corpo = dict(idade=idade, musculo=round(r.uniform(0.35, 0.7) - 0.15 * velho, 2), peso=round(min(0.9, max(0.2, r.gauss(0.5, 0.15) + 0.1 * velho)), 2), raca=dict(raca), rosto={})
    fios = e([K.BRANCO, K.CINZA]) if velho and r.random() < 0.75 else K.PRETO if afro or r.random() < 0.45 else e([K.CAST, K.CAST, K.CASTC, K.LOIRO, K.RUIVO] if pele in (K.CLARA, K.MEDIA) else [K.PRETO, K.CAST])
    q = dict(mulher=mulher, altura=round(r.uniform(0.95, 1.05), 3), pele=pele, corpo=corpo)
    if mulher:
        estilo = e(['black', 'crespo', 'coque', 'longo'] if afro else ['longo', 'longo', 'medio', 'coque', 'rabo'])
        cab = dict(estilo=estilo, cor=fios)
        if estilo in ('longo', 'rabo'):
            cab['compr'] = round(r.uniform(0.18, 0.28), 2)
        if estilo == 'medio':
            cab.update(compr=0.13, volume=0.01)
        q['batom'] = e(['#a8505a', '#b4565a', '#8c3040', '#a85a58'])
    else:
        cab = dict(estilo=e(['raspado', 'crespo', 'black', 'raspado'] if afro else ['curto', 'curto', 'topete', 'raspado'] + (['careca'] if idade > 0.4 else [])), cor=fios)
        if cab['estilo'] == 'curto' and idade > 0.5:
            cab['entradas'] = round(r.uniform(0.5, 1.8), 1)
        if r.random() < 0.55:
            q['barba'] = e([0.5, 1.0])
            if velho:
                q['barbaCor'] = '#8f8b84'
    if fios in (K.BRANCO, K.CINZA):
        q['sobrancelha'] = K.CINZA
    q['cabelo'] = cab
    if r.random() < (0.5 if velho else 0.2):
        q['oculos'] = True
    vivas = ['#3b6ea5', '#c0392b', '#1f8a84', '#5b2a72', '#e0a020', '#2f6b3c', '#b5548a', '#d06a30', '#20344f']
    calmas = ['#e6e3da', '#a9bfd6', '#5c6068', '#2f3b46', '#d8d0c0', '#1d1e22', '#7d8a72']
    cor, cor2 = e(vivas + calmas), e(calmas)
    tipo = e(['camiseta', 'camiseta', 'regata', 'social', 'jaqueta'] if mulher else ['camiseta', 'camiseta', 'camiseta', 'polo', 'social', 'moletom', 'aberta', 'jaqueta', 'uniforme'])
    manga = {'camiseta': 0.62, 'regata': 0.13, 'polo': 0.66, 'social': e([0.75, 1.9]), 'jaqueta': 1.93, 'moletom': 1.93, 'aberta': 1.35, 'uniforme': 0.72}[tipo]
    cam = dict(tipo=tipo, cor=cor, cor2=cor2, manga=manga, folga={'regata': 0.009, 'moletom': 0.021, 'jaqueta': 0.018, 'camiseta': 0.012}.get(tipo, 0.016))
    if tipo in ('moletom', 'aberta'):
        cam['barra'] = -0.08
    if tipo == 'aberta':
        cam['baixo'] = '#eceae4'
    if tipo == 'regata':
        cam['decote'] = 0.9
    if tipo in ('camiseta', 'polo', 'social') and r.random() < 0.5:
        cam['estampa'] = e({'camiseta': ['listra', 'logo'], 'polo': ['faixa'], 'social': ['xadrez'] + (['flor'] if mulher else [])}[tipo])
        if cam['estampa'] == 'flor':
            cam['cor3'] = e(vivas)
    q['camisa'] = cam
    social = tipo in ('social', 'uniforme')
    if mulher and r.random() < 0.35:
        q['saia'] = dict(cor=e(vivas + calmas), compr=round(r.uniform(-0.52, -0.38), 2), abre=round(r.uniform(0.01, 0.055), 3))
    else:
        t = 'social' if social and r.random() < 0.7 else e(['jeans', 'jeans', 'jeans', 'legging' if mulher else 'treino'])
        q['calca'] = dict(tipo=t, cor=e({'jeans': ['#2f456b', '#35507c', '#27324a', '#5a7aa8', '#3b3f4a'], 'social': ['#3f4a5c', '#6b6250', '#3a4048', '#2a2c3a'], 'treino': ['#24262c', '#20344f'],
                                         'legging': ['#1c1d22', '#3a2a4a']}[t]), folga=0.007 if mulher else round(r.uniform(0.010, 0.016), 3))
        if t == 'treino':
            q['calca']['cor2'] = '#e8e8e8'
    q['sapato'] = K.SAPATO(e(['#2a1c14', '#4a3626', '#1c1c22'])) if social or 'saia' in q and r.random() < 0.6 else K.TENIS(e(['#e8e8e6', '#1c1c20', '#c8c8c4', '#3a3a44']), e(['#2b3a55', '#e04030', '#40c0b0', '#202020']))
    if not mulher and r.random() < 0.15:
        q['chapeu'] = dict(tipo='bone', cor=e(vivas), logo='#e8e8e8')
    return q


def salva(nome, ficha):
    os.makedirs(os.path.dirname(ficha_de(nome)), exist_ok=True)
    with open(ficha_de(nome), 'w', encoding='utf-8') as f:
        json.dump(ficha, f, ensure_ascii=False, indent=1)
        f.write('\n')


def gera(nome, q, saida=None):
    import pessoas
    pasta = saida or C.PESSOAS
    os.makedirs(pasta, exist_ok=True)
    pessoas.gera(nome, q, pasta)
    if not saida:
        C.registra_pessoa(nome, 'm' if q.get('mulher') else 'h', q.get('altura', 1.0), publicar=True)


def editar(nome, q, saida=None):
    """O mesmo corpo, montado pelo próprio MPFB2 (com todas as formas editáveis no painel dele) e com o rig do Rigify, num .blend."""
    import bpy

    import _extensoes
    C.limpa()
    S = _extensoes.mpfb()
    c = q['corpo']
    m = S.TargetService.get_default_macro_info_dict()
    # no MPFB2 a idade vai de bebê (0) a idoso (1), com 0,5 = 25 anos; no jogo, 0 = 25 anos e 1 = idoso
    m.update(gender=0.0 if q.get('mulher') else 1.0, age=0.5 + c.get('idade', 0) / 2, muscle=c.get('musculo', 0.5), weight=c.get('peso', 0.5))
    m['race'] = {r: float(c.get('raca', {'caucasian': 1.0}).get(r, 0)) for r in ('asian', 'caucasian', 'african')}
    corpo = S.HumanService.create_human(macro_detail_dict=m)
    corpo.name = nome
    for alvo, k in c.get('rosto', {}).items():
        for lado in (('l-', 'r-') if '*' in alvo else ('',)):
            arq = os.path.join(_extensoes.MPFB, 'data', 'targets', alvo.replace('*', lado) + '.target.gz')
            S.TargetService.load_target(corpo, C.precisa(arq), weight=k)
    meta = S.HumanService.add_builtin_rig(corpo, 'rigify.human')
    rig = S.RigService.generate_rigify_rig(meta, name=nome)
    if rig is None:
        raise SystemExit('ERRO: o Rigify recusou o esqueleto do MPFB2')
    bpy.context.scene.render.fps = 30
    bpy.context.preferences.filepaths.save_version = 0
    destino = os.path.join(saida or os.path.join(C.BLEND, 'characters'), nome + '.blend')
    bpy.ops.wm.save_as_mainfile(filepath=destino, compress=True)
    print(f'{os.path.relpath(destino, C.RAIZ)}: {len(corpo.data.vertices)} vértices, {len(corpo.data.shape_keys.key_blocks)} formas, rig com {len(rig.data.bones)} ossos')


def main(a):
    import argparse
    p = argparse.ArgumentParser(prog='criar_personagem.py', description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('acao', choices=('novo', 'modificar', 'multidao', 'refazer', 'mostrar', 'editar'))
    p.add_argument('resto', nargs='*')
    p.add_argument('--semente', type=int, default=1)
    p.add_argument('--saida')
    o = p.parse_args(a)
    import catalogo as K
    r = o.resto
    if not r:
        raise SystemExit('ERRO: falta o nome (veja --help)')
    if o.acao != 'multidao' and not re.fullmatch(r'[a-z][a-z0-9_]{1,20}', r[0]):
        raise SystemExit('ERRO: o nome usa só letras minúsculas sem acento, números e _, até 21 letras')
    if o.acao == 'novo':
        if len(r) < 2 or r[1] not in ('h', 'm'):
            raise SystemExit('ERRO: use: novo NOME h|m [campo=valor ...]')
        if r[0] in K.PESSOAS or r[0] == 'andre':
            raise SystemExit(f'ERRO: {r[0]} já existe; use "modificar"')
        q = K.junta(inventa(r[1] == 'm', o.semente), campos(r[2:]))
        confere(q, conhecidos())
        gera(r[0], q, o.saida)
        if not o.saida:  # a ficha só fica se o modelo saiu
            salva(r[0], q)
        return 0
    if o.acao == 'multidao':
        n = max([int(m[1]) for k in K.PESSOAS if (m := re.fullmatch(r'multidao_(\d+)', k))] + [30])
        for i in range(int(r[0])):
            nome, q = f'multidao_{n + 1 + i:02d}', inventa((o.semente + i) % 2 == 0, f'{o.semente}.{i}')
            confere(q, conhecidos())
            gera(nome, q, o.saida)
            if not o.saida:
                salva(nome, q)
        return 0
    faltam = [n for n in (r if o.acao == 'refazer' else r[:1]) if n not in K.PESSOAS]
    if faltam:
        raise SystemExit(f'ERRO: não conheço {faltam}; há {", ".join(K.PESSOAS)}')
    if o.acao == 'mostrar':
        print(json.dumps(K.PESSOAS[r[0]], ensure_ascii=False, indent=1))
    elif o.acao == 'refazer':
        for n in r:
            gera(n, K.PESSOAS[n], o.saida)
    elif o.acao == 'editar':
        editar(r[0], K.PESSOAS[r[0]], o.saida)
    else:
        muda = campos(r[1:])
        if not muda:
            raise SystemExit('ERRO: diga o que mudar: campo=valor')
        ficha = json.load(open(ficha_de(r[0]), encoding='utf-8')) if os.path.exists(ficha_de(r[0])) else {}
        q = K.junta(K.PESSOAS[r[0]], muda)
        confere(q, conhecidos())
        gera(r[0], q, o.saida)
        if not o.saida:
            for k, v in muda.items():  # guarda também os "nada", que apagam o campo do original
                ficha[k] = {**ficha[k], **v} if isinstance(v, dict) and isinstance(ficha.get(k), dict) else v
            salva(r[0], ficha)
    return 0


if __name__ == '__main__':
    C.rodar(main)
