#!/usr/bin/env python3
"""
TRILHA DO CINEMA: compõe as músicas de fundo e os efeitos dos filmes em cpp/data/cinema/*.ogg, com os instrumentos sintetizados de
tools/radio/compor.py. Tudo original: melodia sorteada com semente fixa, nenhuma gravação de terceiros.

  v/bin/python tools/cinema/trilha.py [nome ...]
"""
import os, sys
import numpy as np
AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(AQUI, '..', 'radio'))
import compor as c
from compor import Fita, MAIOR, MENOR, SR, melodia, passa, ruido, tempo, env
SAIDA = os.path.join(AQUI, '..', '..', 'cpp', 'data', 'cinema')


def volta(y, f, compassos):
    """Corta no fim do último compasso e soma a cauda no começo: o laço emenda sem clique."""
    n = int(compassos * f.barra * f.p * SR); r = y[:n].copy(); q = min(len(y) - n, n); r[:q] += y[n:n + q]; return r


def tensa():
    f = Fita(84, 8, 45, MENOR); R = np.random.RandomState(3)
    for b in range(8):
        raiz = [0, 0, 5, 4][b % 4]
        for q in range(0, 16, 2): f.poe('pulso', b * 16 + q, c.corda(f.grau(raiz, 0), 0.3, 0.2, 0.3), 0.8 if q % 8 == 0 else 0.45)
        for m in f.acorde(raiz, 1): f.poe('cama', b * 16, c.cama(m, 16 * f.p), 0.7)
        f.poe('grave', b * 16, c.baixo(f.grau(raiz, -1), 12 * f.p), 0.8)
        if b % 2: f.poe('sino', b * 16 + 10, c.piano(f.grau(int(R.randint(4, 9)), 2), 0.8), 0.5)
    return volta(f.fecha({'pulso': .6, 'cama': .7, 'grave': .8, 'sino': .6}, {'sino': .7, 'pulso': .3}), f, 8)


def comica():
    f = Fita(112, 8, 60, MAIOR); R = np.random.RandomState(11); prog = [0, 3, 4, 0]; mel = melodia(R, f, prog, (2, 9))
    for b in range(8):
        r = prog[b % 4]; f.poe('baixo', b * 16, c.baixo(f.grau(r, -2), 3 * f.p)); f.poe('baixo', b * 16 + 8, c.baixo(f.grau(r + 4, -2), 3 * f.p))
        for q in (4, 12):
            for m in f.acorde(r, 0): f.poe('violao', b * 16 + q, c.corda(m, 0.22, 0.6, 0.3), 0.5)
        for q in range(0, 16, 4): f.poe('bat', b * 16 + q + 2, c.pandeiro(), 0.9)
    for v in (0, 64):
        for q, g, d in mel: f.poe('assobio', v + q, c.assobio(f.grau(g, 1), min(d, 3) * f.p), 0.55 if v else 0.0) ; f.poe('piano', v + q, c.piano(f.grau(g, 1), min(d, 3) * f.p), 0.7)
    return volta(f.fecha({'baixo': .7, 'violao': .6, 'bat': .6, 'assobio': .5, 'piano': .7}, {'piano': .3}), f, 8)


def calma():
    f = Fita(72, 8, 55, MAIOR); R = np.random.RandomState(21); prog = [0, 5, 3, 4]; mel = melodia(R, f, prog, (2, 9))
    for b in range(8):
        r = prog[b % 4]; ac = f.acorde(r, 0) + [f.grau(r, 1)]
        for k, q in enumerate(range(0, 16, 2)): f.poe('violao', b * 16 + q, c.corda(ac[[0, 1, 2, 3, 2, 1, 2, 1][k]], 1.0, 0.4, 1.2), 0.5)
        f.poe('baixo', b * 16, c.baixo(f.grau(r, -1), 12 * f.p), 0.6)
        for m in f.acorde(r, 0): f.poe('cama', b * 16, c.cama(m, 16 * f.p), 0.4)
    for q, g, d in mel: f.poe('sanfona', 64 + q, c.sanfona(f.grau(g, 1), d * f.p * 0.95), 0.5)
    return volta(f.fecha({'violao': .8, 'baixo': .5, 'cama': .5, 'sanfona': .5}, {'violao': .4, 'sanfona': .5}), f, 8)


def heroi():
    f = Fita(132, 12, 50, MENOR); R = np.random.RandomState(8); prog = [0, 5, 2, 6]; mel = melodia(R, f, prog, (2, 9))
    for b in range(12):
        r = prog[b % 4]
        for q in (0, 6, 8): f.poe('bat', b * 16 + q, c.bumbo())
        for q in (4, 12): f.poe('bat', b * 16 + q, c.caixa())
        for q in range(0, 16, 2): f.poe('bat', b * 16 + q, c.chimbal(), 0.6); f.poe('grave', b * 16 + q, c.baixo(f.grau(r, -1), 1.8 * f.p, 0.4), 0.7)
        f.poe('guit', b * 16, c.guitarra([f.grau(r, 0), f.grau(r + 4, 0)], 14 * f.p), 0.8)
        for m in f.acorde(r, 1): f.poe('coro', b * 16, c.coro(m, 16 * f.p, 'o'), 0.5)
        if b % 4 == 0: f.poe('bat', b * 16, c.prato())
    for v in (0, 64, 128):
        for q, g, d in mel: f.poe('solo', v + q, c.orgao(f.grau(g, 1), d * f.p * 0.9), 0.7)
    return volta(f.fecha({'bat': .8, 'grave': .6, 'guit': .5, 'coro': .5, 'solo': .7}, {'solo': .4, 'coro': .5}), f, 12)


