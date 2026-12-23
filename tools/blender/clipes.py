"""Animações feitas por script para o esqueleto comum de 19 ossos (as que não vêm no pacote CC0). Quem grava é pessoas.py ("animacoes").

Cada clipe diz ONDE ficam quadril, mãos e pés ao longo do tempo; braços e pernas são resolvidos por IK de duas barras. Assim a mão chega
no telefone e o pé fica no chão em qualquer proporção de corpo. Medidas em metros, ângulos em graus, t de 0 a 1.
"""
import numpy as np

import humano as H
from humano import O, rot

X, Y, Z = np.eye(3)
g = np.radians


def suave(a, b, t):
    u = np.clip((t - a) / (b - a), 0, 1)
    return u * u * (3 - 2 * u)


def pulso(a, b, c, d, t):
    return suave(a, b, t) * (1 - suave(c, d, t))


def onda(t, n=1, f=0.0):
    return np.sin(2 * np.pi * (n * t + f))


def giro(pitch=0, yaw=0, roll=0):
    """pitch + = para a frente; yaw + = para a esquerda da pessoa; roll + = tomba para a direita dela."""
    return rot(Y, g(yaw)) @ rot(X, g(pitch)) @ rot(Z, g(roll))


def _quadro(d, h):
    d = d / np.linalg.norm(d)
    h = h - d * (h @ d)
    h /= np.linalg.norm(h)
    return np.array([d, h, np.cross(d, h)]).T


class Corpo:
    """Monta uma pose: devolve as rotações globais D (19,3,3), medidas a partir do repouso, e a posição do quadril."""

    def __init__(self, mulher):
        self.J, self.P = H.esqueleto(mulher)
        J = self.J
        self.ombro, self.quad = J[O['Braco_E'], 1], J[0, 1]
        self.braco = np.linalg.norm(J[7] - J[6]) + np.linalg.norm(J[8] - J[7])

    def _membro(self, D, p, i, alvo, polo, frente):
        """IK: ossos i e i+1 levam a junta i+2 até `alvo`, com o cotovelo/joelho puxado para `polo`."""
        J = self.J
        a, b = np.linalg.norm(J[i + 1] - J[i]), np.linalg.norm(J[i + 2] - J[i + 1])
        v = alvo - p[i]
        d = np.linalg.norm(v)
        dm = np.clip(d, abs(a - b) + 0.02, (a + b) * 0.997)
        v = v / max(d, 1e-6)
        q = polo - v * (polo @ v)
        q /= np.linalg.norm(q)
        c = (a * a + dm * dm - b * b) / (2 * a * dm)
        u = v * c + q * np.sqrt(max(0.0, 1 - c * c))
        p[i + 1] = p[i] + u * a
        f = (p[i] + v * dm - p[i + 1]) / b
        p[i + 2] = p[i + 1] + f * b
        eixo = np.cross(u, f)
        r0, r1 = J[i + 1] - J[i], J[i + 2] - J[i + 1]
        D[i] = _quadro(u, eixo) @ _quadro(r0, np.cross(r0, frente)).T
        D[i + 1] = _quadro(f, eixo) @ _quadro(r1, np.cross(r1, frente)).T
        return f

    def pose(self, quad=(0, 0, 0), bacia=(0, 0, 0), tronco=(0, 0, 0), cabeca=(0, 0, 0), maoE=None, maoD=None, poloE=(0.5, -0.4, -1), poloD=(-0.5, -0.4, -1),
             punhoE=0, punhoD=0, peE=(0, 0, 0), peD=(0, 0, 0), pontaE=(0, 0), pontaD=(0, 0), joelho=0.0, raiz=None, base=None):
        """maoE/maoD: posição da mão (None = pendurada); punho: giro da mão em volta do antebraço; peE/peD: deslocamento do tornozelo;
        ponta: (pitch, yaw) do pé; raiz: (R, eixo) gira o corpo inteiro; base: (D, quadril) de outro clipe, cujas pernas são mantidas."""
        J = self.J
        D, p = np.tile(np.eye(3), (19, 1, 1)), np.zeros((19, 3))
        if base is None:
            p[0] = J[0] + quad
            D[0] = giro(*bacia)
        else:
            p[0], D[0] = base[1] + np.array(quad), base[0][0] @ giro(*bacia)
        for k, i in enumerate((1, 2, 3)):
            D[i] = D[i - 1] @ giro(*(np.array(tronco) / (2 if k < 2 else 6))) if base is None else base[0][i] @ giro(*(np.array(tronco) * (k + 1) / 3))
        D[4] = D[3] @ giro(*cabeca)
        for i in range(1, 5):
            p[i] = p[i - 1] + D[i - 1] @ (J[i] - J[i - 1])
        for lado, s, mao, polo, punho in (('E', 1, maoE, poloE, punhoE), ('D', -1, maoD, poloD, punhoD)):
            o, b = O['Ombro_' + lado], O['Braco_' + lado]
            D[o], p[o] = D[2], p[2] + D[2] @ (J[o] - J[2])
            p[b] = p[o] + D[o] @ (J[b] - J[o])
            if mao is None:
                mao = p[b] + D[2] @ (np.array([s * 0.10, -0.975, 0.10]) * self.braco)
            f = self._membro(D, p, b, np.array(mao, float), np.array(polo, float), Z)
            D[b + 1] = rot(f, g(punho * 0.4)) @ D[b + 1]
            D[b + 2] = rot(f, g(punho * 0.6)) @ D[b + 1]
        for lado, pe, ponta in (('E', peE, pontaE), ('D', peD, pontaD)):
            c = O['Coxa_' + lado]
            if base is not None:
                D[c:c + 3] = base[0][c:c + 3]
                continue
            p[c] = p[0] + D[0] @ (J[c] - J[0])
            self._membro(D, p, c, J[c + 2] + pe, np.array([joelho * (1 if lado == 'E' else -1), 0, 1.0]), -Z)
            D[c + 2] = giro(ponta[0], ponta[1])
        if raiz is not None:
            R, eixo, vai = raiz
            D = np.array([R @ d for d in D])
            p[0] = R @ (p[0] - eixo) + eixo + vai
        return D, p[0]


