"""Corpo humano base: lê a malha, as formas (idade, peso, etnia...) e os pesos de osso do MakeHuman (projeto MPFB2, dados CC0)
e entrega o corpo já na pose de repouso do esqueleto do jogo (19 ossos, em metros, pés no chão, olhando para +Z).

O caminho dos dados vem de MPFB_DADOS (pasta src/mpfb/data de https://github.com/makehumancommunity/mpfb2).
"""
import functools
import gzip
import json
import os

import numpy as np

DADOS = os.environ.get('MPFB_DADOS', os.path.expanduser('~/.local/share/atj-estudio/mpfb2/src/mpfb/data'))
OSSOS = ['Quadril', 'Coluna', 'Peito', 'Pescoco', 'Cabeca', 'Ombro_E', 'Braco_E', 'Antebraco_E', 'Mao_E', 'Ombro_D', 'Braco_D', 'Antebraco_D', 'Mao_D',
         'Coxa_E', 'Canela_E', 'Pe_E', 'Coxa_D', 'Canela_D', 'Pe_D']
PAI = [-1, 0, 1, 2, 3, 2, 5, 6, 7, 2, 9, 10, 11, 0, 13, 14, 0, 16, 17]
O = {n: i for i, n in enumerate(OSSOS)}
_JUNTA = {'Quadril': 'pelvis', 'Coluna': 'spine-3', 'Peito': 'spine-2', 'Pescoco': 'neck', 'Cabeca': 'head'}
for _l, _m in (('E', 'l'), ('D', 'r')):
    _JUNTA.update({f'Ombro_{_l}': f'{_m}-clavicle', f'Braco_{_l}': f'{_m}-shoulder', f'Antebraco_{_l}': f'{_m}-elbow', f'Mao_{_l}': f'{_m}-hand',
                   f'Coxa_{_l}': f'{_m}-upper-leg', f'Canela_{_l}': f'{_m}-knee', f'Pe_{_l}': f'{_m}-ankle'})
_PESO = {'Root': 0, 'pelvis': 0, 'spine_01': 1, 'spine_02': 2, 'spine_03': 2, 'neck_01': 3, 'head': 4}
for _l, _m in (('E', 'l'), ('D', 'r')):
    _PESO.update({f'clavicle_{_m}': O[f'Ombro_{_l}'], f'upperarm_{_m}': O[f'Braco_{_l}'], f'lowerarm_{_m}': O[f'Antebraco_{_l}'], f'hand_{_m}': O[f'Mao_{_l}'],
                  f'thigh_{_m}': O[f'Coxa_{_l}'], f'calf_{_m}': O[f'Canela_{_l}'], f'foot_{_m}': O[f'Pe_{_l}'], f'ball_{_m}': O[f'Pe_{_l}']})


@functools.lru_cache(1)
def base():
    V, T, g, F = [], [], None, {}
    with open(DADOS + '/3dobjs/base.obj') as f:
        for li in f:
            p = li.split()
            if not p:
                continue
            if p[0] == 'v':
                V.append([float(x) for x in p[1:4]])
            elif p[0] == 'vt':
                T.append([float(x) for x in p[1:3]])
            elif p[0] == 'g':
                g = p[1]
            elif p[0] == 'f':
                F.setdefault(g, []).append([tuple(int(k) - 1 for k in x.split('/')[:2]) for x in p[1:]])
    with open(DADOS + '/rigs/standard/weights.game_engine.json') as f:
        bruto = json.load(f)['weights']
    W = np.zeros((len(V), len(OSSOS)))
    dedos = {}
    for nome, lista in bruto.items():
        if not lista:
            continue
        i, w = np.array([a[0] for a in lista]), np.array([a[1] for a in lista])
        if nome in _PESO:
            np.add.at(W[:, _PESO[nome]], i, w)
        else:  # falanges: vão para a mão, mas guardadas para fechar os dedos antes
            np.add.at(W[:, O['Mao_E' if nome.endswith('_l') else 'Mao_D']], i, w)
            d = np.zeros(len(V))
            d[i] = w
            dedos[nome] = d
    s = W.sum(1)
    W[s < 1e-6, 0] = 1
    W /= W.sum(1, keepdims=True)
    return np.array(V), np.array(T), F, W, dedos


