#pragma once
/**
 * NOTÍCIAS REAIS DE JUNDIAÍ → EVENTOS NO JOGO.
 *
 * Uma thread própria baixa, a cada N minutos, os feeds RSS listados em `cpp/data/noticias.json` (Google Notícias,
 * g1...), fica só com as manchetes de Jundiaí, classifica o tipo (acidente, ocorrência policial, trânsito,
 * alagamento, incêndio) por palavras-chave (também no JSON), acha o lugar citado (rua, avenida, bairro) e o
 * transforma em coordenadas do jogo pelo Nominatim (OpenStreetMap), com cache em disco.
 *
 * Só tipo + lugar + manchete: nomes de pessoas não são extraídos nem mostrados.
 *
 * O laço do jogo nunca espera a rede: `sincronizar()` só copia (sem alocar) a lista nova quando a thread
 * publicou uma versão nova. Sem internet, a lista fica vazia e o jogo segue igual.
 */
#include "map/Projection.hpp"

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

namespace Live {

enum class TipoEvento : std::uint8_t { Acidente, Roubo, Transito, Alagamento, Incendio, N };

/** Um acontecimento real (POD: copiado entre threads sem alocar). */
struct EventoReal {
  TipoEvento tipo = TipoEvento::Acidente;
  float x = 0, z = 0;          // posição no jogo (m)
  bool localExato = false;     // false = o texto não citava um lugar achável: posição aproximada na cidade
  std::uint32_t id = 0;        // hash da manchete (estável entre atualizações)
  char titulo[160] = "";       // manchete (sem a fonte)
  char fonte[48] = "";         // ex.: "g1", "sampi.net.br"
  char lugar[64] = "";         // ex.: "Avenida Jundiaí" (vazio se aproximado)
  char rotulo[32] = "";        // ex.: "Acidente"
};

constexpr int MAX_EVENTOS = 12;

class Noticias {
public:
  /** Lê a configuração (JSON) e começa a thread. `proj` converte latitude/longitude para o jogo. */
  bool iniciar(const std::string &arquivoConfig, const Projection &proj);
  /** Para a thread (no fim do jogo). */
  void parar();
  ~Noticias() { parar(); }

  /**
   * Chamado no laço: se a thread publicou uma lista nova, copia para `eventos`/`n` (sem alocar) e devolve
   * true. `novos` diz quantos ids não estavam na lista anterior (para o aviso na tela).
   */
  bool sincronizar(int &novos);

  std::array<EventoReal, MAX_EVENTOS> eventos{};
  int n = 0;

private:
  void laco();

  Projection proj_;
  std::string config_;
  std::thread th_;
  std::mutex mx_;
  std::condition_variable cv_;
  bool parar_ = false;
  // publicado pela thread (protegido por mx_)
  std::array<EventoReal, MAX_EVENTOS> pub_{};
  int nPub_ = 0;
  std::atomic<std::uint32_t> versao_{0};
  std::uint32_t vista_ = 0;
};

/** Texto curto do tipo (para o HUD), sem alocar. */
const char *nomeTipo(TipoEvento t);

} // namespace Live
