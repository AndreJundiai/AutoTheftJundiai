#!/usr/bin/env python3
"""
FILMES DO CINEMA: transforma um roteiro (tools/cinema/<filme>.txt) em cpp/data/cinema/<filme>.json (o que o jogo encena) e .bin (as vozes).
As falas são sintéticas (Kokoro-82M, Apache 2.0), como as da rua: ninguém real é imitado. Falas que não mudaram são reaproveitadas.

  v/bin/python tools/cinema/montar.py <pasta-dos-modelos-de-voz> vizinhadores [outro ...]

ROTEIRO, uma ação por linha:
  titulo|genero|duracao|creditos|narrador <valor>        quem <id> | <nome> | <modelo> | <voz f/m/s> <tom> [| <adereço:#cor> ...]
  cena <nome> | <segundos (só um palpite)> | <cenário> | <cor da luz> | <música>
  poe <id> x z yaw [clipe] [y]     vai <id> x z [correr|sentar: montado] [y]     faz <id> clipe     vira <id> yaw     some <id>
  <id>: fala                   narra fala                 letreiro A|B       som <nome>        treme <força>   riso   espera <s>
  cam x y z ax ay az [> x y z ax ay az : segundos]        (sem `cam`, o filme enquadra sozinho quem fala)
A duração de cada fala vem da gravação; o que sobra de `duracao` vira respiro entre as falas, então a soma das cenas é sempre a do filme.
"""
import json, os, re, sys
AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(AQUI, '..', 'voz'))
import gerar as voz
DADOS = os.path.join(AQUI, '..', '..', 'cpp', 'data', 'cinema')
INICIO, FIM, CREDITOS, PAUSA_MIN = 1.0, 1.2, 9.0, 0.35  # s antes da primeira fala, depois da última, os créditos e o menor respiro


def ler(nome):
    f = dict(id=nome, titulo='', genero='', duracao=0, creditos='', elenco={}, cenas=[]); narrador = ('s', 0.86)
    for n, l in enumerate(open(next(q for q in (os.path.join(AQUI, nome + '.txt'), os.path.join(AQUI, 'rascunhos', nome + '.txt')) if os.path.exists(q)), encoding='utf-8'), 1):
        l = l.strip()
        if not l or l[0] == '#': continue
        w, _, r = l.partition(' '); r = r.strip(); p = r.split()
        cena = f['cenas'][-1] if f['cenas'] else None; ato = cena['atos'] if cena else None
        fala = re.match(r'^([a-z0-9]+): (.+)$', l)
        if w in ('titulo', 'genero', 'creditos'): f[w] = r
        elif w == 'duracao': f['duracao'] = float(r)
        elif w == 'narrador': narrador = (p[0], float(p[1]))
        elif w == 'quem':
            q = [x.strip() for x in r.split('|')]; v = q[3].split()
            f['elenco'][q[0]] = dict(nome=q[1], modelo=q[2], voz=v[0], tom=float(v[1]), aderecos=[a.split(':') for a in q[4].split()] if len(q) > 4 else [])
        elif w == 'cena':
            q = [x.strip() for x in r.split('|')]; f['cenas'].append(dict(nome=q[0], dura=0, cenario=q[2], luz=q[3], musica=q[4], atos=[]))
        elif fala or w == 'narra':
            q = fala.group(1) if fala else ''; t = fala.group(2) if fala else r
            assert not q or q in f['elenco'], (nome, n, 'quem é', q)
            e = f['elenco'].get(q); v, tom = (e['voz'], e['tom']) if e else narrador
            ato.append(dict(ato='fala', quem=q, texto=t, voz=v, tom=tom))
        elif w == 'poe': ato.append(dict(ato='poe', quem=p[0], x=float(p[1]), z=float(p[2]), yaw=float(p[3]), clipe=p[4] if len(p) > 4 else 'parado', **({'y': float(p[5])} if len(p) > 5 else {})))
        elif w == 'vai': ato.append(dict(ato='vai', quem=p[0], x=float(p[1]), z=float(p[2]), clipe=p[3] if len(p) > 3 else 'andar', **({'y': float(p[4])} if len(p) > 4 else {})))
        elif w == 'faz': ato.append(dict(ato='faz', quem=p[0], clipe=p[1]))
        elif w == 'vira': ato.append(dict(ato='vira', quem=p[0], yaw=float(p[1])))
        elif w == 'some': ato.append(dict(ato='some', quem=p[0]))
        elif w == 'som': ato.append(dict(ato='som', nome=r))
        elif w == 'treme': ato.append(dict(ato='treme', forca=float(r)))
        elif w == 'riso': ato.append(dict(ato='riso'))
        elif w == 'letreiro': ato.append(dict(ato='letreiro', texto=r))
        elif w == 'espera': ato.append(dict(ato='espera', s=float(r)))
        elif w == 'cam':
            a, _, b = r.partition('>'); b, _, d = b.partition(':')
            ato.append(dict(ato='camera', de=[float(x) for x in a.split()], ate=[float(x) for x in b.split()] or None, s=float(d or 0)))
        else: raise SystemExit('%s.txt:%d: não entendi "%s"' % (nome, n, l))
    return f


