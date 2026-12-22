"""Peças dos prédios: caixa-d'água, antena parabólica, ar-condicionado e portão.

    generate_buildings.py [peças...] [--sem-glb] [--sem-blend]

O prédio inteiro não é um modelo pronto: o jogo ergue cada um pelo contorno real do mapa (cpp/src/map/ChunkBuilder.cpp) e pendura nele
estas peças. Assim a cidade continua sendo Jundiaí e nenhum dado geográfico fica no repositório. Desenho: tools/blender/predios.py.
"""
import _comum as C
import _pecas


def main(a):
    import predios
    _pecas.gera(predios, list(predios.PECAS_PREDIO), a)


if __name__ == '__main__':
    C.rodar(main)