def festa():
    f = Fita(118, 12, 57, MAIOR); R = np.random.RandomState(30); prog = [0, 4, 3, 4]; mel = melodia(R, f, prog, (2, 10))
    for b in range(12):
        r = prog[b % 4]
        for q in (0, 6, 8, 14): f.poe('bat', b * 16 + q, c.bumbo(), 0.7)
        for q in (3, 6, 11, 14): f.poe('bat', b * 16 + q, c.atabaque(q % 2 == 0), 0.6)
        for q in range(0, 16, 2): f.poe('bat', b * 16 + q, c.pandeiro(), 0.9 if q % 4 else 0.5)
        f.poe('baixo', b * 16, c.baixo(f.grau(r, -1), 5 * f.p)); f.poe('baixo', b * 16 + 8, c.baixo(f.grau(r + 4, -2), 5 * f.p))
        for q in (2, 6, 10, 14):
            for m in f.acorde(r, 0): f.poe('violao', b * 16 + q, c.corda(m, 0.25, 0.8, 0.4), 0.4)
    for v in (0, 64, 128):
        for q, g, d in mel:
            for x in (g, g + 2): f.poe('sanfona', v + q, c.sanfona(f.grau(x, 1), d * f.p * 0.9), 0.8)
    return volta(f.fecha({'bat': .8, 'baixo': .7, 'violao': .6, 'sanfona': .7}, {'sanfona': .3}), f, 12)


def riso(semente):
    """Plateia rindo: umas vinte vozes inventadas por formantes, cada uma no seu tempo."""
    R = np.random.RandomState(semente); n = int(2.6 * SR); y = np.zeros(n)
    for _ in range(22):
        f0 = R.uniform(120, 340); t0 = R.uniform(0, .55); ritmo = R.uniform(4.4, 6.2); quantos = R.randint(4, 9); f1, f2 = R.uniform(620, 900), R.uniform(1100, 1700)
        for k in range(quantos):
            d = int(R.uniform(.09, .14) * SR); t = tempo(d); f = f0 * (1.15 - 0.05 * k) * (1 + .06 * np.sin(np.pi * t / t[-1])); ph = 2 * np.pi * np.cumsum(f) / SR
            s = sum(np.sin(h * ph) * (np.exp(-((h * f0 - f1) / 260) ** 2) + .6 * np.exp(-((h * f0 - f2) / 330) ** 2) + .03) for h in range(1, 14)) + .5 * passa(ruido(d, k + 1), 900, 3800)
            i = int((t0 + k / ritmo) * SR)
            if i + d < n: y[i:i + d] += s * np.hanning(d) * (1 - .08 * k) * R.uniform(.4, 1)
    e = np.zeros(n)
    for d, g in ((.029, .4), (.053, .32), (.097, .25), (.151, .16)): q = int(d * SR); e[q:] += y[:-q] * g
    y = y + e; return y / np.abs(y).max() * .7 * env(n, .02, .6)


def papel():
    n = int(.7 * SR); t = tempo(n); g = np.abs(np.sin(2 * np.pi * 5 * t)) ** 3 + .4 * (np.sin(2 * np.pi * 23 * t) > .6); return passa(ruido(n, 40), 1800, 9000) * g * env(n, .02, .3) * .5
def sino():
    n = int(1.4 * SR); t = tempo(n); return sum(g * np.sin(2 * np.pi * 988 * h * t) * np.exp(-t * (2.5 + h)) for h, g in ((1, 1), (2.76, .5), (5.4, .25))) * env(n, .002, .3) * .5
def maquina():
    n = int(2.2 * SR); t = tempo(n); bate = np.exp(-((t * 9) % 1) * 9); return (passa(ruido(n, 41), 500, 4200) * bate + .35 * np.sign(np.sin(2 * np.pi * 61 * t)) * .5) * env(n, .05, .4) * .6
def extintor():
    n = int(2.4 * SR); t = tempo(n); return passa(ruido(n, 42), 900, 8000) * (1 - np.exp(-t * 14)) * np.exp(-t * .9) * env(n, .01, .5) * .6


TUDO = dict(musica_tensa=tensa, musica_comica=comica, musica_calma=calma, musica_heroi=heroi, musica_festa=festa, riso1=lambda: riso(5), riso2=lambda: riso(9), papel=papel, sino=sino, maquina=maquina, extintor=extintor)
if __name__ == '__main__':
    import soundfile as sf
    for nome in sys.argv[1:] or TUDO:
        y = TUDO[nome](); a = os.path.join(SAIDA, nome + '.ogg'); y = y / max(1e-6, np.abs(y).max()) * .8
        with sf.SoundFile(a, 'w', SR, 1, format='OGG', subtype='VORBIS') as g:
            for i in range(0, len(y), SR): g.write(y[i:i + SR])
        print('%-14s %5.1f s %4d KB' % (nome, len(y) / SR, os.path.getsize(a) // 1024))
