"""Confere os modelos 3D do jogo sem abrir o Blender (só Python puro): python3 tools/blender/conferir.py
Reprova (código 1) se faltar arquivo, malha, osso ou animação, ou se um modelo passar do orçamento."""
import json
import os
import struct
import sys

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
CARROS = ['sedan', 'hatch', 'picape', 'taxi', 'esportivo', 'suv', 'furgao', 'moto', 'viatura', 'ambulancia', 'caminhao', 'onibus', 'trator', 'versonao', 'bicicleta']
RUA = ['semaforo', 'banco', 'lixeira', 'orelhao', 'hidrante', 'placa_pare', 'placa_40', 'placa_60', 'placa_pedestre', 'bueiro', 'boca_lobo', 'lombada', 'rampa', 'jardineira',
       'bicicletario', 'bomba', 'totem', 'caixa', 'barril', 'barril_fogo', 'cone', 'tabua', 'caco', 'caixa_dagua', 'antena', 'ar_condicionado', 'portao',
       'vassoura', 'bengala', 'sacola', 'maleta', 'mochila', 'mochila_entrega', 'bolsa', 'capacete_obra', 'violao', 'carrinho', 'cachorro', 'cachorro_pata', 'cachorro_rabo']
# orçamento: triângulos por malha (na ordem do arquivo) e tamanho do arquivo em KB
ORC_CARRO, KB_CARRO = [30000, 2000, 2600, 2200, 400], 1550  # corpo, vidros, corpo de longe, roda, roda de longe
ORC_RUA, KB_RUA = [2600, 700], 200
ORC_PESSOA, KB_PESSOA = [13000, 1500], 800
OSSOS = 19
erros = []


def ler(caminho):
    with open(caminho, 'rb') as f:
        magica, _, total = struct.unpack('<4sII', f.read(12))
        tam, tipo = struct.unpack('<I4s', f.read(8))
        if magica != b'glTF' or tipo != b'JSON':
            raise ValueError('não é .glb')
        return json.loads(f.read(tam)), total / 1024


def triangulos(g):
    return [sum(g['accessors'][p['indices']]['count'] // 3 for p in m['primitives']) for m in g['meshes']]


def conferir(pasta, nome, orc, kb_max, pele):
    caminho = os.path.join(RAIZ, pasta, nome)
    if not os.path.exists(caminho):
        erros.append(f'{nome}: arquivo não existe')
        return
    g, kb = ler(caminho)
    tris = triangulos(g)
    print(f'{nome:20s} {kb:6.0f} KB  {tris}')
    if len(tris) != len(orc):
        erros.append(f'{nome}: {len(tris)} malhas, esperava {len(orc)}')
    for i, (t, m) in enumerate(zip(tris, orc)):
        if t > m:
            erros.append(f'{nome}: malha {i} com {t} triângulos (máximo {m})')
    if kb > kb_max:
        erros.append(f'{nome}: {kb:.0f} KB (máximo {kb_max})')
    if pele and [len(s['joints']) for s in g.get('skins', [])] != [OSSOS]:
        erros.append(f'{nome}: esqueleto diferente de {OSSOS} ossos')


for c in CARROS:
    # os grandes são vistos de mais longe: a versão simples tem mais triângulos
    conferir('cpp/data/models/carros', c + '.glb', [*ORC_CARRO[:2], 4500, *ORC_CARRO[3:]] if c in ('caminhao', 'onibus') else ORC_CARRO, KB_CARRO, False)
for r in RUA:
    conferir('cpp/data/models/rua', r + '.glb', [2000, 60, 60, 60, 120] if r == 'semaforo' else ORC_RUA, KB_RUA, False)

P = 'public/models/pessoas'
lista = [l.split() for l in open(os.path.join(RAIZ, P, 'pessoas.txt')) if l.strip() and not l.startswith('#')]
for linha in lista:
    conferir(P, linha[0] if linha[0].endswith('.glb') else linha[0] + '.glb', ORC_PESSOA, 1200 if linha[0].startswith('andre') else KB_PESSOA, True)  # protagonista: rosto e textura maiores
clipes = {}
for g in ('h', 'm'):
    arq, _ = ler(os.path.join(RAIZ, P, f'anim_{g}.glb'))
    clipes[g] = [a['name'] for a in arq.get('animations', [])]
print('animações:', clipes['h'])
if not clipes['h'] or clipes['h'] != clipes['m']:
    erros.append(f'anim_h e anim_m com clipes diferentes: {clipes}')
sobra = {f for f in os.listdir(os.path.join(RAIZ, P)) if f.endswith('.glb') and not f.startswith('anim_') and not f.endswith('.local.glb')} - {l[0] if l[0].endswith('.glb') else l[0] + '.glb' for l in lista}
if sobra:
    erros.append(f'modelos fora de pessoas.txt: {sorted(sobra)}')
print('\n'.join('ERRO ' + e for e in erros) or 'tudo certo')
sys.exit(1 if erros else 0)
