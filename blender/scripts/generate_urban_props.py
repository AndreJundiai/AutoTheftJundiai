"""Mobiliário urbano: semáforo, banco, lixeira, orelhão, hidrante, placas, bueiro, boca de lobo, lombada, rampa, jardineira, bicicletário, bomba e totem.

    generate_urban_props.py [peças...] [--sem-glb] [--sem-blend]

Grava cpp/data/models/rua/PECA.glb e blender/environment/PECA.blend. Desenho: tools/blender/mobiliario.py.
Postes, fios, árvores, faixas de pedestre e guias acompanham o mapa e são montados pelo jogo (cpp/src/map/Cenario.cpp e ChunkBuilder.cpp).
"""
import _comum as C
import _pecas


def main(a):
    import mobiliario
    _pecas.gera(mobiliario, ['semaforo', *mobiliario.PECAS_RUA], a)


if __name__ == '__main__':
    C.rodar(main)
