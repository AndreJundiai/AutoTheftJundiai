#!/usr/bin/env python3
"""
MÚSICAS ORIGINAIS DA RÁDIO (versão C++): compõe e grava cpp/data/radio/*.ogg.

Tudo é feito aqui, por conta: melodias sorteadas com semente fixa e regras de harmonia, instrumentos sintetizados. Nenhuma gravação, melodia
ou letra de terceiros. As falas do MC no funk são voz sintética (Kokoro-82M, Apache 2.0), a mesma dos moradores.

  v/bin/pip install numpy soundfile            # + kokoro-onnx, só para o MC
  v/bin/python tools/radio/compor.py [pasta-dos-modelos-de-voz] [nome ...]      # nome pode terminar em *, ex.: 'noticia_*'
"""
import json, os, sys
import numpy as np
RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
SAIDA = os.path.join(RAIZ, 'cpp/data/radio')
SR = 32000
MAIOR, MENOR = [0, 2, 4, 5, 7, 9, 11], [0, 2, 3, 5, 7, 8, 10]
_cache = {}


def hz(m): return 440.0 * 2 ** ((m - 69) / 12)
def tempo(n): return np.arange(n) / SR
def passa(x, baixo=0, alto=SR / 2, ordem=3):
    """Filtro suave por FFT: deixa passar de `baixo` a `alto` Hz."""
    F = np.fft.rfft(x); f = np.fft.rfftfreq(len(x), 1 / SR) + 1e-6
    g = 1 / np.sqrt(1 + (f / alto) ** (2 * ordem))
    if baixo: g = g / np.sqrt(1 + (baixo / f) ** (2 * ordem))
    return np.fft.irfft(F * g, len(x))
def ruido(n, s=1): return np.random.RandomState(s).uniform(-1, 1, n)
def env(n, a=0.005, r=0.05):
    e = np.ones(n); na, nr = min(n, int(a * SR) + 1), min(n, int(r * SR) + 1)
    e[:na] *= np.linspace(0, 1, na); e[-nr:] *= np.linspace(1, 0, nr); return e
def guarda(f):
    def g(*a, **k):
        c = (f.__name__,) + a + tuple(sorted(k.items()))
        if c not in _cache: _cache[c] = f(*a, **k)
        return _cache[c]
    return g


# ---------------------------------------------------------------- instrumentos
@guarda
def corda(m, d, brilho=1.0, dura=1.0):
    """Corda dedilhada: harmônicos que morrem cada um no seu tempo (violão, viola, piano elétrico conforme o brilho)."""
    n = int(d * SR); t = tempo(n); f = hz(m); y = np.zeros(n)
    for k in range(1, 26):
        fk = f * k * np.sqrt(1 + 0.00012 * k * k)
        if fk > SR * 0.45: break
        y += abs(np.sin(np.pi * k * 0.17)) / k ** (1.35 - 0.35 * brilho) * np.exp(-t * (1.3 + 0.55 * k ** 1.15) / dura) * np.sin(2 * np.pi * fk * t + k)
    return y * env(n, 0.002, 0.04) * 0.9
@guarda
def piano(m, d):
    n = int((d + 0.35) * SR); t = tempo(n); f = hz(m); y = np.zeros(n)
    for k in range(1, 16):
        fk = f * k * np.sqrt(1 + 0.0004 * k * k)
        if fk > SR * 0.45: break
        y += (1 / k ** 1.5) * np.exp(-t * (0.9 + 0.4 * k) * (0.6 + m / 110)) * (np.sin(2 * np.pi * fk * t) + 0.6 * np.sin(2 * np.pi * fk * 1.0009 * t + 1))
    return y * env(n, 0.003, 0.3) * 0.5
@guarda
def sanfona(m, d):
    n = int(d * SR); t = tempo(n); y = np.zeros(n)
    for f, g in ((hz(m), 1), (hz(m) * 1.004, 0.8), (hz(m + 12), 0.35)):
        for k in range(1, 20):
            if f * k > SR * 0.42: break
            y += g * (1 if k % 2 else 0.55) / k ** 1.15 * np.sin(2 * np.pi * f * k * t + k * 0.7)
    fole = 0.85 + 0.15 * np.sin(2 * np.pi * 5.1 * t)
    return y * fole * env(n, 0.03, 0.06) * 0.22
@guarda
def orgao(m, d):
    n = int(d * SR); t = tempo(n); f = hz(m)
    y = sum(g * np.sin(2 * np.pi * f * h * t + 0.35 * np.sin(2 * np.pi * 6.2 * t)) for h, g in ((0.5, .5), (1, 1), (1.5, .35), (2, .5), (3, .22), (4, .2)))
    return y * env(n, 0.02, 0.08) * 0.3
@guarda
def coro(m, d, vogal='a'):
    """Vozes em 'ah'/'ô' por formantes: quatro cantores levemente desafinados."""
    n = int(d * SR); t = tempo(n); y = np.zeros(n); R = np.random.RandomState(m)
    form = ((750, 90, 1), (1180, 110, .6), (2600, 170, .3)) if vogal == 'a' else ((430, 80, 1), (820, 90, .5), (2500, 170, .16))
    for _ in range(4):
        f = hz(m) * (1 + R.uniform(-.004, .004)); vib = 0.0045 * np.sin(2 * np.pi * R.uniform(4.8, 5.8) * t + R.uniform(0, 6)) * np.minimum(1, t / 0.5); ph = 2 * np.pi * np.cumsum(f * (1 + vib)) / SR
        for k in range(1, 30):
            if f * k > 3800: break
            y += sum(g / (1 + ((f * k - c) / b) ** 2) for c, b, g in form) * np.sin(k * ph + R.uniform(0, 6)) + 0.12 / k * np.sin(k * ph)
    return y * env(n, 0.09, 0.14) * 0.16
