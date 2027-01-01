#pragma once
#include "raylib.h"
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
/**
 * VOZES das pessoas: toca as falas gravadas em cpp/data/fofoca/vozes.bin (geradas por tools/voz/gerar.py).
 *  - No máximo SIMULTANEAS ao mesmo tempo; sem vaga ou sem gravação, `dizer` devolve false e só a legenda (balão) aparece.
 *  - O volume cai com a distância e o som vem do lado certo; acima de ALCANCE metros não toca.
 *  - A mesma gravação vira várias pessoas: a afinação muda conforme quem fala (idade e jeito).
 * O arquivo inteiro fica na memória em ADPCM (4 bits); a thread de áudio decodifica na hora. Nada aloca no laço.
 */
class Voz {
public:
  static constexpr int SIMULTANEAS = 3;
  static constexpr float ALCANCE = 26.f;
  bool carregar(const std::string &caminho); bool carregar(std::vector<std::uint8_t> bytes); // o arquivo, ou ele já lido (filmes do cinema)
  Vector3 ouvido() const { return ouv; }
  void descarregar();
  /** Voz de uma pessoa, estável pelo número dela: qual gravação e a afinação. */
  struct Jeito { char voz; float afinacao; };
  static Jeito jeito(int variante, bool mulher);
  /** Diz `texto` na posição da pessoa. `dono` identifica quem fala. false = não tocou (longe, sem vaga ou sem gravação). */
  bool dizer(int dono, const char *texto, Jeito j, Vector3 onde, float ganho = 1.f);
  bool falando(int dono) const;
  /** Há canal livre? (o limite de falas ao mesmo tempo) */
  bool vaga() const { for (const Canal &c : ch) if (!c.estado.load(std::memory_order_acquire)) return true; return false; }
  /** Quem fala andou: o som acompanha. */
  void mover(int dono, Vector3 onde);
  void calar(int dono);
  /** As falas que estão tocando agora: texto e dono de cada canal (legendas do HUD). Devolve quantas. */
  int tocando(const char **txt, int *dono) const { int n = 0; for (const Canal &c : ch) if (c.estado.load(std::memory_order_acquire) && c.ganho > 0) { txt[n] = c.txt; dono[n++] = c.dono; } return n; }
  /** Uma vez por quadro: posição de quem ouve (câmera) e para onde ela olha. */
  void update(Vector3 ouvido, Vector3 frente);
  /** Duração (s) da gravação, 0 se não existe. */
  float duracao(const char *texto, Jeito j) const;
  int gravacoes() const { return int(ind.size()); }
  int tocadas = 0, mudas = 0; // estatísticas (teste)
  /** Mistura `n` quadros estéreo em `o` (chamado pela thread de áudio; o teste chama direto). */
  void misturar(float *o, unsigned n);
private:
  struct Item { std::uint32_t chave, ini, n; };
  const Item *achar(const char *texto, char voz) const;
  struct Canal {
    std::atomic<int> estado{0}; // 0 livre · 1 tocando
    double ate = 0;             // hora em que a fala acaba, para quando não há som que a termine (ver update)
    std::atomic<float> e{0}, d{0};
    // da thread de áudio enquanto toca
    const std::uint8_t *dados = nullptr; std::uint32_t n = 0, k = 0; float pos = 0, passo = 1; int prev = 0, idx = 0; float a = 0, b = 0, ve = 0, vd = 0;
    // da thread do jogo
    int dono = -1; Vector3 p{}; float ganho = 1; char txt[160] = "";
  };
  void volumes(Canal &c) const;
  Canal ch[SIMULTANEAS];
  std::atomic<unsigned> blocos{0}; unsigned blocosVi = 0; double tBloco = 0; // o som está mesmo saindo? (aparelho sem áudio, navegador com o som suspenso)
  std::vector<std::uint8_t> arq; std::vector<Item> ind; const std::uint8_t *base = nullptr;
  Vector3 ouv{0, -1e6f, 0}, fr{0, 0, 1};
  AudioStream st{}; bool ligado = false; int lugar = -1; // qual das saídas de som usa
  int taxa = 16000;
};
