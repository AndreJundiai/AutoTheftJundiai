#pragma once
#include "render/MeshData.hpp"
#include <string>
/**
 * MOBILIÁRIO URBANO feito no Blender (tools/blender/mobiliario.py e predios.py → data/models/rua/<peça>.glb): bancos, lixeiras, orelhões,
 * placas, bueiros, lombadas, rampas de acessibilidade, posto de gasolina e peças dos prédios (caixa-d'água, antena, ar-condicionado, portão).
 * Os modelos ficam na memória (CPU), carregados uma vez antes dos blocos do mapa; as threads de carregamento copiam os
 * triângulos para a malha da célula (sem desenho extra por peça). Depois de carregar() é só leitura: seguro entre threads.
 */
namespace Mobiliario {
enum Peca { BANCO, LIXEIRA, ORELHAO, HIDRANTE, PARE, PLACA_40, PLACA_60, PLACA_PEDESTRE, BUEIRO, BOCA_LOBO, LOMBADA, RAMPA, JARDINEIRA, BICICLETARIO, BOMBA, TOTEM,
            CAIXA_DAGUA, ANTENA, AR_CONDICIONADO, PORTAO, CAIXA, BARRIL, BARRIL_FOGO, CONE, TABUA, CACO, N_PECAS };
/** Lê as peças da pasta (`.../models/rua`); devolve quantas abriram. `simples` (qualidade BAIXO): usa a versão de longe também de perto. */
int carregar(const std::string &pasta, bool simples = false);
bool tem(Peca p);
/** Malha `k` (0 perto, 1 longe) de um .glb das ferramentas do Blender, para quem desenha a peça sozinha (render/Acessorios). */
bool lerPeca(const std::string &arquivo, int k, MeshData &m);
/**
 * Acrescenta a peça em (x,y,z), com a frente para (fx,fz) (unitário). `largura` estica no eixo da largura (lombada = largura da rua).
 * `subida` e `lateral`: inclinação do chão (m/m) na direção da frente e da esquerda da peça (tampas e lombadas deitam na ladeira).
 * `perto` recebe a versão detalhada e `longe` a simples (pode ser nula: peça que some de longe).
 * `simples`: usa a versão de longe também em `perto` (peça alta, que ninguém vê de perto).
 */
void colocar(MeshData &perto, MeshData *longe, Peca p, float x, float y, float z, float fx, float fz, float largura = 1.f, float subida = 0.f, float lateral = 0.f, bool simples = false);
/** Meia largura, meia profundidade e altura do colisor (0 = sem colisão). De colisores.txt. */
bool colisor(Peca p, float &hw, float &hl, float &h, float &dz);
/** Peça que se solta do chão numa pancada: massa (kg) e velocidade (m/s) a partir da qual ela cede. massa 0 = não se solta. */
struct Fixacao { float massa = 0, solta = 0, quebra = 0; }; // quebra: pancada (m/s) que a despedaça; 0 = não quebra
Fixacao fixacao(Peca p);
}