@guarda
def cama(m, d):
    n = int(d * SR); t = tempo(n); y = np.zeros(n)
    for det in (-.006, 0, .006):
        f = hz(m) * (1 + det)
        for k in range(1, 9): y += np.sin(2 * np.pi * f * k * t + k * det * 900) / k ** 1.8
    return y * env(n, 0.35, 0.4) * 0.12
@guarda
def baixo(m, d, sujo=0.0):
    n = int(d * SR); t = tempo(n); f = hz(m); y = sum(np.sin(2 * np.pi * f * k * t) / k ** 1.6 * np.exp(-t * 0.8 * k) for k in range(1, 9))
    if sujo: y = np.tanh(y * (1 + sujo * 3))
    return y * env(n, 0.006, 0.04) * 0.6
@guarda
def grave808(m, d):
    n = int(d * SR); t = tempo(n); f = hz(m) * (1 + 1.6 * np.exp(-t * 38)); return np.tanh(1.7 * np.sin(2 * np.pi * np.cumsum(f) / SR)) * np.exp(-t * 2.6) * env(n, 0.002, 0.05) * 0.85
def guitarra(ms, d, abafada=False):
    """Acorde de quinta com distorção de verdade: soma as cordas e satura junto."""
    c = ('gt', tuple(ms), round(d, 4), abafada)
    if c not in _cache:
        y = sum(corda(m, d, 1.0, 0.22 if abafada else 2.4) for m in ms); y = np.tanh(y * 7); y = passa(y, 90, 3600, 2); _cache[c] = y * env(len(y), 0.002, 0.03) * 0.34
    return _cache[c]
@guarda
def solo(m, d):
    n = int(d * SR); t = tempo(n); vib = 0.006 * np.sin(2 * np.pi * 5.6 * t) * np.clip((t - 0.18) * 4, 0, 1); ph = 2 * np.pi * np.cumsum(hz(m) * (1 + vib - 0.03 * np.exp(-t * 40))) / SR
    y = np.tanh(3.2 * sum(np.sin(k * ph) / k for k in range(1, 9)) * (0.55 + 0.45 * np.exp(-t * 1.4))); return passa(y, 180, 3200, 2) * env(n, 0.006, 0.05) * 0.26
@guarda
def assobio(m, d):
    n = int(d * SR); t = tempo(n); ph = 2 * np.pi * np.cumsum(hz(m) * (1 + 0.006 * np.sin(2 * np.pi * 5.5 * t))) / SR; q = np.where(np.sin(ph) > 0, 1.0, -1.0); return passa(0.5 * q + 0.5 * np.sin(ph), 100, 4200) * np.exp(-t * 2.2) * env(n, 0.004, 0.03) * 0.3
@guarda
def bumbo(forte=1.0):
    n = int(.32 * SR); t = tempo(n); return (np.sin(2 * np.pi * (46 * t + 5.2 * (1 - np.exp(-t * 34)))) * np.exp(-t * 11) + 0.25 * ruido(n, 3) * np.exp(-t * 260)) * 0.95 * forte
@guarda
def caixa():
    n = int(.24 * SR); t = tempo(n); return (passa(ruido(n, 4), 1200, 9000) * np.exp(-t * 19) * 1.1 + 0.6 * np.sin(2 * np.pi * 188 * t) * np.exp(-t * 26)) * 0.62
@guarda
def palma():
    n = int(.22 * SR); t = tempo(n); e = np.exp(-t * 24) + sum(0.8 * np.exp(-np.abs(t - x) * 420) for x in (0.0, .011, .023)); return passa(ruido(n, 5), 900, 5200) * e * 0.62
@guarda
def chimbal(aberto=False):
    n = int((.26 if aberto else .06) * SR); t = tempo(n); return passa(ruido(n, 6), 6500) * np.exp(-t * (11 if aberto else 75)) * 0.34
@guarda
def atabaque(alto=True):
    n = int(.2 * SR); t = tempo(n); f = 330 if alto else 205; return np.sin(2 * np.pi * (f * t + 1.1 * (1 - np.exp(-t * 60)))) * np.exp(-t * (20 if alto else 15)) * 0.72
@guarda
def prato():
    n = int(1.6 * SR); t = tempo(n); return passa(ruido(n, 8), 3500) * np.exp(-t * 2.6) * 0.34
@guarda
def pandeiro():
    n = int(.09 * SR); t = tempo(n); return passa(ruido(n, 9), 5000, 12000) * np.exp(-t * 42) * 0.3


