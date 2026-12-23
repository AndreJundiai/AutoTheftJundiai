"""Grava um .glb simples (uma malha por peça) com os atributos que o raylib lê e o shader do jogo usa.

Por que não o exportador do Blender: precisamos controlar a ordem das malhas, o TEXCOORD_1 (material, parâmetro do
shader do mundo) e o esqueleto comum das pessoas.
"""
import json
import os
import struct

import numpy as np

_COMP = {np.dtype('float32'): 5126, np.dtype('uint16'): 5123, np.dtype('uint8'): 5121}
_TIPO = {1: 'SCALAR', 2: 'VEC2', 3: 'VEC3', 4: 'VEC4', 16: 'MAT4'}


class Glb:
    def __init__(self, origem):
        self.bin = bytearray()
        self.g = {'asset': {'version': '2.0', 'generator': origem}, 'scene': 0, 'scenes': [{'nodes': []}], 'nodes': [],
                  'meshes': [], 'accessors': [], 'bufferViews': [], 'buffers': [], 'materials': []}

    def _view(self, dados, alvo=None):
        while len(self.bin) % 4:
            self.bin.append(0)
        v = {'buffer': 0, 'byteOffset': len(self.bin), 'byteLength': len(dados)}
        if alvo:
            v['target'] = alvo
        self.bin += dados
        self.g['bufferViews'].append(v)
        return len(self.g['bufferViews']) - 1

    def acessor(self, a, alvo=None, normalizado=False, limites=False):
        a = np.ascontiguousarray(a)
        n = 1 if a.ndim == 1 else a.shape[1]
        d = {'bufferView': self._view(a.tobytes(), alvo), 'componentType': _COMP[a.dtype], 'count': len(a), 'type': _TIPO[n]}
        if normalizado:
            d['normalized'] = True
        if limites:
            d['min'] = np.atleast_1d(a.min(0)).tolist()
            d['max'] = np.atleast_1d(a.max(0)).tolist()
        self.g['accessors'].append(d)
        return len(self.g['accessors']) - 1

    def imagem(self, dados, mime):
        self.g.setdefault('images', []).append({'mimeType': mime, 'bufferView': self._view(dados)})
        self.g.setdefault('samplers', [{'magFilter': 9729, 'minFilter': 9987, 'wrapS': 33071, 'wrapT': 33071}])
        self.g.setdefault('textures', []).append({'sampler': 0, 'source': len(self.g['images']) - 1})
        return len(self.g['textures']) - 1

    def material(self, nome, textura=None):
        pbr = {'baseColorFactor': [1, 1, 1, 1], 'metallicFactor': 0, 'roughnessFactor': 1}
        if textura is not None:
            pbr['baseColorTexture'] = {'index': textura}
        self.g['materials'].append({'name': nome, 'pbrMetallicRoughness': pbr})
        return len(self.g['materials']) - 1

    def malha(self, nome, atributos, indices, material=0):
        """atributos: {'POSITION': (n,3) f32, 'COLOR_0': (n,4) u8, ...}; devolve o índice da malha."""
        assert len(atributos['POSITION']) < 65536, nome
        at = {k: self.acessor(v, 34962, normalizado=(k == 'COLOR_0'), limites=(k == 'POSITION')) for k, v in atributos.items()}
        self.g['meshes'].append({'name': nome, 'primitives': [{'attributes': at, 'indices': self.acessor(indices.astype('uint16').ravel(), 34963), 'material': material}]})
        return len(self.g['meshes']) - 1

    def no(self, raiz=False, **campos):
        self.g['nodes'].append(campos)
        if raiz:
            self.g['scenes'][0]['nodes'].append(len(self.g['nodes']) - 1)
        return len(self.g['nodes']) - 1

    def salvar(self, caminho):
        while len(self.bin) % 4:
            self.bin.append(0)
        self.g['buffers'] = [{'byteLength': len(self.bin)}]
        j = json.dumps(self.g, separators=(',', ':')).encode()
        j += b' ' * (-len(j) % 4)
        os.makedirs(os.path.dirname(os.path.abspath(caminho)), exist_ok=True)
        with open(caminho, 'wb') as f:
            f.write(struct.pack('<4sII', b'glTF', 2, 12 + 8 + len(j) + 8 + len(self.bin)))
            f.write(struct.pack('<I4s', len(j), b'JSON') + j + struct.pack('<I4s', len(self.bin), b'BIN\0') + self.bin)