def falado(t):
    """O texto que a voz lê: grito em maiúsculas vira palavra, e a vogal esticada fica curta."""
    t = re.sub(r'([AEIOU])\1{2,}', r'\1', t)
    return t.capitalize() if t.isupper() else t


def montar(nome, modelos):
    f = ler(nome); antigo = voz.ler(os.path.join(DADOS, nome + '.bin')); novo, k = {}, None
    falas = [a for c in f['cenas'] for a in c['atos'] if a['ato'] == 'fala']
    for a in falas:
        c = voz.chave(a['voz'], a['texto'])
        if c not in novo:
            if c in antigo: novo[c] = antigo[c]
            else:
                if k is None:
                    from kokoro_onnx import Kokoro
                    k = Kokoro(os.path.join(modelos, 'kokoro-v1.0.onnx'), os.path.join(modelos, 'voices-v1.0.bin'))
                som, n = voz.gravar(k, a['voz'], falado(a['texto'])); novo[c] = (voz.adpcm(som), n)
        a['s'] = round(novo[c][1] / voz.TAXA / a['tom'], 2)
    fixo = sum(INICIO + FIM + sum(a['s'] for a in c['atos'] if a['ato'] in ('fala', 'espera')) for c in f['cenas']) + (CREDITOS if f['creditos'] else 0)
    pausa = (f['duracao'] - fixo) / len(falas)
    if pausa < PAUSA_MIN: raise SystemExit('%s: as falas não cabem: faltam %.0f s' % (nome, (PAUSA_MIN - pausa) * len(falas)))
    f['narrador'] = next((dict(voz=a['voz'], tom=a['tom']) for a in falas if not a['quem']), None)
    total = 0.0
    for i, c in enumerate(f['cenas']):
        t = INICIO
        for a in c['atos']:
            a['em'] = round(t, 2)
            if a['ato'] == 'fala': t += a['s'] + pausa
            elif a['ato'] == 'espera': t += a['s']
        c['atos'] = [a for a in c['atos'] if a['ato'] != 'espera']
        c['dura'] = round(t + FIM, 2) if i < len(f['cenas']) - 1 else round(f['duracao'] - total, 2)
        print('%6.1f s  %5.1f s  %s' % (total, c['dura'], c['nome'])); total = round(total + c['dura'], 2)
        for a in c['atos']: a.pop('tom', None); a.pop('voz', None) if a.get('quem') else None
    for a in falas: a.pop('voz', None)
    linhas = json.dumps({k: v for k, v in f.items() if k != 'cenas'}, ensure_ascii=False)[:-1] + ', "cenas": [\n' + ',\n'.join(
        json.dumps({k: v for k, v in c.items() if k != 'atos'}, ensure_ascii=False)[:-1] + ', "atos": [\n  ' + ',\n  '.join(json.dumps(a, ensure_ascii=False) for a in c['atos']) + ']}' for c in f['cenas']) + '\n]}\n'
    open(os.path.join(DADOS, nome + '.json'), 'w', encoding='utf-8').write(linhas)
    peso = voz.salvar(os.path.join(DADOS, nome + '.bin'), novo)
    print('%s: %d falas, %.0f s de voz, respiro de %.2f s, %.0f s no total, %.2f MB de vozes' % (nome, len(falas), sum(a['s'] for a in falas), pausa, total, peso / 1e6))


if __name__ == '__main__':
    for x in sys.argv[2:]: montar(x, sys.argv[1])
