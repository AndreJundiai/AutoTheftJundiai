#!/usr/bin/env python3
"""
VOZES DO JOGO (versão C++): gera cpp/data/fofoca/vozes.bin a partir das falas do jogo.

Motor: Kokoro-82M (pesos sob Apache 2.0) pelo pacote kokoro-onnx (MIT), rodando no computador de quem gera.
As vozes são sintéticas do próprio modelo: ninguém real é imitado. O jogo não precisa de internet nem do motor:
leva só o som pronto, em ADPCM de 4 bits a 16 kHz (decodificação barata, sem alocar).

  python3 -m venv v && v/bin/pip install kokoro-onnx
  # modelos: github.com/thewh1teagle/kokoro-onnx, release model-files-v1.0 (kokoro-v1.0.onnx e voices-v1.0.bin)
  v/bin/python tools/voz/gerar.py <pasta-dos-modelos> [--so-contar]

Arquivo: "ATJV", u32 versão, u32 taxa, u32 n; n × {u32 chave, u32 início, u32 amostras}, por chave crescente; blocos ADPCM.
Chave = FNV-1a de (letra da voz + texto). Falas que não mudaram são copiadas do arquivo anterior.
"""
import json, os, re, struct, sys
RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
SAIDA = os.path.join(RAIZ, 'cpp/data/fofoca/vozes.bin')
TAXA = 16000
VOZES = {'f': 'pf_dora', 'm': 'pm_alex', 's': 'pm_santa'}
PASSOS = [7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
AJUSTE = [-1,-1,-1,-1,2,4,6,8]


def chave(voz, texto):
    h = 2166136261
    for b in (voz + texto).encode('utf-8'):
        h = ((h ^ b) * 16777619) & 0xffffffff
    return h


def adpcm(x):
    """float mono -> IMA ADPCM (estado inicial zero, 2 amostras por byte, a primeira no nibble de baixo)."""
    prev = idx = 0
    out = bytearray((len(x) + 1) // 2)
    for i, s in enumerate(x):
        d = int(max(-1.0, min(1.0, float(s))) * 32767) - prev
        p = PASSOS[idx]
        c = 8 if d < 0 else 0
        d = abs(d)
        dif = p >> 3
        if d >= p: c |= 4; d -= p; dif += p
        if d >= p >> 1: c |= 2; d -= p >> 1; dif += p >> 1
        if d >= p >> 2: c |= 1; dif += p >> 2
        prev = max(-32768, min(32767, prev - dif if c & 8 else prev + dif))
        idx = max(0, min(88, idx + AJUSTE[c & 7]))
        out[i >> 1] |= c << (4 if i & 1 else 0)
    return bytes(out)


def gravar(k, v, t, ritmo=1.05):
    """Diz `t` na voz `v`: (som de 16 kHz sem silêncio nas pontas e com o volume de sempre, amostras)."""
    import numpy as np
    a, sr = k.create(t, voice=VOZES[v], speed=ritmo, lang='pt-br')
    a = np.asarray(a, dtype=np.float64).ravel()
    forte = np.nonzero(np.abs(a) > 0.012)[0]  # tira o silêncio das pontas
    a = a[max(0, forte[0] - 600): forte[-1] + 1200]
    n = int(len(a) * TAXA / sr)
    F = np.fft.rfft(a)  # reamostragem com filtro: corta acima de 7,6 kHz
    f = np.fft.rfftfreq(len(a), 1 / sr); F[f > 7600] = 0
    a = np.interp(np.arange(n) * sr / TAXA, np.arange(len(a)), np.fft.irfft(F, len(a)))
    a *= 0.115 / max(1e-4, float(np.sqrt((a ** 2).mean())))  # todas com o mesmo volume
    return np.tanh(a * 1.1) / 1.1, n


def ler(arq):
    """Gravações de um arquivo pronto: chave -> (ADPCM, amostras)."""
    if not os.path.exists(arq): return {}
    b = open(arq, 'rb').read()
    mg, _, taxa, n = struct.unpack_from('<4sIII', b, 0)
    if mg != b'ATJV' or taxa != TAXA: return {}
    base = 16 + n * 12
    return {c: (b[base + o: base + o + (a + 1) // 2], a) for c, o, a in (struct.unpack_from('<III', b, 16 + i * 12) for i in range(n))}


def salvar(arq, novo):
    ch = sorted(novo); cab, corpo = b'', bytearray()
    for c in ch: cab += struct.pack('<III', c, len(corpo), novo[c][1]); corpo += novo[c][0]
    open(arq, 'wb').write(struct.pack('<4sIII', b'ATJV', 1, TAXA, len(ch)) + cab + bytes(corpo))
    return 16 + len(cab) + len(corpo)


def falas():
    """(voz, texto) de tudo o que alguém pode dizer. Toda frase sai na voz feminina e em uma das masculinas."""
    p = json.load(open(os.path.join(RAIZ, 'src/npcs/profissoes.json'), encoding='utf-8'))
    textos = [t for k, v in p['rua'].items() if isinstance(v, list) for t in v] + [t for v in p['profissoes'].values() for t in v['falas']] + [t for v in p['tipos'].values() if isinstance(v, dict) for t in v['falas']]
    c = p['conversas']; textos += [t for q in c['duplas'] + c['comigo'] for t in q['falas']] + [t for v in c['lembra'].values() for t in v]
    pares = [(v, t) for t in textos for v in ('f', 'm' if chave('', t) & 1 else 's')]
    caso = os.path.join(RAIZ, 'cpp/data/fofoca/caso.json')
    if os.path.exists(caso):
        pares += falas_do_caso(json.load(open(caso, encoding='utf-8')))
    vistos, out = set(), []
    for q in pares:
        if q not in vistos: vistos.add(q); out.append(q)
    return out


def falas_do_caso(c):
    """Pedaços do boato (o jogo emenda: quem + quanto + onde + dia) e as falas do caso, na voz de quem pode dizer."""
    vozes = sorted({m['voz'] for m in c['moradores']})
    quem = [m['com'] for m in c['moradores']] + [c['alguem']]
    t = ['%s %s %s' % (c['diz'], q, b['fez']) for q in quem for b in c['boatos']]
    t += ['%s %s %s' % (c['radio'], q, c['ganhou']) for q in quem]
    t += ['%s %s' % (n, c['coisa']) for n in c['numeros'][3:]]
    t += list(c['lugares'].values()) + c['dias'] + ['%s %s.' % (c['fonte'], q) for q in quem[:-1]]
    b = c['balcao']; t += ['%s %s %s' % (b['diz'], q, b['foi']) for q in quem[:-1]]
    b = c['batida']; t += ['%s %s %s' % (c['diz'], q, b['atropelou']) for q in quem + [b['voce']]] + b['quantos'] + [b['dia']]
    t += list(c['falas'].values()) + ['%s %s.' % (c['retorno'], x) for x in c['segredos']]
    return [(v, x) for x in t for v in vozes] + [(m['voz'], m['oi']) for m in c['moradores']]


def main():
    pares = falas()
    print(len(pares), 'gravações')
    if '--so-contar' in sys.argv: return
    antigo, novo, k = ler(SAIDA), {}, None
    for v, t in pares:
        c = chave(v, t)
        assert c not in novo, ('chaves iguais', t)
        if c in antigo: novo[c] = antigo[c]; continue
        if k is None:
            from kokoro_onnx import Kokoro
            k = Kokoro(os.path.join(sys.argv[1], 'kokoro-v1.0.onnx'), os.path.join(sys.argv[1], 'voices-v1.0.bin'))
        a, n = gravar(k, v, t)
        novo[c] = (adpcm(a), n)
    peso = salvar(SAIDA, novo)
    print('%d gravações, %.0f s, %.2f MB' % (len(novo), sum(n for _, n in novo.values()) / TAXA, peso / 1e6))


if __name__ == '__main__': main()
