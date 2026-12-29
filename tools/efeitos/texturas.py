"""Texturas dos efeitos (tufo de fumaça, brasa e pedrinha), por script: python tools/efeitos/texturas.py [saida]"""
import os
import sys

import numpy as np
from PIL import Image

AQUI = os.path.dirname(os.path.abspath(__file__))


def ruido(g, n, expo, lo):
    f = np.hypot(np.fft.fftfreq(n)[None, :] * n, np.fft.fftfreq(n)[:, None] * n)
    r = np.fft.ifft2(np.fft.fft2(g.standard_normal((n, n))) * np.where(f >= lo, 1 / np.maximum(f, 1) ** expo, 0)).real
    return (r - r.mean()) / r.std()


def grava(saida, nome, cor, alfa):
    a = np.dstack([np.broadcast_to(cor[..., None], (*cor.shape, 3)), alfa]) if cor.ndim == 2 else np.dstack([cor, alfa])
    Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8), "RGBA").save(os.path.join(saida, nome + ".png"), optimize=True)


def main():
    saida = sys.argv[1] if len(sys.argv) > 1 else os.path.join(AQUI, "../../cpp/data/efeitos")
    os.makedirs(saida, exist_ok=True)
    g = np.random.default_rng(54)
    n = 128; y, x = (np.mgrid[0:n, 0:n] + 0.5) / n * 2 - 1; r = np.hypot(x, y); q = ruido(g, n, 1.9, 2); p = ruido(g, n, 1.5, 3)
    massa = np.clip((1.02 - r * 1.25 + 0.17 * q) * 1.7, 0, 1); alfa = massa ** 1.3 * np.clip((1 - r) * 5, 0, 1)
    luz = np.clip(0.80 + 0.11 * p - 0.16 * y * r - 0.10 * x * r, 0.35, 1)  # bolotas, mais claras em cima
    grava(saida, "fumaca", luz, alfa)
    n = 64; y, x = (np.mgrid[0:n, 0:n] + 0.5) / n * 2 - 1; r = np.hypot(x, y)
    grava(saida, "brasa", np.ones((n, n)), np.clip(np.exp(-(r / 0.30) ** 2) + 0.35 * np.exp(-(r / 0.55) ** 2), 0, 1) * np.clip((1 - r) * 4, 0, 1))
    an = np.arctan2(y, x); borda = 0.62 + 0.10 * np.cos(an * 3 + 0.7) + 0.07 * np.cos(an * 5 + 2)
    grava(saida, "pedra", np.clip(0.85 - 0.30 * y + 0.07 * ruido(g, n, 1.2, 3), 0.3, 1), np.clip((borda - r) * 14, 0, 1))


if __name__ == "__main__":
    main()
