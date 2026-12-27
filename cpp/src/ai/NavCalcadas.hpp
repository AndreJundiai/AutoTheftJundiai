#pragma once
#include "ai/RoadGraph.hpp"
#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

class dtNavMesh;
class dtNavMeshQuery;
class dtCrowd;
class dtQueryFilter;
typedef unsigned int dtPolyRef;

/**
 * CALÇADAS NAVEGÁVEIS (Recast & Detour, licença zlib — github.com/recastnavigation/recastnavigation).
 *
 * A partir das ruas reais carregadas (RoadGraph), monta uma malha de navegação (navmesh) só com o que é de
 * pedestre: as duas calçadas de cada rua (faixa ao lado do leito) e uma FAIXA DE PEDESTRE perto de cada esquina.
 * O leito da rua não entra, então quem anda pela malha fica na calçada e só atravessa na faixa.
 * Em cima dela roda o DetourCrowd: cada pedestre é um agente que segue o caminho e DESVIA dos outros (e do
 * jogador a pé), em vez de andar em fila sobre uma linha atravessando as pessoas.
 *
 * Desempenho (diretrizes do projeto):
 *  - a malha é montada numa THREAD de fundo (Recast, ladrilhos de ~51 m num quadrado de 800 m em volta do jogador)
 *    e trocada pronta num quadro de carregamento; refeita quando as ruas mudam ou o jogador se afasta 150 m;
 *  - no laço, só dtCrowd::update e consultas de polígono: os buffers do Detour são reservados no init.
 */
class NavCalcadas {
public:
  /** Agentes no máximo (pedestres + 1 do jogador). */
  static constexpr int MAX_AGENTES = 60; // Peds::N + o jogador e folga: sem vaga, quem sai da loja sumiria
  NavCalcadas() = default;
  NavCalcadas(const NavCalcadas &) = delete;
  NavCalcadas &operator=(const NavCalcadas &) = delete;
  ~NavCalcadas();

  /**
   * Chamar uma vez por quadro (thread principal). Começa uma montagem quando as ruas mudaram ou o jogador saiu da
   * área, e troca a malha quando a thread termina. Devolve true quando ESTE quadro alocou (copiou as ruas para a
   * thread ou trocou a malha): o chamador marca o quadro como de carregamento.
   */
  bool update(const RoadGraph &g, float px, float pz, const class Streamer *mapa = nullptr); // mapa: bancos, muros e paredes que invadem a calçada
  /** Multidão pronta para uso (já existe uma malha). */
  bool pronta() const { return crowd != nullptr; }
  /** Refazendo a malha numa thread agora? (os testes sem desenho esperam: o tempo do jogo corre mais que ela) */
  bool refazendo() const { return montando; }
  bool sincrona = false; // testes: espera a malha nova em vez de seguir com a velha
  /** Muda a cada troca de malha: quem guarda índices de agente precisa recriá-los. */
  std::uint32_t versao() const { return ver; }
  /** Ponto da malha mais perto de (x,z), procurando até `raio` m. Escreve o ponto em `out` (x,y,z). */
  bool ponto(float x, float z, float raio, dtPolyRef &ref, float out[3]) const;
  /** Leva o agente para perto de (x,z) sem sair da malha (contornar carro parado ou parede). Devolve quantos m ele andou. */
  float levar(int agente, float x, float z);
  /** Espera a thread e solta tudo (chamar antes de fechar a janela). */
  void parar();

  dtCrowd *crowd = nullptr;
  const dtQueryFilter *filtro = nullptr;

private:
  struct Resultado;
  void montar(std::vector<float> ruas, std::vector<float> barreiras, std::vector<float> macicos, float cx, float cz);
  void trocar();
  dtNavMesh *nav = nullptr;
  dtNavMeshQuery *query = nullptr;
  std::thread th;
  std::atomic<bool> pronto{false}, parando{false};
  Resultado *res = nullptr;           // escrito pela thread, lido depois de `pronto`
  std::uint32_t grafoVer = ~0u, ver = 0;
  std::uint64_t ruasHash = 0;         // assinatura das ruas da malha pedida por último: iguais = não refaz
  float cx = 1e9f, cz = 1e9f;          // centro da malha atual/pedida
  std::vector<float> barTmp, macTmp;
  std::vector<float> ruasTmp;         // cópia das ruas para a thread (reaproveitada)
  bool montando = false;
};
