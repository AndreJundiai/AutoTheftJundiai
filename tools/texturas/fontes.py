#!/usr/bin/env python3
"""Baixa as fotos de materiais (todas CC0: ambientCG e Poly Haven) para fontes/, que não vai para o git. Depois rode materiais.py.

  python fontes.py [camadas...]
"""
import io, os, sys, urllib.request, zipfile
from concurrent.futures import ThreadPoolExecutor

AQUI = os.path.join(os.path.dirname(os.path.abspath(__file__)), "fontes")
# camada: (site, material). O tamanho real de cada um está na escala de camadaDe() (cpp/src/render/Materiais.hpp)
FONTES = {
    "reboco": ("ph", "painted_plaster_wall"), "tijolo": ("ph", "red_brick"), "concreto": ("ph", "concrete_wall_008"), "pedra": ("ph", "stone_wall"),
    "telha": ("ph", "clay_roof_tiles_02"), "asfalto": ("acg", "Asphalt031"), "calcada": ("ph", "granular_concrete"), "grama": ("acg", "Grass004"),
    "terra": ("ph", "gravelly_sand"), "madeira": ("ph", "wood_cabinet_worn_long"), "metal": ("ph", "painted_metal_shutter"), "casca": ("ph", "tree_bark_03"),
    "cascalho": ("ph", "gravel_embedded_concrete"), "folha_a": ("acg", "LeafSet024"), "folha_b": ("acg", "LeafSet022"), "capim": ("acg", "Foliage001"),
}


def baixa(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "texture-fetch/1.0"}), timeout=90) as r: return r.read()


def camada(nome):
    site, mat = FONTES[nome]; pasta = os.path.join(AQUI, nome); os.makedirs(pasta, exist_ok=True); saida = {}
    if site == "acg":
        z = zipfile.ZipFile(io.BytesIO(baixa(f"https://ambientcg.com/get?file={mat}_1K-JPG.zip")))
        for fim, arq in (("Color", "cor"), ("NormalGL", "normal"), ("AmbientOcclusion", "ao"), ("Opacity", "recorte")):
            if f"{mat}_1K-JPG_{fim}.jpg" in z.namelist(): saida[arq] = z.read(f"{mat}_1K-JPG_{fim}.jpg")
    else:
        for fim, arq in (("diff", "cor"), ("nor_gl", "normal"), ("ao", "ao")): saida[arq] = baixa(f"https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/{mat}/{mat}_{fim}_1k.jpg")
    for arq, dados in saida.items():
        if dados[:2] != b"\xff\xd8": raise ValueError(f"{nome}/{arq}: não é JPEG")
        with open(os.path.join(pasta, arq + ".jpg"), "wb") as f: f.write(dados)
    return f"{nome}: {mat} ({', '.join(saida)})"


def tenta(n):
    try: return camada(n)
    except Exception as e: return f"{n}: FALHOU {e}"


if __name__ == "__main__":
    with ThreadPoolExecutor(5) as ex:
        for r in ex.map(tenta, sys.argv[1:] or list(FONTES)): print(r)
