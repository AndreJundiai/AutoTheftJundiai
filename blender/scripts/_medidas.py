"""Acha as juntas de um corpo que não tem esqueleto, só pela forma dele (o que o Mixamo pede com as marcas no queixo, pulsos, joelhos...).

Só NumPy: entra uma nuvem de pontos bem distribuída na superfície, nos eixos do jogo (y para cima); saem as 19 juntas e pontas.
O corpo deve estar em pé, com os braços afastados do corpo (pose em T ou em A). As proporções vêm do corpo médio do próprio jogo:
as mesmas medidas são tiradas dele, onde as juntas são conhecidas, e transferidas ponto a ponto.
"""
import functools

import numpy as np

import humano as H

O = H.O
MARCAS = ('queixo', 'virilha', 'ombro_e', 'ombro_d', 'cotovelo_e', 'cotovelo_d', 'pulso_e', 'pulso_d', 'joelho_e', 'joelho_d', 'tornozelo_e', 'tornozelo_d')


def endireita(V):
    """Matriz 3x3 que põe a largura (braços) em x e a frente (ponta dos pés) em +z."""
    R = np.eye(3)
    t = np.ptp(V, axis=0)
    if t[2] > t[0]:
        R = np.array([[0, 0, 1], [0, 1, 0], [-1, 0, 0]], float)
    X = V @ R.T
    alt = np.ptp(X[:, 1])
    y = X[:, 1] - X[:, 1].min()
    pe, perna = X[y < 0.03 * alt], X[(y > 0.09 * alt) & (y < 0.14 * alt)]
    meio = (perna[:, 2].max() + perna[:, 2].min()) / 2
    if pe[:, 2].max() - meio < meio - pe[:, 2].min():
        R = np.diag([-1.0, 1, -1]) @ R
    return R


def _fatia(V, y, d, filtro=None):
    s = np.abs(V[:, 1] - y) < d
    return V[s if filtro is None else s & filtro]


def _meio(P):
    """Centro da fatia pelo contorno (não pela quantidade de pontos)."""
    return (np.percentile(P, 2, axis=0) + np.percentile(P, 98, axis=0)) / 2


def _eixo_do_braco(braco, om, ponta, raio):
    """Função f (0 no ombro, 1 na ponta dos dedos) -> meio do braço naquele ponto."""
    compr = np.linalg.norm(ponta - om)
    u = (ponta - om) / compr
    t = (braco - om) @ u / compr
    junto = np.linalg.norm(braco - om - np.outer(t * compr, u), axis=1) < raio

    def eixo(f):
        k = junto & (np.abs(t - f) < 0.03)
        return _meio(braco[k]) if k.sum() > 3 else om + u * f * compr
    return eixo


def mede(V, marcas=None):
    """Medidas de forma de um corpo com os pés em y = 0. marcas: {nome: (x, y, z)} substitui o que for dado (metros do arquivo)."""
    marcas = marcas or {}
    a = V[:, 1].max()
    d = 0.008 * a
    tronco = V[(V[:, 1] > 0.55 * a) & (V[:, 1] < 0.75 * a) & (np.abs(V[:, 0] - np.median(V[:, 0])) < 0.13 * a)]
    cx = float(_meio(tronco)[0])
    m = {'alt': a, 'cx': cx}
    # pescoço: a fatia mais estreita entre o peito e a cabeça
    ys = np.arange(0.78, 0.92, 0.004) * a
    perto = np.abs(V[:, 0] - cx) < 0.16 * a
    larg = np.array([np.ptp(f[:, 0]) if len(f := _fatia(V, y, d, perto)) > 5 else 9 * a for y in ys])
    larg = np.convolve(np.pad(larg, 2, 'edge'), np.ones(5) / 5, 'valid')
    m['pescoco'] = float(marcas['queixo'][1] - 0.012 * a if 'queixo' in marcas else ys[larg.argmin()])
    # virilha: onde o espaço entre as pernas acaba
    if 'virilha' in marcas:
        m['virilha'] = float(marcas['virilha'][1])
    else:
        ys = np.arange(0.42, 0.56, 0.004) * a
        cheio = [len(_fatia(V, y, d, np.abs(V[:, 0] - cx) < 0.010 * a)) > 2 for y in ys]
        # coxas encostadas, saia ou calça larga fecham o vão mais embaixo: aí vale a proporção do corpo médio
        m['virilha'] = float(ys[int(np.argmax(cheio))]) if any(cheio) and not cheio[0] else 0.475 * a
    for l, s in (('e', 1), ('d', -1)):
        X = (V[:, 0] - cx) * s
        om = np.array([cx + s * 0.107 * a, m['pescoco'] - 0.058 * a, 0])
        braco = V[(X > 0.12 * a) & (V[:, 1] > 0.30 * a) & (V[:, 1] < m['pescoco'] + 0.12 * a)]
        if len(braco) < 20:
            raise SystemExit('ERRO: não achei os braços. O corpo precisa estar em T ou em A; se estiver, passe --marcas (docs/personagens.md).')
        om[2] = _meio(_fatia(V, om[1], 0.02 * a, (X > 0.09 * a) & (X < 0.15 * a)))[2] if len(_fatia(V, om[1], 0.02 * a, (X > 0.09 * a) & (X < 0.15 * a))) > 3 else 0
        # só o que está a mais de 14 graus da vertical do ombro: quadril largo e coxa não são braço
        braco = braco[(braco[:, 0] - om[0]) * s > 0.25 * (om[1] - braco[:, 1])]
        if len(braco) < 20:
            raise SystemExit('ERRO: os braços estão colados no corpo. Abra-os (pose em T ou em A) ou passe --marcas (docs/personagens.md).')
        ponta = braco[np.linalg.norm((braco - om)[:, :2], axis=1).argsort()[-12:]].mean(0)
        compr = np.linalg.norm(ponta - om)
        if compr < 0.28 * a or (ponta[0] - om[0]) * s < 0.10 * a:
            raise SystemExit('ERRO: os braços estão colados no corpo. Abra-os (pose em T ou em A) ou passe --marcas (docs/personagens.md).')
        # linha do meio do braço: refaz a cada trecho, para seguir um cotovelo dobrado
        eixo = _eixo_do_braco(braco, om, ponta, 0.09 * a)
        m['ombro_' + l], m['ponta_' + l], m['eixo_' + l] = om, ponta, eixo
        perna = lambda y, x=X: _meio(_fatia(V, y, 0.012 * a, (x > 0.004 * a) & (x < 0.17 * a)))
        m['perna_' + l] = perna
    return m


