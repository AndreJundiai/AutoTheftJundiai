#pragma once
#include "raylib.h"
#include <atomic>
#include <string>
/**
 * TOCADOR de um arquivo de som comprido (.ogg, .mp3), lido aos pedaços: rádio do carro, som da TV e louvor da igreja. Cada um tem o seu.
 * Abrir um arquivo aloca (poucas vezes por minuto, na troca de faixa); tocar não. Sem placa de som, tudo vira conta de tempo e nada quebra.
 */
class Tocador {
public:
  ~Tocador() = default;
  /** Troca o arquivo e já começa em `de` segundos. false = não abriu. */
  bool abrir(const char *pasta, const char *arquivo, float de = 0, bool repete = false); // sem alocar texto: chamado no meio do jogo
  void fechar();
  /** Uma vez por quadro. `volume` 0..1; `abafado` 0..1 (1 = do lado de fora do carro, só os graves). */
  void update(float dt, float volume, float abafado);
  bool aberto() const { return ligado; }
  float tocado() const { return ligado ? GetMusicTimePlayed(m) : 0.f; }
  bool acabou() const { return ligado && !IsMusicStreamPlaying(m); }
  float volume() const { return vol; }
  /** Duração (s) de um arquivo; 0 se não existe ou não abre. Lento: só no carregamento. */
  static float duracao(const std::string &arquivo);
private:
  Music m{}; bool ligado = false; float vol = 0; int vaga = -1;
};