def feitos(mulher, bases):
    """Gera (nome, duração, função t -> (D, quadril)). `bases`: clipes do pacote já convertidos, {nome: (ts, D, quadril)}."""
    c = Corpo(mulher)
    om, qd, ca = c.ombro, c.quad, c.J[4, 1]

    def de(nome, t):
        ts, D, q = bases[nome]
        x = (t % 1.0) * (len(ts) - 1)
        i = min(int(round(x)), len(ts) - 1)
        return D[i], q[i]

    def conversar(t):
        a, b, m = pulso(.02, .14, .40, .52, t), pulso(.46, .58, .86, .97, t), onda(t, 5)
        pend = lambda s: np.array([s * 0.24, om - c.braco * .93, 0.09])
        E = pend(1) * (1 - a) + a * np.array([0.21 + .05 * onda(t, 3), om - .34 + .05 * m, 0.33])
        Dm = pend(-1) * (1 - b) + b * np.array([-0.20 - .06 * onda(t, 4), om - .30 + .05 * m, 0.34])
        return c.pose(quad=(.018 * onda(t), -.006, 0), bacia=(0, 2 * onda(t), 0), tronco=(2 + 2 * onda(t, 2), 4 * onda(t, 1, .1), 0),
                      cabeca=(4 * onda(t, 4) * max(a, b), 5 * onda(t, 2), 3 * onda(t, 1, .3)), maoE=E, maoD=Dm, punhoE=35 * a, punhoD=-35 * b)

    def telefone(t):
        return c.pose(quad=(-.02 + .008 * onda(t), -.008, 0), tronco=(6, -2, 0), cabeca=(24 + 2 * onda(t, 2), -4, 0),
                      maoD=(-.07 + .004 * onda(t, 6), om - .17 + .006 * onda(t, 3), .31), poloD=(-.7, -1, -.4), punhoD=-75, joelho=.05)

    def ligacao(t):
        a = pulso(.2, .35, .6, .75, t)
        E = (1 - a) * np.array([0.24, om - c.braco * .93, 0.09]) + a * np.array([.24, om - .33 + .04 * onda(t, 6), .33])
        return c.pose(quad=(.02 * onda(t), -.006, 0), bacia=(0, 3 * onda(t), 0), tronco=(2, 5 * onda(t), 0), cabeca=(3 + 3 * onda(t, 2), 8 * onda(t, 1, .2), 7),
                      maoD=(-.125, ca + .045, .075), poloD=(-1, -.9, .15), punhoD=-40, maoE=E, punhoE=30 * a)

    def olhar(t):
        y = 46 * (pulso(.06, .20, .36, .50, t) - pulso(.52, .66, .84, .97, t))
        return c.pose(quad=(.02 * np.sign(y) * abs(y) / 46, -.005, 0), bacia=(0, y * .08, 0), tronco=(1, y * .22, 0), cabeca=(-3 * abs(y) / 46, y * .75, 0))

    def espera(t):
        k = .5 + .5 * onda(t, 1, -.25)
        return c.pose(quad=(.045, -.018, 0), bacia=(0, -4, 3.5), tronco=(1.5 + onda(t, 2), 3 * onda(t), -4), cabeca=(2, 14 * onda(t), 0),
                      maoE=(.215, qd + .10, .055), poloE=(1, .1, -.45), punhoE=-30, peD=(-.03, 0, .06 * k), pontaD=(0, -12), peE=(.0, 0, 0))

    def virar(t):
        l, r = max(0, onda(t)), max(0, -onda(t))
        return c.pose(quad=(.02 * (r - l), -.012, 0), bacia=(0, 5 * onda(t), 0), tronco=(2, 4 * onda(t), 0), peE=(0, .07 * l, .02 * l), peD=(0, .07 * r, .02 * r), pontaE=(14 * l, 0), pontaD=(14 * r, 0))

    def cair(t):
        w = .03 * onda(t)
        return c.pose(quad=(0, 0, 0), tronco=(9, 0, 0), cabeca=(8, 0, 0), maoE=(.52, om - .08 + w, .16), maoD=(-.52, om - .08 - w, .16), poloE=(0, -1, -.6), poloD=(0, -1, -.6),
                      peE=(.02, .14 + w, .10), peD=(-.02, .06 - w, -.12), pontaE=(22, 0), pontaD=(34, 0))

    def pousar(t):
        k = (1 - suave(.18, 1, t)) * (.55 + .45 * suave(0, .18, t))
        return c.pose(quad=(0, -.30 * k, -.06 * k), bacia=(16 * k, 0, 0), tronco=(26 * k, 0, 0), cabeca=(-14 * k, 0, 0), joelho=.12,
                      maoE=(.30 + .05 * k, om - c.braco * .93 - .16 * k, .09 + .26 * k), maoD=(-.30 - .05 * k, om - c.braco * .93 - .16 * k, .09 + .26 * k), peE=(.03 * k, 0, .03 * k), peD=(-.03 * k, 0, 0))

    def entrar(t):
        m, d = pulso(.0, .22, .42, .60, t), suave(.48, 1, t)
        pend = np.array([.24, om - c.braco * .93, .09])
        return c.pose(quad=(0, -(qd - .56) * d, -.02 * d), bacia=(-8 * d, 0, 0), tronco=(34 * pulso(.45, .7, .85, 1, t) + 6 * d, 0, 0), cabeca=(-4 * d, 0, 0),
                      maoE=pend * (1 - m) + m * np.array([.20, qd + .02 + .02 * t, .46 - .22 * suave(.22, .42, t)]), maoD=np.array([-.24, om - c.braco * .93, .09]) * (1 - d) + d * np.array([-.2, .86, .34]),
                      peE=(.02, .10 * pulso(.5, .65, .8, 1, t), .40 * d), peD=(-.02, .10 * pulso(.6, .75, .9, 1, t), .36 * d), punhoE=60 * m)

    def reagir(t):
        k = suave(0, .34, t) * (1 - suave(.62, 1, t))  # menos que isso e o braço salta de um quadro para o outro
        tr = .012 * onda(t, 9) * k
        pend = lambda s: np.array([s * .24, om - c.braco * .93, .09])
        return c.pose(quad=(0, -.05 * k, -.10 * k), bacia=(-3 * k, 0, 0), tronco=(-10 * k, 0, 0), cabeca=(6 * k, 0, 0), maoE=pend(1) * (1 - k) + k * np.array([.20, om + .02 + tr, .34]),
                      maoD=pend(-1) * (1 - k) + k * np.array([-.20, om - .02 - tr, .36]), poloE=(1, -.8, -.6), poloD=(-1, -.8, -.6), punhoE=-70 * k, punhoD=70 * k, peD=(0, 0, -.22 * k), pontaD=(10 * k, 0))

    def fugir(t):
        D, q = de('correr', t)
        w = .05 * onda(t)
        h = q[1] - qd
        return c.pose(base=(D, q), tronco=(5, 0, 0), cabeca=(-4, 0, 0), maoE=(.20, ca + .03 + h + w, .20 + w), maoD=(-.20, ca + .03 + h - w, .20 - w), poloE=(1, -.3, .1), poloD=(-1, -.3, .1), punhoE=-50, punhoD=50)

    def deitar(t):
        k, b = suave(0, .72, t) ** 1.5, suave(.05, .8, t)
        q = .06 * np.sin(np.pi * suave(.70, .95, t))
        fim = np.array([0, .13 + q, -.30])
        R = rot(X, g(-88 * k))
        quad = c.J[0] + [0, -.22 * pulso(0, .4, .5, .9, t), 0]
        vai = (fim - quad) * k
        L = 1 - .5 * b
        pend = lambda s: np.array([s * .24, om - c.braco * .93, .09])
        return c.pose(quad=quad - c.J[0], tronco=(14 * pulso(0, .3, .5, .9, t), 0, 0), cabeca=(16 * pulso(.1, .4, .7, 1, t), 14 * b, 0),
                      maoE=pend(1) * L + (1 - L) * np.array([.70, om - .05, -.02]), maoD=pend(-1) * L + (1 - L) * np.array([-.86, om - .45, -.02]), poloE=(.3, -1, .2), poloD=(-.3, -1, .2),
                      peE=(.06 * b, .17 * b, .10 * b), peD=(-.08 * b, .02 * b, 0), pontaE=(28 * b, 18 * b), pontaD=(30 * b, -24 * b), joelho=.3 * b, raiz=(R, quad, vai))

    def dirigir(t):
        # sentado, mãos no volante; t = volante: 0 todo para a esquerda, 0,5 reto, 1 todo para a direita. Origem: quadril a 0,30 m do chão do carro
        a = g(75) * (t - .5) * 2
        q, vol, raio, inc = np.array([0, .30, 0]), np.array([0, .30 + .36, .40]), .175, g(28)
        cima, lado = np.array([0, np.cos(inc), np.sin(inc)]), X
        mao = lambda s: vol + raio * (lado * s * np.cos(a) + cima * (-s * np.sin(a) * -1)) - np.array([0, .01, .05])
        return c.pose(quad=q - c.J[0], bacia=(-14, 0, 0), tronco=(-8, 0, 0), cabeca=(12, -8 * (t - .5) * 2, 0), maoE=mao(1), maoD=mao(-1), poloE=(.8, -1, -.1), poloD=(-.8, -1, -.1),
                      punhoE=-35, punhoD=35, peE=np.array([.04, .08, .56]), peD=np.array([-.02, .08, .60]), pontaE=(-30, 0), pontaD=(-34, 0), joelho=.18)

    def pilotar(t):
        # na moto: quadril na origem do banco, mãos no guidão, pés nas pedaleiras (medidas de carros.py, moto)
        q = np.array([0, .97, 0])
        em = lambda x, y, z: q + np.array([x, y - .42, z + .22])
        w = .006 * onda(t, 2)
        return c.pose(quad=q - c.J[0], bacia=(10, 0, 0), tronco=(14 + onda(t), 0, 0), cabeca=(-18, 10 * onda(t), 0), maoE=em(.33, .53 + w, .235), maoD=em(-.33, .53 - w, .235), poloE=(1, -.6, -.4), poloD=(-1, -.6, -.4),
                      punhoE=-50, punhoD=50, peE=em(.19, -.16, -.02) - c.J[15], peD=em(-.19, -.16, -.02) - c.J[18], pontaE=(6, 8), pontaD=(6, -8), joelho=.30)

    def agachar(t):
        r = onda(t, 1)
        return c.pose(quad=(0, -.40 + .006 * r, -.10), bacia=(14, 0, 0), tronco=(26 + r, 4, 0), cabeca=(-34, -4 + 7 * onda(t, 1, .2), 0),
                      maoE=(.17, qd - .22, .34), maoD=(-.15, qd - .16, .38), poloE=(1, -.5, -.5), poloD=(-1, -.5, -.5), punhoE=-30, punhoD=30,
                      peE=(.03, 0, .16), peD=(-.03, .05, -.20), pontaE=(0, 8), pontaD=(24, -8), joelho=.25)

    def agachado(t):
        # andar abaixado: cada pé fica 60% do ciclo no chão, recuando em velocidade constante (o jogo mede a passada e o pé não desliza)
        def pe(f):
            f %= 1.0
            if f < .6:
                return .21 - .42 * f / .6, 0.0, 26 * suave(.42, .6, f)
            u = (f - .6) / .4
            return -.21 + .42 * suave(0, 1, u), .085 * np.sin(np.pi * u), 26 * (1 - suave(0, .55, u)) - 12 * pulso(.45, .8, .85, 1, u)
        (ze, ye, ae), (zd, yd, ad) = pe(t), pe(t + .5)
        s = onda(t, 1, .1)
        alto = lambda a: .11 * np.sin(g(max(a, 0)))  # na ponta do pé o tornozelo sobe
        return c.pose(quad=(.012 * s, -.33 + .012 * onda(t, 2), -.04), bacia=(12, 4 * s, 0), tronco=(24, -7 * s, 0), cabeca=(-30, 3 * s, 0),
                      maoE=(.22, qd - .06, .26 - .10 * s), maoD=(-.22, qd - .06, .26 + .10 * s), poloE=(1, -.4, -.7), poloD=(-1, -.4, -.7),
                      peE=(.01, ye + alto(ae), ze), peD=(-.01, yd + alto(ad), zd), pontaE=(ae, 4), pontaD=(ad, -4), joelho=.14)

    def lutar(t):
        # guarda, direto de esquerda (golpe em 0,30) e cruzado de direita (golpe em 0,66), voltando sempre à guarda
        a, b, m = pulso(.12, .30, .33, .50, t), pulso(.46, .66, .69, .92, t), onda(t, 2)
        E = np.array([.13, om - .02, .30]) * (1 - a) + a * np.array([.03, om + .02, .30 + c.braco * .62])
        Dm = np.array([-.15, om - .05, .22]) * (1 - b) + b * np.array([-.02, om + .02, .28 + c.braco * .60])
        return c.pose(quad=(.01 * m, -.10 + .008 * m, .05 * max(a, b)), bacia=(4, -14 - 6 * a + 26 * b, 0), tronco=(10, -8 - 12 * a + 30 * b, 0), cabeca=(-6, 20 + 14 * a - 46 * b, 0),
                      maoE=E, maoD=Dm, poloE=(.9, -1, -.2), poloD=(-.9, -1, -.2), punhoE=-30 - 40 * a, punhoD=30 + 40 * b,
                      peE=(.05, 0, .20), peD=(-.07, .03 + .02 * b, -.20), pontaE=(0, -4), pontaD=(14 + 8 * b, -30), joelho=.10)

    def _quadros(chaves, t):
        """Passa pelas poses-chave [(t, (D, quadril))] girando cada osso em relação ao pai: nenhum osso estica no caminho."""
        k = 0
        while k + 2 < len(chaves) and t > chaves[k + 1][0]:
            k += 1
        (ta, (A, qa)), (tb, (B, qb)) = chaves[k], chaves[k + 1]
        u = suave(ta, tb, t)
        D = np.empty_like(A)
        for i, p in enumerate(H.PAI):
            la, lb = (A[i], B[i]) if p < 0 else (A[p].T @ A[i], B[p].T @ B[i])
            R = la.T @ lb
            ang = np.arccos(np.clip((np.trace(R) - 1) / 2, -1, 1))
            e = np.array([R[2, 1] - R[1, 2], R[0, 2] - R[2, 0], R[1, 0] - R[0, 1]])
            l = la if ang < 1e-5 else la @ rot(e / np.linalg.norm(e), ang * u)
            D[i] = l if p < 0 else D[p] @ l
        return D, qa * (1 - u) + qb * u

    def levantar(t):
        # do fim de "deitar" (de costas) até de pé: senta apoiando a mão, junta os pés, agacha e sobe
        if not chaves_levantar:
            senta = c.pose(quad=(0, .13 - qd, -.30), bacia=(-14, 0, 0), tronco=(34, -8, 0), cabeca=(6, 0, 0), maoE=(.20, .42, .10), maoD=(-.34, .06, -.52), poloE=(1, -.3, -.4), poloD=(-1, .1, -.8),
                           peE=(.04, .0, .22), peD=(-.04, .0, .36), joelho=.25)
            junta = c.pose(quad=(0, .30 - qd, -.24), bacia=(18, 0, 0), tronco=(48, 0, 0), cabeca=(-22, 0, 0), maoE=(.24, .44, .22), maoD=(-.30, .16, -.18), poloE=(1, -.3, -.4), poloD=(-1, .1, -.8),
                           peE=(.05, .0, .06), peD=(-.05, .03, -.04), pontaE=(6, 0), pontaD=(16, 0), joelho=.35)
            meio = c.pose(quad=(0, -.30, -.12), bacia=(26, 0, 0), tronco=(40, 0, 0), cabeca=(-24, 0, 0), maoE=(.20, .60, .20), maoD=(-.20, .60, .20), poloE=(1, 0, -.6), poloD=(-1, 0, -.6),
                          peE=(.03, 0, .04), peD=(-.03, 0, -.03), joelho=.2)
            chaves_levantar.extend([(0, deitar(1.0)), (.34, senta), (.60, junta), (.80, meio), (1.0, c.pose())])
        return _quadros(chaves_levantar, t)
    chaves_levantar = []

    return [('agachar', 3.0, agachar), ('agachado', 1.0, agachado), ('lutar', 1.2, lutar), ('levantar', 2.2, levantar),
            ('conversar', 4.0, conversar), ('telefone', 4.0, telefone), ('ligacao', 4.5, ligacao), ('olhar', 5.0, olhar), ('espera', 5.0, espera), ('virar', .8, virar), ('cair', .9, cair),
            ('pousar', .45, pousar), ('entrar', 1.0, entrar), ('reagir', 1.0, reagir), ('fugir', bases['correr'][0][-1], fugir), ('deitar', 1.1, deitar), ('dirigir', 1.0, dirigir), ('pilotar', 3.0, pilotar)]