@functools.lru_cache(400)
def alvo(caminho):
    i, d = [], []
    with gzip.open(f'{DADOS}/targets/{caminho}.target.gz', 'rt') as f:
        for li in f:
            p = li.split()
            if len(p) == 4 and p[0][0] != '#':
                i.append(int(p[0]))
                d.append([float(x) for x in p[1:]])
    return np.array(i, int), np.array(d, float).reshape(-1, 3)


def _faixa(x, nomes):
    """x de 0 a 1 entre três formas (mín., média, máx.)."""
    if x <= 0.5:
        return ((nomes[0], 1 - 2 * x), (nomes[1], 2 * x))
    return ((nomes[1], 2 - 2 * x), (nomes[2], 2 * x - 1))


def forma(mulher=False, idade=0.0, musculo=0.5, peso=0.5, raca=None, rosto=None):
    """Vértices (dm) com as formas somadas. idade: 0 jovem, 1 idoso. raca: {'caucasian': .5, 'african': .5}."""
    V = base()[0].copy()

    def soma(c, k):
        if abs(k) > 1e-4:
            i, d = alvo(c)
            V[i] += d * k
    g = 'female' if mulher else 'male'
    for fase, kf in (('young', 1 - idade), ('old', idade)):
        for r, kr in (raca or {'caucasian': 1.0}).items():
            soma(f'macrodetails/{r}-{g}-{fase}', kr * kf)
        for m, km in _faixa(musculo, ('minmuscle', 'averagemuscle', 'maxmuscle')):
            for w, kw in _faixa(peso, ('minweight', 'averageweight', 'maxweight')):
                soma(f'macrodetails/universal-{g}-{fase}-{m}-{w}', kf * km * kw)
    for c, k in (rosto or {}).items():
        for lado in (('l-', 'r-') if '*' in c else ('',)):
            soma(c.replace('*', lado), k)
    return V


def junta(V, nome):
    F = base()[2]['joint-' + nome]
    return V[sorted({a for q in F for a, _ in q})].mean(0)


def _fecha_dedos(V):
    """Mão relaxada: cada falange dobra um pouco para a palma."""
    W, dedos = base()[3], base()[4]
    for m in 'lr':
        nos = junta(V, f'{m}-finger-2-1') - junta(V, f'{m}-finger-5-1')
        nos /= np.linalg.norm(nos)
        for n, nome in ((2, 'index'), (3, 'middle'), (4, 'ring'), (5, 'pinky')):
            for k, ang in ((1, 16), (2, 26), (3, 16)):
                peso = sum(dedos[f'{nome}_0{q}_{m}'] for q in range(k, 4))[:, None]
                c, ponta = junta(V, f'{m}-finger-{n}-{k}'), junta(V, f'{m}-finger-{n}-4')
                polegar = junta(V, f'{m}-finger-1-4')
                a = np.radians(ang + 3 * (n - 2))
                R1, R2 = rot(nos, a), rot(nos, -a)
                R = R1 if np.linalg.norm(R1 @ (ponta - c) + c - polegar) < np.linalg.norm(R2 @ (ponta - c) + c - polegar) else R2
                # as juntas (cubos) seguem os pesos dos vértices vizinhos: aproxima com a falange inteira
                P = (V - c) @ R.T + c
                cubos = np.zeros(len(V), bool)
                for q in range(k + 1, 5):
                    for f in base()[2][f'joint-{m}-finger-{n}-{q}']:
                        cubos[[x for x, _ in f]] = True
                V = np.where(cubos[:, None], P, V + peso * (P - V))
    del W
    return V


def rot(eixo, a):
    x, y, z = eixo
    K = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    return np.eye(3) + np.sin(a) * K + (1 - np.cos(a)) * K @ K


def alinha(a, b):
    """Rotação mínima que leva a direção a para b."""
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    v = np.cross(a, b)
    s = np.linalg.norm(v)
    return np.eye(3) if s < 1e-8 else rot(v / s, np.arctan2(s, a @ b))


def juntas(V):
    return np.array([junta(V, _JUNTA[n]) for n in OSSOS])


