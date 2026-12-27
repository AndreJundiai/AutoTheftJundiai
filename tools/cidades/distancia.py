#!/usr/bin/env python3
"""Põe em cada receita (cpp/data/cidades/<id>.json) a distância de Jundiaí em linha reta, em km: é dela que sai o preço da passagem e o tempo de voo.
Uso: python3 tools/cidades/distancia.py cpp/data/cidades"""
import math, re, sys
from pathlib import Path
from tabela import CIDADES
JUNDIAI = (-23.19, -46.89); A_MAO = {"porto-alegre": (-30.03, -51.23)}  # receita escrita à mão: não está na tabela
def km(a, b):
    p, q = map(math.radians, a), map(math.radians, b); (la, lo), (lb, lp) = p, q
    return 12742 * math.asin(math.sqrt(math.sin((lb - la) / 2) ** 2 + math.cos(la) * math.cos(lb) * math.sin((lp - lo) / 2) ** 2))
if __name__ == "__main__":
    onde = {c["id"]: c["centro"] for c in CIDADES} | A_MAO
    for f in sorted(Path(sys.argv[1]).glob("*.json")):
        t = re.sub(r'"distanciaKm": \d+, ', "", f.read_text()); n = round(km(JUNDIAI, onde[f.stem])); novo = re.sub(r'"escala": ', f'"distanciaKm": {n}, "escala": ', t, count=1)
        assert novo != t, f; f.write_text(novo); print(f.stem, n)