# ---------------------------------------------------------------- partitura
class Fita:
    """Trilha de áudio com compasso: cada canal (bus) tem volume e eco próprios."""
    def __init__(s, bpm, compassos, tom, escala, seis=False):
        s.p = 60 / bpm / 4; s.barra = 12 if seis else 16; s.tom, s.esc = tom, escala; s.n = int((compassos * s.barra * s.p + 2.2) * SR); s.b = {}
    def poe(s, bus, passo, y, g=1.0, atraso=0.0):
        i = int((passo * s.p + atraso) * SR); x = s.b.setdefault(bus, np.zeros(s.n)); k = min(len(y), s.n - i)
        if k > 0 and i >= 0: x[i:i + k] += y[:k] * g
    def grau(s, g, oit=0): return s.tom + 12 * (oit + g // 7) + s.esc[g % 7]
    def acorde(s, g, oit=0, sete=False): return [s.grau(g + k, oit) for k in ((0, 2, 4, 6) if sete else (0, 2, 4))]
    def fecha(s, vol, eco={}, bombeia=None):
        out = np.zeros(s.n)
        for k, x in s.b.items():
            if k in eco:  # sala: quatro repetições curtas e abafadas
                e = np.zeros(s.n)
                for d, g in ((.031, .42), (.047, .36), (.071, .30), (.113, .24), (.167, .17), (.239, .12), (.337, .08)): q = int(d * SR); e[q:] += x[:-q] * g
                x = x + passa(e, 200, 3400, 1) * eco[k]
            if bombeia and k in bombeia: x = x * s.duck
            out += x * vol.get(k, 1)
        out = out + 1.1 * passa(out, 2200, 15000, 1)  # brilho: caixinha de celular come os agudos
        out = passa(out, 38, 15000, 2); out = np.tanh(out / np.percentile(np.abs(out), 99.7) * 1.05) * 0.86
        q = int(1.8 * SR); out[-q:] *= np.linspace(1, 0, q) ** 1.5; return out


def melodia(R, f, prog, tessitura=(0, 9)):
    """Frase de 4 compassos AABA': notas do acorde nos tempos fortes, passo a passo nos fracos. Devolve [(passo, grau, duração)]."""
    ritmos16 = [[0, 4, 6, 8, 12], [0, 3, 6, 8, 11, 14], [0, 2, 4, 8, 10, 12], [0, 6, 8, 14], [2, 4, 6, 8, 12, 14], [0, 4, 7, 8, 12]]; ritmos12 = [[0, 4, 6, 8], [0, 2, 4, 8], [0, 6, 8, 10], [0, 4, 8]]
    rit = ritmos12 if f.barra == 12 else ritmos16; A, B = rit[R.randint(len(rit))], rit[R.randint(len(rit))]; out, g = [], int(R.randint(2, 6)); passos = [int(x) for x in R.choice([-2, -1, -1, 1, 1, 2], 64)]
    for c in range(4):
        r = B if c == 2 else A; raiz = prog[c % len(prog)]
        for i, q in enumerate(r):
            if q % 8 == 0:
                alvo = [raiz % 7 + k + 7 * o for k in (0, 2, 4) for o in (-1, 0, 1)]; alvo = [a for a in alvo if tessitura[0] <= a <= tessitura[1]] or [4]; g = min(alvo, key=lambda a: abs(a - g) + 0.1 * (a % 3))
            else: g = int(np.clip(g + passos[(i + (8 if c == 2 else 0)) % 64], *tessitura))
            fim = r[i + 1] if i + 1 < len(r) else f.barra; out.append((c * f.barra + q, g, fim - q))
        if c == 3: out[-1] = (out[-1][0], raiz % 7 if raiz % 7 <= tessitura[1] else 0, out[-1][2])
    return out


FORMA = ['intro', 'verso', 'verso', 'refrao', 'refrao', 'verso', 'ponte', 'refrao', 'refrao', 'fim']  # partes de 4 compassos


def funk(seed, bpm, tom, prog, mc, falas=()):
    R = np.random.RandomState(seed); f = Fita(bpm, 40, tom, MENOR); mel, mel2 = melodia(R, f, prog, (0, 7)), melodia(R, f, prog, (2, 9)); fala = 0
    for parte, nome in enumerate(FORMA):
        for c in range(4):
            b = (parte * 4 + c) * 16; raiz = prog[c % len(prog)]; cheio = nome in ('refrao', 'verso')
            if nome != 'fim' or c < 2:
                for q in (0, 8, 11) if nome != 'ponte' else (0, 11): f.poe('bat', b + q, bumbo()); f.poe('grave', b + q, grave808(f.grau(raiz, -2), 3 * f.p * 1.6))
                for q, a in ((3, 1), (6, 1), (10, 0), (12, 1), (14, 1)): f.poe('bat', b + q, atabaque(bool(a)), 0.9)
                if cheio:
                    for q in (3, 6, 12): f.poe('bat', b + q, palma(), 0.85)
                    for q in range(0, 16, 2): f.poe('bat', b + q, chimbal(), 0.55 if q % 4 else 0.8)
                if c == 3 and nome != 'fim':
                    for q in (12, 13, 14, 15): f.poe('bat', b + q, caixa(), 0.35 + 0.12 * (q - 12))
        b = parte * 64
        if nome in ('intro', 'refrao', 'ponte'):
            for q, g, d in mel: f.poe('lead', b + q, assobio(f.grau(g, 1), min(d, 5) * f.p), 0.9)
        if nome == 'refrao':
            for q, g, d in mel: f.poe('lead', b + q, assobio(f.grau(g, 0), min(d, 4) * f.p), 0.5)
        if nome == 'verso':
            for q, g, d in mel2:
                if q % 32 < 16: f.poe('lead', b + q, corda(f.grau(g, 1), 0.35, 1.0, 0.4), 0.5)
        if falas and nome in ('intro', 'verso', 'refrao'):
            for c in (0, 2): y = mc(falas[fala % len(falas)]); f.poe('mc', b + c * 16 + (0 if nome != 'intro' else 8), y, 1.0); fala += 1
    return f.fecha({'bat': 1, 'grave': 0.75, 'lead': 0.55, 'mc': 1.5}, {'lead': 0.5, 'mc': 0.35})


def sertanejo(seed, bpm, tom, prog, seis=False, moda=False):
    R = np.random.RandomState(seed); f = Fita(bpm, 40, tom, MAIOR, seis); A, B = melodia(R, f, prog, (2, 9)), melodia(R, f, prog[::-1] if len(prog) == 4 else prog, (4, 11)); bar = f.barra
    for parte, nome in enumerate(FORMA):
        for c in range(4):
            b = (parte * 4 + c) * bar; raiz = prog[c % len(prog)] if nome != 'refrao' else prog[::-1][c % len(prog)]
            if nome == 'fim' and c == 3: raiz = 0
            ac = f.acorde(raiz, 0)
            if not moda and nome != 'intro':
                for k, q in enumerate(range(0, bar, 4)): f.poe('baixo', b + q, baixo(f.grau(raiz + (4 if k % 2 else 0), -2), 3.4 * f.p))
                for q in range(0, bar, 4): f.poe('bat', b + q, bumbo(), 0.62 if q % 8 == 0 else 0.3); f.poe('bat', b + q + 2, pandeiro(), 1.1)
                if nome == 'refrao':
                    for q in range(4, bar, 8): f.poe('bat', b + q, caixa(), 0.42)
                    for q in range(0, bar, 2): f.poe('bat', b + q, chimbal(), 0.4)
            for q, baixa in ([(0, 1), (4, 0), (6, 1), (8, 0), (10, 1), (12, 0), (14, 1)] if bar == 16 else [(0, 1), (4, 0), (6, 1), (8, 0)]):  # batida de violão
                if moda and q % 4: continue
                for i, m in enumerate(ac + [ac[0] + 12, ac[1] + 12] if baixa else (ac + [ac[0] + 12])[::-1]): f.poe('violao', b + q, corda(m, 0.55, 0.5, 0.7), 0.34 if q % 8 == 0 else 0.22, i * 0.011)
        frase = B if nome == 'refrao' else A; b = parte * 4 * bar
        for q, g, d in frase:
            dur = max(0.16, d * f.p * 0.96); tercas = (g, g + 2)  # dupla em terças: a marca do gênero
            if nome in ('intro', 'ponte') and not moda:
                for x in tercas: f.poe('sanfona', b + q, sanfona(f.grau(x, 1), dur))
            elif nome == 'refrao' and not moda:
                for x in tercas: f.poe('voz', b + q, coro(f.grau(x, 0), dur, 'o'))
                f.poe('sanfona', b + q, sanfona(f.grau(g, 1), dur), 0.35)
            elif nome != 'fim' or q < 2 * bar:
                for x in tercas: f.poe('viola', b + q, corda(f.grau(x, 1), max(0.5, dur * 1.3), 1.0, 1.0), 0.8); f.poe('viola', b + q, corda(f.grau(x, 0), max(0.5, dur * 1.3), 1.0, 1.0), 0.35, 0.008)
    return f.fecha({'violao': 0.9, 'viola': 0.8, 'sanfona': 1.0, 'baixo': 0.7, 'bat': 0.8, 'voz': 0.95}, {'viola': 0.5, 'sanfona': 0.5, 'voz': 0.8})


def rock(seed, bpm, tom, prog, meio=False):
    R = np.random.RandomState(seed); f = Fita(bpm, 40, tom, MENOR); A, B = melodia(R, f, prog, (0, 7)), melodia(R, f, prog, (4, 11)); riff = sorted(R.choice(range(1, 16), 6, replace=False)); graus = R.choice([0, 0, 0, 2, 3, 4, 6], 7)
    for parte, nome in enumerate(FORMA):
        for c in range(4):
            b = (parte * 4 + c) * 16; raiz = prog[c % len(prog)]; r = f.grau(raiz, -1); r = r - 12 if r > f.tom - 4 else r
            if nome == 'fim' and c >= 2:
                if c == 2: f.poe('gt', b, guitarra((f.tom - 12, f.tom - 5, f.tom), 2.4)); f.poe('bat', b, prato(), 1.2); f.poe('bat', b, bumbo())
                continue
            if nome in ('intro', 'verso', 'ponte'):
                for i, q in enumerate([0] + riff):
                    m = f.grau(int(graus[i]), -1) if nome != 'verso' else r
                    f.poe('gt', b + q, guitarra((m, m + 7), f.p * (1.8 if nome == 'verso' else 2.4), nome == 'verso'))
            else:
                for q in (0, 6, 8, 14): f.poe('gt', b + q, guitarra((r, r + 7, r + 12), f.p * (5.8 if q in (0, 8) else 1.9)))
            for q in range(0, 16, 2): f.poe('baixo', b + q, baixo(r - 12 if r > 34 else r, f.p * 1.8, 0.8))
            if nome != 'intro' or c > 1:
                for q in ((0, 10) if meio else (0, 6, 8)): f.poe('bat', b + q, bumbo())
                for q in ((8,) if meio else (4, 12)): f.poe('bat', b + q, caixa(), 1.1)
                for q in range(0, 16, 2): f.poe('bat', b + q, chimbal(nome == 'refrao'), 0.55)
                if c == 0 and nome in ('refrao', 'verso'): f.poe('bat', b, prato())
                if c == 3:
                    for q in (12, 13, 14, 15): f.poe('bat', b + q, caixa(), 0.8)
        b = parte * 64
        if nome in ('refrao', 'ponte'):
            for q, g, d in (B if nome == 'refrao' else A): f.poe('solo', b + q, solo(f.grau(g, 1), d * f.p * 0.97))
        elif nome == 'verso':
            for q, g, d in A: f.poe('voz', b + q, coro(f.grau(g, 0), d * f.p * 0.9, 'o'))
    return f.fecha({'gt': 0.8, 'baixo': 0.6, 'bat': 1.0, 'solo': 0.9, 'voz': 0.8}, {'solo': 0.7, 'voz': 0.5, 'gt': 0.2})


def gospel(seed, bpm, tom, prog, seis=False, forte=True):
    R = np.random.RandomState(seed); f = Fita(bpm, 40, tom, MAIOR, seis); A, B = melodia(R, f, prog, (0, 6)), melodia(R, f, prog, (3, 9)); bar = f.barra
    for parte, nome in enumerate(FORMA):
        alto = nome == 'refrao'
        for c in range(4):
            b = (parte * 4 + c) * bar; raiz = prog[c % len(prog)] if nome != 'fim' or c < 3 else 0; ac = f.acorde(raiz, 0, sete=c % 2 == 1)
            for m in ac: f.poe('cama', b, cama(m, bar * f.p + 0.4))
            arp = [ac[0] - 12, ac[1], ac[2], ac[0] + 12]
            for i, q in enumerate(range(0, bar, 2 if alto else 4)): f.poe('piano', b + q, piano(arp[i % 4], 3.5 * f.p), 0.8 if q % 8 == 0 else 0.55)
            for m in ac[:3]: f.poe('piano', b, piano(m, bar * f.p * 0.9), 0.55)
            f.poe('baixo', b, baixo(f.grau(raiz, -2), bar * f.p * 0.55)); f.poe('baixo', b + bar * 5 // 8, baixo(f.grau(raiz, -2), bar * f.p * 0.33), 0.8)
            if alto or nome == 'ponte':
                for m in ac[:3]: f.poe('orgao', b, orgao(m, bar * f.p), 0.5)
            if forte and nome not in ('intro', 'fim') and (parte > 1):
                f.poe('bat', b, bumbo(), 0.8); f.poe('bat', b + bar * 5 // 8, bumbo(), 0.55); f.poe('bat', b + bar // 2, caixa(), 0.62 if alto else 0.35)
                for q in range(0, bar, 2): f.poe('bat', b + q, chimbal(), 0.3)
                if alto and c == 0: f.poe('bat', b, prato(), 0.7)
        b = parte * 4 * bar
        for q, g, d in (B if alto else A):
            dur = d * f.p * 0.98
            if alto:
                for x, v in ((g, 1), (g - 2, 0.7), (g - 5, 0.5)): f.poe('coro', b + q, coro(f.grau(x, 0), dur, 'a'), v)
            elif nome == 'verso': f.poe('coro', b + q, coro(f.grau(g, 0), dur, 'o'), 0.8)
            elif nome != 'fim' or q < 2 * bar: f.poe('piano', b + q, piano(f.grau(g, 1), dur), 0.7)
    return f.fecha({'cama': 0.7, 'piano': 0.8, 'orgao': 0.5, 'baixo': 0.55, 'bat': 0.7, 'coro': 1.0}, {'coro': 1.2, 'piano': 0.6, 'bat': 0.3})


def samba(seed, bpm, tom, prog, manso=False):
    """Samba (e MPB, quando `manso`): violão na síncope, surdo no segundo tempo, tamborim e pandeiro; piano ou cavaquinho na melodia."""
    R = np.random.RandomState(seed); f = Fita(bpm, 40, tom, MAIOR); A, B = melodia(R, f, prog, (0, 7)), melodia(R, f, prog[::-1], (3, 10))
    for parte, nome in enumerate(FORMA):
        cheio = nome == 'refrao'
        for c in range(4):
            b = (parte * 4 + c) * 16; raiz = (prog[::-1] if cheio else prog)[c % len(prog)] if nome != 'fim' or c < 3 else 0; ac = f.acorde(raiz, 0, sete=True)
            for q in (0, 3, 6, 10, 13) if not manso else (0, 3, 7, 10):  # a mão direita do violão: baixo e acorde fora do tempo
                for i, m in enumerate(ac): f.poe('violao', b + q, corda(m, 0.42 if not manso else 0.7, 0.45, 0.6), 0.32 if q else 0.24, i * 0.007)
            for q, g in ((0, 0), (6, 0), (8, 4), (14, 4)): f.poe('baixo', b + q, baixo(f.grau(raiz + g, -2), 1.9 * f.p), 0.9 if q in (0, 8) else 0.55)
            if nome == 'fim' and c == 3: continue
            for q in range(0, 16, 1 if not manso else 2): f.poe('bat', b + q, pandeiro(), 1.0 if q % 4 == 3 else 0.45)
            if nome != 'intro' or c > 1:
                f.poe('bat', b + 8, bumbo(), 0.85 if not manso else 0.5); f.poe('bat', b, bumbo(), 0.32)
                if not manso:
                    for q in (0, 2, 5, 7, 9, 12, 14): f.poe('bat', b + q, atabaque(q % 5 != 0), 0.42 if cheio else 0.28)
                if cheio and c == 3:
                    for q in (10, 12, 14, 15): f.poe('bat', b + q, caixa(), 0.4)
        b = parte * 64
        for q, g, d in (B if cheio else A):
            dur = max(0.2, d * f.p * 0.95)
            if cheio:
                f.poe('voz', b + q, coro(f.grau(g, 0), dur, 'a'));
                if not manso: f.poe('cavaco', b + q, corda(f.grau(g, 1), 0.35, 1.0, 0.45), 0.6)
            elif nome in ('intro', 'ponte'): f.poe('piano' if manso else 'cavaco', b + q, piano(f.grau(g, 1), dur) if manso else corda(f.grau(g, 1), max(0.3, dur), 1.0, 0.6))
            elif nome == 'verso': f.poe('voz', b + q, coro(f.grau(g, 0), dur, 'o'), 0.75)
            elif q < 32: f.poe('piano', b + q, piano(f.grau(g, 1), dur), 0.8)
    return f.fecha({'violao': 0.9, 'baixo': 0.6, 'bat': 0.75, 'voz': 0.95, 'cavaco': 0.8, 'piano': 0.8}, {'voz': 0.8, 'piano': 0.5, 'cavaco': 0.4})


def noticias():
    """Trilha de fundo do jornal da rádio: pulsa sem atrapalhar a voz."""
    f = Fita(112, 24, 57, MENOR)
    for c in range(24):
        b = c * 16; raiz = [0, 5, 2, 6][c // 2 % 4]
        for q in range(0, 16, 2): f.poe('pulso', b + q, corda(f.grau(raiz + [0, 4, 7, 4][q // 2 % 4], 0), 0.3, 0.9, 0.35), 0.7)
        for m in f.acorde(raiz, 0): f.poe('cama', b, cama(m, 16 * f.p + 0.3))
        for q in (0, 8): f.poe('bat', b + q, bumbo(), 0.5)
        for q in range(2, 16, 4): f.poe('bat', b + q, chimbal(), 0.6)
        f.poe('baixo', b, baixo(f.grau(raiz, -2), 0.9))
    return f.fecha({'pulso': 0.6, 'cama': 0.9, 'bat': 0.7, 'baixo': 0.6}, {'pulso': 0.6})


def vinheta(estilo):
    """Quatro compassos curtos para o locutor falar o nome da rádio em cima."""
    f = Fita({'funk': 130, 'sertanejo': 104, 'rock': 138, 'gospel': 84, 'samba': 100, 'noticias': 120}[estilo], 2, {'funk': 57, 'sertanejo': 60, 'rock': 52, 'gospel': 60, 'samba': 62, 'noticias': 57}[estilo], MENOR if estilo in ('funk', 'rock', 'noticias') else MAIOR)
    subida = [0, 2, 4, 7, 9, 7, 4, 7]
    for i, g in enumerate(subida):
        q = i * 2; m = f.grau(g, 0)
        if estilo == 'funk': f.poe('a', q, assobio(m + 12, 2 * f.p))
        elif estilo == 'sertanejo': f.poe('a', q, sanfona(m, 2 * f.p)); f.poe('a', q, sanfona(f.grau(g + 2, 0), 2 * f.p), 0.8)
        elif estilo == 'rock': f.poe('a', q, guitarra((m - 12, m - 5), 2 * f.p))
        elif estilo == 'gospel': f.poe('a', q, piano(m, 4 * f.p))
        elif estilo == 'samba': f.poe('a', q, corda(m + 12, 0.4, 1.0, 0.5)); f.poe('b', q, pandeiro(), 1.2); f.poe('b', q + 1, atabaque(i % 2 == 0), 0.5)
        else: f.poe('a', q, corda(m + 12, 0.4, 1.0, 0.6))
    for q in (0, 4, 8, 12, 16): f.poe('b', q, bumbo())
    for q in (4, 12): f.poe('b', q, caixa() if estilo != 'funk' else palma())
    f.poe('b', 16, prato())
    for m in f.acorde(0, 0): f.poe('a', 16, {'rock': lambda m: guitarra((m - 12, m - 5), 1.6), 'gospel': lambda m: coro(m, 2.0), 'sertanejo': lambda m: sanfona(m, 1.6)}.get(estilo, lambda m: cama(m, 1.8))(m), 0.8)
    return f.fecha({'a': 1, 'b': 0.8}, {'a': 0.5})


def shopping():
    """Música de corredor de shopping: violão e piano mansos, baixa, para tocar em volta sem fim."""
    f = Fita(92, 24, 60, MAIOR); R = np.random.RandomState(92); prog = [0, 5, 3, 4]
    for c in range(24):
        b = c * 16; raiz = prog[c // 2 % 4]; notas = f.acorde(raiz, 0, True)
        for i, q in enumerate((0, 3, 6, 10, 12)): f.poe('viola', b + q, corda(notas[i % 4], 0.8, 0.55, 0.8), 0.6 + 0.2 * (q == 0))
        for q in (0, 6, 8, 14): f.poe('baixo', b + q, baixo(f.grau(raiz, -2) + (7 if q in (6, 14) else 0), 0.45), 0.7)
        for q in range(0, 16, 2): f.poe('bat', b + q, chimbal(), 0.35 + 0.2 * (q % 4 == 0))
        for m in notas[:3]: f.poe('cama', b, cama(m, 16 * f.p + 0.3), 0.6)
        if c % 4 != 3:
            for q in (2, 5, 8, 11):
                if R.rand() < 0.62: f.poe('piano', b + q, piano(notas[R.randint(4)] + 12, 0.9), 0.5)
    return f.fecha({'viola': 0.8, 'baixo': 0.5, 'bat': 0.25, 'cama': 0.5, 'piano': 0.55}, {'piano': 0.3, 'viola': 0.15})


def alto_falante(voz):
    """Aviso do shopping: duas notas de campainha e a voz com o eco do corredor."""
    sino = np.zeros(int(1.5 * SR))
    for i, m in enumerate((76, 72)):
        n = int(1.0 * SR); k = int(i * 0.42 * SR); sino[k:k + n] += np.sin(2 * np.pi * hz(m) * tempo(n)) * np.exp(-3.2 * tempo(n)) * 0.28
    y = np.concatenate([sino, passa(voz, 250, 5200), np.zeros(int(0.7 * SR))])
    for d, g in ((0.083, 0.26), (0.171, 0.15), (0.29, 0.08)): k = int(d * SR); y[k:] += y[:-k].copy() * g
    return np.tanh(y) * 0.8


def mistura(voz, fundo, dur=None, sobe=0.10):
    """Voz por cima da trilha: o fundo abaixa enquanto se fala. `dur` fixa o tamanho (notícias)."""
    n = int(dur * SR) if dur else max(len(voz) + int(0.9 * SR), 0); ini = int(0.35 * SR); f = np.resize(fundo[: max(1, len(fundo) - 2 * SR)], n) if len(fundo) < n + 2 * SR else fundo[:n].copy(); y = np.zeros(n); k = min(len(voz), n - ini); y[ini:ini + k] = voz[:k]
    f = f * sobe / max(1e-4, np.sqrt((f ** 2).mean())) * 0.55; q = int(0.5 * SR); f[:q] *= np.linspace(0, 1, q); f[-q:] *= np.linspace(1, 0, q); return np.tanh((y + f) * 1.15) * 0.86


def locucoes(pasta):
    """Locutor: slogan por cima da vinheta, falas entre as músicas e cada notícia com a trilha do jornal."""
    from kokoro_onnx import Kokoro
    k = Kokoro(os.path.join(pasta, 'kokoro-v1.0.onnx'), os.path.join(pasta, 'voices-v1.0.bin')); vozes = {'f': 'pf_dora', 'm': 'pm_alex', 's': 'pm_santa'}
    def diz(t, v):
        a, sr = k.create(t, voice=vozes[v], speed=1.08, lang='pt-br'); a = np.asarray(a, float).ravel(); f = np.nonzero(np.abs(a) > 0.012)[0]; a = a[max(0, f[0] - 400): f[-1] + 1200]; n = int(len(a) * SR / sr)
        a = passa(np.interp(np.arange(n) * sr / SR, np.arange(len(a)), a), 110, 9500); a = a + 0.5 * passa(a, 2500, 9500, 1); return np.tanh(a / np.sqrt((a ** 2).mean()) * 0.21) * 0.95
    out = {}; tudo = json.load(open(os.path.join(SAIDA, 'estacoes.json'), encoding='utf-8')); est = tudo['estacoes']; nt = json.load(open(os.path.join(SAIDA, 'noticias.json'), encoding='utf-8'))
    fundo = noticias()
    for e in est:
        out['slogan_' + e['id']] = lambda e=e: mistura(diz(e['slogan'], e['voz']), vinheta(e['id']), sobe=0.16)
        for i, t in enumerate(e['falas']): out['fala_%s%d' % (e['id'], i + 1)] = lambda e=e, t=t: mistura(diz(t, e['voz']), {'funk': lambda: vinheta('funk'), 'sertanejo': lambda: sertanejo(29, 92, 59, [0, 4, 4, 0], moda=True), 'rock': lambda: vinheta('rock'), 'gospel': lambda: gospel(41, 88, 57, [0, 5, 3, 4], seis=True, forte=False), 'samba': lambda: samba(21, 74, 60, [0, 3, 1, 4], manso=True)}[e['id']](), sobe=0.07)
    for i, a in enumerate(tudo.get('propagandas', [])): out['propaganda_%d' % (i + 1)] = lambda a=a, i=i: mistura(diz(a['texto'], a['voz']), [shopping, lambda: vinheta('samba'), lambda: vinheta('sertanejo')][i % 3](), sobe=0.09)
    todas = [('acao_' + c, t) for c, t in nt['acoes'].items()] + [('leve_%d' % (i + 1), t) for i, t in enumerate(nt['leves'])] + [('tempo_' + c, t) for c, t in nt['tempo'].items()]
    for i, (n, t) in enumerate(todas): out['noticia_' + n] = lambda t=t, i=i: mistura(diz(t, 'f' if i % 2 else 's'), fundo, dur=NOTICIA)
    ig = json.load(open(os.path.join(SAIDA, '..', 'igreja.json'), encoding='utf-8'))['falas'] # vozes do culto, sem trilha (a banda toca no jogo)
    for etapa, voz in (('chegada', 'f'), ('louvor', 'f'), ('oracao', 's'), ('palavra', 's'), ('fim', 's')):
        for i, t in enumerate(ig[etapa]): out['culto_%s_%d' % (etapa, i + 1)] = lambda t=t, voz=voz: diz(t, voz)
    for i, t in enumerate(json.load(open(os.path.join(SAIDA, '..', 'shoppings.json'), encoding='utf-8'))['falas']['som']): out['shopping_som_%d' % (i + 1)] = lambda t=t: alto_falante(diz(t, 'f'))
    return out


NOTICIA = 11.0  # s: todas as notícias têm o mesmo tamanho (o relógio da estação não depende do que aconteceu)
FALAS_MC = [["Retiro chegou!", "Joga a mão pro alto!", "Vai, vai, vai!", "Pega a visão!", "Hoje é dia de baile!", "Quem é de Jundiaí, faz barulho!"],
            ["É o trem da serra!", "Desce no batidão!", "Segura essa!", "Só alegria!", "Chama a vizinhança!", "Ninguém fica parado!"],
            ["Uva na mão, som no chão!", "Balança, balança!", "Olha o passinho!", "De novo!", "Mais alto!", "Geral no ritmo!"]]


def mcs(pasta):
    k = None
    def fala(t):
        nonlocal k
        if ('mc', t) in _cache: return _cache[('mc', t)]
        if k is None:
            from kokoro_onnx import Kokoro
            k = Kokoro(os.path.join(pasta, 'kokoro-v1.0.onnx'), os.path.join(pasta, 'voices-v1.0.bin'))
        a, sr = k.create(t, voice='pm_alex', speed=1.15, lang='pt-br'); a = np.asarray(a, float).ravel(); f = np.nonzero(np.abs(a) > 0.012)[0]; a = a[max(0, f[0] - 200): f[-1] + 800]
        n = int(len(a) * SR / sr); a = np.interp(np.arange(n) * sr / SR, np.arange(len(a)), a); a = passa(np.tanh(a / max(1e-4, np.sqrt((a ** 2).mean())) * 0.5), 160, 9000); _cache[('mc', t)] = a * 0.42; return _cache[('mc', t)]
    return fala


def main():
    pasta = sys.argv[1] if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]) else None; so = [a for a in sys.argv[1:] if a != pasta]; mc = mcs(pasta) if pasta else (lambda t: np.zeros(8))
    obras = {
        'funk1': lambda: funk(11, 130, 57, [0, 0, 5, 6], mc, FALAS_MC[0]), 'funk2': lambda: funk(23, 136, 54, [0, 3, 0, 4], mc, FALAS_MC[1]), 'funk3': lambda: funk(37, 128, 59, [0, 5, 3, 4], mc, FALAS_MC[2]),
        'sertanejo1': lambda: sertanejo(5, 112, 62, [0, 4, 5, 3]), 'sertanejo2': lambda: sertanejo(17, 118, 57, [0, 3, 4, 0], seis=True), 'sertanejo3': lambda: sertanejo(29, 92, 59, [0, 4, 4, 0], moda=True),
        'rock1': lambda: rock(3, 142, 52, [0, 5, 2, 6]), 'rock2': lambda: rock(13, 118, 50, [0, 6, 5, 4]), 'rock3': lambda: rock(31, 96, 52, [0, 3, 5, 6], meio=True),
        'gospel1': lambda: gospel(7, 76, 60, [0, 4, 5, 3]), 'gospel2': lambda: gospel(19, 100, 62, [3, 4, 0, 5]), 'gospel3': lambda: gospel(41, 88, 57, [0, 5, 3, 4], seis=True, forte=False),
        'samba1': lambda: samba(9, 100, 62, [0, 5, 1, 4]), 'samba2': lambda: samba(21, 74, 60, [0, 3, 1, 4], manso=True), 'samba3': lambda: samba(43, 108, 57, [0, 4, 5, 3]),
        'noticias': noticias, 'shopping': shopping, **{'vinheta_' + e: (lambda e=e: vinheta(e)) for e in ('funk', 'sertanejo', 'rock', 'gospel', 'samba', 'noticias')}}
    if pasta: obras.update(locucoes(pasta))
    import soundfile as sf
    os.makedirs(SAIDA, exist_ok=True)
    for nome, f in obras.items():
        if so and not any(nome == a or (a.endswith('*') and nome.startswith(a[:-1])) for a in so): continue
        y = f(); p = os.path.join(SAIDA, nome + '.ogg')
        with sf.SoundFile(p, 'w', SR, 1, format='OGG', subtype='VORBIS', compression_level=0.92) as a:
            for i in range(0, len(y), 16384): a.write(y[i:i + 16384].astype(np.float32))
        print('%-20s %5.1f s %5.0f KB  rms %.3f pico %.2f' % (nome, len(y) / SR, os.path.getsize(p) / 1024, np.sqrt((y ** 2).mean()), np.abs(y).max()), flush=True)


if __name__ == '__main__': main()
