"""Pé de apoio firme no chão nas passadas (andar, correr). A captura de movimento, levada para outro corpo, deixa a sola alguns centímetros no
ar e o pé escorregando; aqui o pé de apoio recua em velocidade constante, com a sola em y = 0, e a perna é refeita por IK de duas barras.
O comprimento dos ossos não muda: só giram coxa, canela e pé (o pé mantém a direção que tinha), e o quadril desce se a perna não alcança.
"""
import numpy as np

from humano import O, PAI

SOLA = np.array([-0.04, 0.12])  # calcanhar e ponta, em z a partir do tornozelo (os mesmos pontos que o jogo mede)


def _q_mul(a, b):
    ax, ay, az, aw = np.moveaxis(a, -1, 0)
    bx, by, bz, bw = np.moveaxis(b, -1, 0)
    return np.stack([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz], -1)


def _q_inv(q):
    return q * np.array([-1, -1, -1, 1.0])


def _gira(q, v):
    t = 2 * np.cross(q[..., :3], v)
    return v + q[..., 3:] * t + np.cross(q[..., :3], t)


def _entre(a, b):
    """Menor giro que leva o vetor unitário a em b."""
    q = np.concatenate([np.cross(a, b), 1 + (a * b).sum(-1, keepdims=True)], -1)
    return q / np.linalg.norm(q, axis=-1, keepdims=True)


def _unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def _globais(loc, quad, J):
    G, p = np.empty_like(loc), np.zeros((len(loc), 19, 3))
    G[:, 0], p[:, 0] = loc[:, 0], quad
    for i in range(1, 19):
        G[:, i] = _q_mul(G[:, PAI[i]], loc[:, i])
        p[:, i] = p[:, PAI[i]] + _gira(G[:, PAI[i]], J[i] - J[PAI[i]])
    return G, p


def _apoio(y, recuo, folga):
    """Quadros seguidos (em ciclo) em que o pé está no chão: baixo E recuando (no balanço ele passa rente ao chão, mas vai para a frente).
    `recuo[q]`: quanto o ponto mais baixo recua do quadro q para o q+1."""
    n = len(y)
    firme = (y < y.min() + folga) & (recuo > 0.35 * np.median(recuo[(y < y.min() + folga) & (recuo > 0)]))
    furo = firme.copy()
    for k in (1, 2):  # tremida da captura: até 2 quadros ruins no meio do apoio não o partem
        firme |= np.roll(furo, 1) & np.roll(furo, -k)
        firme |= np.roll(furo, k) & np.roll(furo, -1)
    melhor, atual = [], []
    for q in range(2 * n):  # o trecho seguido mais longo, atravessando a emenda do ciclo
        atual = atual + [q] if firme[q % n] else []
        if len(melhor) < len(atual) <= n - 4:
            melhor = atual
    return np.array(melhor + [melhor[-1] + 1])