def pontas(V, J):
    """Fim de cada osso (para saber a direção dele)."""
    P = np.zeros_like(J)
    for i, n in enumerate(OSSOS):
        l = 'l' if n.endswith('_E') else 'r'
        f = {'Quadril': O['Coluna'], 'Coluna': O['Peito'], 'Peito': O['Pescoco'], 'Pescoco': O['Cabeca']}
        if n in f:
            P[i] = J[f[n]]
        elif n == 'Cabeca':
            P[i] = junta(V, 'head-2')
        elif n[:-2] == 'Mao':
            P[i] = junta(V, f'{l}-finger-3-1')
        elif n[:-2] == 'Pe':
            P[i] = junta(V, f'{l}-foot-1')
        else:
            P[i] = J[i + 1]
    return P


@functools.lru_cache(2)
def esqueleto(mulher):
    """Repouso comum a todos do mesmo gênero: juntas do corpo médio, com o braço esticado a 45 graus (igual ao das animações)."""
    V = forma(mulher, 0.0, 0.5, 0.5, {'caucasian': 0.6, 'african': 0.4})
    chao = V[[a for q in base()[2]['body'] for a, _ in q], 1].min()
    J, P = juntas(V), pontas(V, juntas(V))
    J, P = (J - [0, chao, 0]) * 0.1, (P - [0, chao, 0]) * 0.1
    compr = lambda i: np.linalg.norm(P[i] - J[i])
    for l, s in (('E', 1), ('D', -1)):
        d = np.array([s * 0.7071, -0.7071, 0])
        b, a, m = O['Braco_' + l], O['Antebraco_' + l], O['Mao_' + l]
        cb, ca, cm = compr(b), compr(a), compr(m)
        J[a] = J[b] + d * cb
        J[m] = J[a] + d * ca
        P[b], P[a], P[m] = J[a], J[m], J[m] + d * cm
    J[:5, 0] = P[:5, 0] = 0
    return J, P


def corpo(mulher=False, **k):
    """Vértices em metros na pose de repouso comum, e os pesos (n, 19)."""
    W = base()[3]
    V = _fecha_dedos(forma(mulher, **k))
    J0, P0 = juntas(V), pontas(V, juntas(V))
    J, P = esqueleto(mulher)
    # corpo no tamanho do esqueleto comum (a altura de cada pessoa entra depois, na escala do desenho)
    s = (J[O['Cabeca'], 1] - J[O['Pe_E'], 1]) / (J0[O['Cabeca'], 1] - J0[O['Pe_E'], 1])
    out = np.zeros_like(V)
    for i, n in enumerate(OSSOS):
        d0, d1 = P0[i] - J0[i], P[i] - J[i]
        X = (V - J0[i]) * s
        if n[:-2] in ('Braco', 'Antebraco', 'Mao', 'Coxa', 'Canela'):
            X = X @ alinha(d0, d1).T
            if n[:-2] != 'Mao':  # estica ao longo do osso até a junta seguinte
                u = d1 / np.linalg.norm(d1)
                X = X + np.outer(X @ u, u) * (np.linalg.norm(d1) / (np.linalg.norm(d0) * s) - 1)
        elif i < 4:
            X = X * [1, d1[1] / (d0[1] * s), 1]
        out += W[:, i:i + 1] * (X + J[i])
    return out, W


def suave(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def ruido(P, escala, semente=0):
    """Ruído suave 3D de 0 a 1 (interpolação entre pontos sorteados), igual em toda execução."""
    Q = np.asarray(P) / escala + 1000.0 + semente * 17.31
    i = np.floor(Q).astype(np.int64)
    f = Q - i
    f = f * f * (3 - 2 * f)
    out = 0.0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                h = (i[..., 0] + dx) * 73856093 ^ (i[..., 1] + dy) * 19349663 ^ (i[..., 2] + dz) * 83492791
                h = (h ^ (h >> 13)) * 1274126177 & 0x7FFFFFFF
                w = (f[..., 0] if dx else 1 - f[..., 0]) * (f[..., 1] if dy else 1 - f[..., 1]) * (f[..., 2] if dz else 1 - f[..., 2])
                out = out + w * (h % 65536) / 65535.0
    return out
