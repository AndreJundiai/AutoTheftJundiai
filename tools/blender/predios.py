"""Peças dos prédios feitas no Blender por script: python tools/blender/predios.py [saida] [peças...]

caixa_dagua, antena, ar_condicionado e portao. O volume dos prédios vem do contorno real do mapa, montado em tempo de execução
(cpp/src/map/ChunkBuilder); estas peças são penduradas nele. Origem no chão da peça (ar_condicionado: no meio, encostado na parede);
a frente (+z) olha para fora. O portão tem 1 m de largura e é esticado até a largura do vão.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import carros as C  # noqa: E402
import mobiliario as M  # noqa: E402

C.PECAS.update({'caixa_azul': (C.LISO, (52, 112, 178), 0), 'caixa_tampa': (C.LISO, (64, 130, 198), 0), 'prato': (C.LISO, (205, 206, 208), 0),
                'aparelho': (C.LISO, (216, 216, 211), 0), 'helice': (C.LISO, (58, 60, 62), 0), 'portao_f': (C.LISO, (92, 96, 100), 0), 'portao_c': (C.LISO, (126, 130, 134), 0)})
C.NOMES[:] = list(C.PECAS)
C.ID.update({n: i for i, n in enumerate(C.NOMES)})


def caixa_dagua(bm, L, perto):
    """Caixa-d'água de 1000 L (raio 0,75) sobre dois barrotes, com tampa, nervuras e cano."""
    n = 18 if perto else 7
    y = 0.0
    if perto:
        for s in (-0.35, 0.35):
            C.caixa(bm, L, (s, 0.06, 0), (0.06, 0.06, 0.72), 'concreto')
        y = 0.12
    M.cilindro(bm, L, 0, 0, y, y + 0.86, 0.60, 0.74, 'caixa_azul', n)
    M.cilindro(bm, L, 0, 0, y + 0.86, y + 0.93, 0.80, 0.80, 'caixa_tampa', n)
    M.cilindro(bm, L, 0, 0, y + 0.93, y + 1.10, 0.78, 0.26, 'caixa_tampa', n)
    if perto:
        for k in (0.30, 0.58):
            r = 0.60 + 0.14 * k / 0.86 + 0.018
            M.cilindro(bm, L, 0, 0, y + k, y + k + 0.04, r, r, 'caixa_tampa', n)
        C.tubo(bm, L, [(0.70, y + 0.72, 0.12), (0.92, y + 0.72, 0.12), (0.94, y + 0.60, 0.12), (0.94, 0.0, 0.12)], 0.025, 'branco_p', 6)


def antena(bm, L, perto):
    """Antena parabólica pequena, com braço e receptor."""
    C.tubo(bm, L, [(0, 0, 0), (0, 0.5, 0), (0, 0.92, 0)], 0.025, 'aco', 6 if perto else 3)
    nu, nv = (16, 4) if perto else (7, 1)
    ca, sa = math.cos(0.62), math.sin(0.62)

    def p(r, a, dz=0.0):
        u, v, z = r * math.cos(a), r * math.sin(a), 0.62 * r * r + 0.05 + dz
        return (u, 1.0 + v * ca + z * sa, z * ca - v * sa)
    for lado in (1, -1):
        c = bm.verts.new(p(0, 0, 0.004 * lado))
        aneis = [[bm.verts.new(p(0.42 * j / nv, 6.283185 * i / nu, 0.004 * lado)) for i in range(nu)] for j in range(1, nv + 1)]
        for i in range(nu):
            q = (i + 1) % nu
            f = (c, aneis[0][i], aneis[0][q])
            bm.faces.new(f if lado > 0 else f[::-1])[L] = C.ID['prato']
            for j in range(nv - 1):
                f = (aneis[j][i], aneis[j + 1][i], aneis[j + 1][q], aneis[j][q])
                bm.faces.new(f if lado > 0 else f[::-1])[L] = C.ID['prato']
    if perto:
        foco = p(0, 0, 0.42)
        C.tubo(bm, L, [p(0.40, -1.5708), tuple((a + b) / 2 for a, b in zip(p(0.40, -1.5708), foco)), foco], 0.010, 'aco', 5)
        C.caixa(bm, L, foco, (0.035, 0.035, 0.05), 'preto_p', 0.008)


def ar_condicionado(bm, L, perto):
    """Condensadora de split na parede, com mão-francesa, grade e hélice."""
    C.caixa(bm, L, (0, 0, 0.22), (0.40, 0.27, 0.14), 'aparelho', 0.02 if perto else 0)
    if not perto:
        return
    M.disco(bm, L, -0.09, 0, 0.363, 0.215, 'preto_p', 18)
    for k in range(3):
        a = k * 2.0944
        C.tubo(bm, L, [(-0.09, 0, 0.366), (-0.09 + 0.1 * math.cos(a), 0.1 * math.sin(a), 0.366), (-0.09 + 0.19 * math.cos(a + 0.3), 0.19 * math.sin(a + 0.3), 0.366)], 0.022, 'helice', 4)
    for k in range(7):
        C.caixa(bm, L, (-0.09, -0.18 + k * 0.06, 0.374), (0.215, 0.004, 0.003), 'aparelho')
    C.caixa(bm, L, (0.26, 0.0, 0.363), (0.09, 0.20, 0.004), 'prato')
    for s in (-0.28, 0.28):
        C.caixa(bm, L, (s, -0.285, 0.18), (0.02, 0.015, 0.19), 'aco')
        C.tubo(bm, L, [(s, -0.30, 0.34), (s, -0.42, 0.17), (s, -0.54, 0.01)], 0.012, 'aco', 4)
    C.tubo(bm, L, [(0.38, -0.12, 0.20), (0.45, -0.16, 0.14), (0.46, -0.45, 0.03), (0.46, -0.9, 0.02)], 0.018, 'branco_p', 5)


def portao(bm, L, perto):
    """Portão de correr de chapa e barras; x de -0.5 a 0.5, esticado no jogo."""
    h = 2.0
    for y in (0.10, 0.95, h - 0.04):
        C.caixa(bm, L, (0, y, 0), (0.5, 0.035, 0.025), 'portao_f')
    C.caixa(bm, L, (0, 0.52, 0), (0.5, 0.40, 0.008), 'portao_c')
    for k in range(17 if perto else 7):
        x = -0.49 + 0.98 * k / (16 if perto else 6)
        C.caixa(bm, L, (x, 1.45, 0), (0.0035, 0.50, 0.010), 'portao_f')
    if perto:
        for k in range(12):
            C.caixa(bm, L, (-0.46 + 0.92 * k / 11, 0.52, 0), (0.006, 0.40, 0.016), 'portao_f')
        C.caixa(bm, L, (0, 0.02, 0), (0.5, 0.015, 0.03), 'aco')
        C.caixa(bm, L, (0.44, 1.02, 0.03), (0.012, 0.07, 0.02), 'preto_p')


PECAS_PREDIO = {f.__name__: f for f in (caixa_dagua, antena, ar_condicionado, portao)}


def main():
    saida = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../cpp/data/models/rua')
    os.makedirs(saida, exist_ok=True)
    for nome in sys.argv[2:] or PECAS_PREDIO:
        malhas = []
        for perto in (True, False):
            bm, L = M.novo()
            PECAS_PREDIO[nome](bm, L, perto)
            malhas.append(('perto' if perto else 'longe', (bm, L), False))
        M.grava(saida, nome, malhas)


if __name__ == '__main__':
    main()