def planta(rots, quad, J, folga=0.045):
    """rots (Q,19,4) locais xyzw e quad (Q,3) de um ciclo (último quadro = primeiro) -> os mesmos, com o pé de apoio plantado."""
    n = len(rots) - 1
    loc, quad = rots[:n].astype(float).copy(), quad[:n].astype(float).copy()
    G, p = _globais(loc, quad, J)
    pes = {}
    for f in (O['Pe_E'], O['Pe_D']):
        sola = np.stack([p[:, f] + _gira(G[:, f], np.array([0, -J[f, 1], z])) for z in SOLA], 1)
        qual = sola[..., 1].argmin(1)
        i = np.arange(n)
        pes[f] = (sola, qual, _apoio(sola[i, qual, 1], sola[i, qual, 2] - sola[(i + 1) % n, qual, 2], folga))
    vel = np.concatenate([[s[q % n, w[q % n], 2] - s[(q + 1) % n, w[q % n], 2] for q in ap[:-1]] for s, w, ap in pes.values()])
    v = float(np.median(vel))  # recuo por quadro
    quad[:, 1] -= np.mean([s[np.arange(n), w, 1][ap % n].mean() for s, w, ap in pes.values()])
    G, p = _globais(loc, quad, J)
    alvo = {}
    for f, (_, qual, ap) in pes.items():
        sola = np.stack([p[:, f] + _gira(G[:, f], np.array([0, -J[f, 1], z])) for z in SOLA], 1)
        dif = np.zeros((len(ap), 3))
        for k in range(1, len(ap)):  # o ponto que toca o chão recua exatamente v e não anda de lado
            a, b, w = ap[k - 1] % n, ap[k] % n, qual[ap[k - 1] % n]
            m = sola[b, w] - sola[a, w]
            dif[k] = dif[k - 1] + [-m[0], 0, -v - m[2]]
        dif -= dif.mean(0)
        dif[:, 1] = -sola[ap % n, qual[ap % n], 1]
        d = np.zeros((n, 3))
        d[ap % n] = dif
        falta = n - len(ap)  # no ar a correção passa suavemente do fim de um apoio para o começo do outro
        for k in range(1, falta + 1):
            u = k / (falta + 1)
            u = u * u * (3 - 2 * u)
            d[(ap[-1] + k) % n] = dif[-1] * (1 - u) + dif[0] * u
        livre = np.zeros(n)  # altura mínima da sola no balanço: senão o pé volta arrastando
        for k in range(1, falta + 1):
            livre[(ap[-1] + k) % n] = 0.035 * np.sin(np.pi * k / (falta + 1)) ** 0.5
        d[:, 1] = np.maximum(d[:, 1], livre - sola[..., 1].min(1))
        alvo[f] = p[:, f] + d
    # o quadril desce, suave, onde a perna esticada não alcançaria o pé
    desce = np.zeros(n)
    for f, T in alvo.items():
        c = f - 2
        L = 0.995 * (np.linalg.norm(J[c + 1] - J[c]) + np.linalg.norm(J[f] - J[c + 1]))
        h = np.hypot(T[:, 0] - p[:, c, 0], T[:, 2] - p[:, c, 2])
        desce = np.maximum(desce, p[:, c, 1] - (T[:, 1] + np.sqrt(np.maximum(L * L - h * h, 0))))
    if desce.max() > 0:
        largo = max(2, n // 10)
        desce = np.max([np.roll(desce, k) for k in range(-largo, largo + 1)], 0)
        desce = np.mean([np.roll(desce, k) for k in range(-largo, largo + 1)], 0)
        quad[:, 1] -= desce
        G, p = _globais(loc, quad, J)
    for f, T in alvo.items():
        c = f - 2
        q, j, t0 = p[:, c], p[:, c + 1], p[:, f]
        a, b = np.linalg.norm(J[c + 1] - J[c]), np.linalg.norm(J[f] - J[c + 1])
        e = T - q
        d = np.clip(np.linalg.norm(e, axis=1, keepdims=True), abs(a - b) + .02, (a + b) * .998)
        e = _unit(e)
        w0 = _unit(t0 - q)
        polo = (j - q) - w0 * ((j - q) * w0).sum(1, keepdims=True) + 0.04 * _gira(G[:, c], np.array([0, 0, 1.0]))
        polo = _unit(polo - e * (polo * e).sum(1, keepdims=True))
        cs = np.clip((a * a + d * d - b * b) / (2 * a * d), -1, 1)
        u = e * cs + polo * np.sqrt(1 - cs * cs)
        coxa = _q_mul(_entre(_unit(j - q), u), G[:, c])
        canela = _q_mul(_entre(_unit(t0 - j), _unit(q + e * d - (q + u * a))), G[:, c + 1])
        loc[:, c] = _q_mul(_q_inv(G[:, PAI[c]]), coxa)
        loc[:, c + 1] = _q_mul(_q_inv(coxa), canela)
        loc[:, f] = _q_mul(_q_inv(canela), G[:, f])
    loc, quad = np.concatenate([loc, loc[:1]]), np.concatenate([quad, quad[:1]])
    for k in range(1, n + 1):  # sinal contínuo (no fim do ciclo pode sair trocado: é a mesma rotação)
        loc[k] *= np.where((loc[k] * loc[k - 1]).sum(1, keepdims=True) < 0, -1, 1)
    return loc, quad
