#pragma once
#include "render/MeshData.hpp"
#include "raylib.h"
#include <atomic>
/**
 * CENÁRIO DA RUA: gera a geometria dos objetos que dão cara de cidade brasileira — árvores de quatro tipos (copa
 * redonda, ipê florido, palmeira, cipreste), poste de concreto com fiação, muro/grade/portão, carro na garagem, ponto
 * de ônibus, lixeira, caixa-d'água, antena, ar-condicionado e varandas.
 * Só acrescenta triângulos numa MeshData (threads de carregamento). `perto` é a versão detalhada (até ~90 m) e
 * `longe` a simples: o Streamer desenha uma OU a outra, por célula.
 */
namespace Cenario {
/** Detalhe miúdo de perto: ramos recortados nas árvores (Mat::RAMO) e relevo nas fachadas (map/Fachada)? Do Médio para cima; vale para os blocos montados depois. */
inline std::atomic<bool> comRamos{false};
struct Dupla { MeshData &perto, &longe; MeshData *ramos = nullptr; };
/** Árvore com os pés em (x,y,z); `var` (0..1) decide espécie, tom e forma. `rua` = sem cipreste nem copa gigante. */
void arvore(Dupla d, float x, float y, float z, float esc, float var, bool rua);
/** Palmeira com folhas em arco dobradas na nervura (também usada no estacionamento do Empório da Resenha). */
void palmeira(Dupla d, float x, float y, float z, float esc, float var);
/** Árvore da mata da serra: alta e de copa fechada embaixo; baixa, torta e mais clara na mata de altitude (`alta`). Bem mais leve que a da rua. */
void arvoreMata(Dupla d, float x, float y, float z, float esc, float var, bool alta);
/** Moita do chão da mata (só na versão de perto). */
void arbusto(Dupla d, float x, float y, float z, float r, float var);
/** Bloco de pedra dos lajedos. */
void pedra(Dupla d, float x, float y, float z, float r, float var);
/** Poste de concreto com cruzeta e luminária sobre a rua; (dx,dz) aponta para a rua. Devolve o ponto da lâmpada. */
Vector3 poste(Dupla d, float x, float y, float z, float dx, float dz);
/** Três fios com barriga entre dois postes (pés em a e b). */
void fios(MeshData &perto, Vector3 a, Vector3 b);
enum class Frente { MURO, GRADE, PORTAO, CERCA_VIVA };
/** Trecho da frente de um lote de a até b (pés no chão); (nx,nz) aponta para a rua. */
void frente(MeshData &m, Vector3 a, Vector3 b, float nx, float nz, Frente tipo, Color cor);
/** Carro parado (malha leve). */
void carro(Dupla d, float x, float y, float z, float yaw, Color cor, bool suv);
/** Ponto de ônibus: cobertura, banco e totem; (dx,dz) aponta para a rua. */
void pontoOnibus(Dupla d, float x, float y, float z, float dx, float dz);
/** Um módulo de 5 m da plataforma coberta do terminal, ao longo de (ex,ez): piso em `y` no começo e `y2` no fim, teto em `teto`. */
void terminalModulo(Dupla d, float x, float z, float ex, float ez, float y, float y2, float teto, bool banco);
void lixeira(MeshData &perto, float x, float y, float z);
void caixaDagua(Dupla d, float x, float y, float z, float r);
/** Antena parabólica pequena na laje. */
void antena(MeshData &perto, float x, float y, float z, float yaw);
/** Varanda de um andar: laje e guarda-corpo entre a e b na fachada, para fora (nx,nz). */
void varanda(Dupla d, Vector3 a, Vector3 b, float nx, float nz, float y, Color parede, bool vidro);
/** Caixa do ar-condicionado na parede. */
void arCondicionado(MeshData &perto, Vector3 p, float nx, float nz);
}