@functools.lru_cache(2)
def _referencia(fem):
    X, _ = H.corpo(bool(fem))
    V = X[sorted({a for q in H.base()[2]['body'] for a, _ in q})]
    return mede(V - [0, V[:, 1].min(), 0]), *H.esqueleto(bool(fem)), V


def _fracao(p, a, b):
    """Quanto p está entre a e b, ao longo da reta."""
    return float((p - a) @ (b - a) / ((b - a) @ (b - a)))


def acha(V, fem, marcas=None):
    """(juntas (19,3), pontas (19,3)) de um corpo com os pés em y = 0, de frente para +z."""
    marcas = marcas or {}
    r, Jr, Pr, Vr = _referencia(bool(fem))
    m = mede(V, marcas)
    a, k = m['alt'], m['alt'] / r['alt']
    J, P = np.zeros((19, 3)), np.zeros((19, 3))
    yref = [0, r['virilha'], r['pescoco'], r['alt']]
    yaqui = [0, m['virilha'], m['pescoco'], a]
    y = lambda v: float(np.interp(v, yref, yaqui))

    def tronco(p):
        """Leva um ponto do tronco de referência: altura entre virilha e pescoço, fundo pelo meio da fatia."""
        q = np.array([m['cx'] + p[0] * k, y(p[1]), 0.0])
        zr = _meio(_fatia(Vr, p[1], 0.01 * r['alt'], np.abs(Vr[:, 0]) < 0.10 * r['alt']))[2]
        f = _fatia(V, q[1], 0.01 * a, np.abs(V[:, 0] - m['cx']) < 0.10 * a)
        q[2] = (_meio(f)[2] if len(f) > 3 else 0) + (p[2] - zr) * k
        return q
    for i in range(6):
        J[i] = tronco(Jr[i])
    J[9] = tronco(Jr[9])
    P[4] = [m['cx'], a, J[4, 2]]
    for l, b, c in (('e', 6, 13), ('d', 10, 16)):
        # braço: frações do comprimento ombro -> ponta dos dedos
        fr = lambda p: _fracao(p, r['ombro_' + l], r['ponta_' + l])
        eixo = m['eixo_' + l]
        reto = m['ombro_' + l] + (m['ponta_' + l] - m['ombro_' + l]) * fr(Jr[b])
        J[b] = marcas.get('ombro_' + l, [reto[0], (reto[1] + eixo(0.10)[1]) / 2, eixo(0.12)[2]])
        J[b + 1] = marcas.get('cotovelo_' + l, eixo(fr(Jr[b + 1])))
        J[b + 2] = marcas.get('pulso_' + l, eixo(fr(Jr[b + 2])))
        P[b + 2] = eixo(fr(Pr[b + 2]))
        # perna: o joelho e o tornozelo ficam no meio da fatia, corrigidos pelo mesmo desvio que têm no corpo médio
        for i, nome in ((c + 1, 'joelho_'), (c + 2, 'tornozelo_')):
            ya = y(Jr[i, 1])
            J[i] = marcas.get(nome + l, m['perna_' + l](ya) + (Jr[i] - r['perna_' + l](Jr[i, 1])) * k)
            J[i, 1] = marcas[nome + l][1] if nome + l in marcas else ya
        J[c] = tronco(Jr[c])
        J[c, 0] = m['cx'] + (J[c + 1, 0] - m['cx']) * Jr[c, 0] / Jr[c + 1, 0]
        J[c, 0] = np.sign(J[c, 0] - m['cx']) * np.clip(abs(J[c, 0] - m['cx']), 0.04 * a, 0.075 * a) + m['cx']
        P[c + 2] = J[c + 2] + (Pr[c + 2] - Jr[c + 2]) * k
        P[c + 2, 1] = 0.004 * a
    for i in range(19):
        if i not in (4, 8, 12, 15, 18):
            P[i] = J[{0: 1, 1: 2, 2: 3, 3: 4}.get(i, i + 1)]
    return J, P


def pontas(J, V):
    """Fim de cada osso quando só as juntas são conhecidas (arquivo que já tem esqueleto)."""
    P = np.array([J[{0: 1, 1: 2, 2: 3, 3: 4}.get(i, min(i + 1, 18))] for i in range(19)])
    k = V[:, 1].max()
    P[4] = [J[4, 0], k, J[4, 2]]
    for i in (8, 12):
        d = J[i] - J[i - 1]
        P[i] = J[i] + d / np.linalg.norm(d) * 0.045 * k
    for i in (15, 18):
        P[i] = J[i] + [0, 0.004 * k - J[i, 1], 0.07 * k]
    return P
