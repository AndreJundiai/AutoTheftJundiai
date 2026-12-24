#pragma once
#include <algorithm>
/**
 * RITMO: qualidade automática. Se o aparelho não dá conta (média acima de LENTO por uma janela de 2 s), desce um
 * nível: primeiro menos resolução na cena (o HUD continua nítido), depois sem sombra, depois névoa mais perto. Com folga
 * sustentada, sobe de novo — e, se subir fez cair outra vez, espera cada vez mais (não fica oscilando).
 * Muito lento (abaixo de 24 quadros/s) não espera: a janela cai para 0,7 s e desce dois níveis de uma vez.
 * Se descer tudo não ajudou (tela travada em 30 Hz, processador no limite), volta à qualidade escolhida
 * (mas nunca com menos de 24 quadros/s: aí fica no mais leve).
 * Só números, sem alocação; não conhece raylib (testado em --teste-dados).
 */
class Ritmo {
public:
  struct Nivel { float escala; bool sombra; float nevoa; }; // fração das linhas da cena; sombra do sol; densidade da névoa ×
  static constexpr int NIVEIS = 5;
  static constexpr Nivel TABELA[NIVEIS] = {{1.f, true, 1.f}, {0.82f, true, 1.f}, {0.66f, true, 1.f}, {0.66f, false, 1.f}, {0.6f, false, 1.35f}};
  static constexpr float JANELA = 2.f, LENTO = 1.f / 42.f, FOLGA = 1.f / 54.f, GANHO_MIN = 0.92f, MUITO_LENTO = 1.f / 24.f, JANELA_CURTA = 0.7f;

  const Nivel &atual() const { return TABELA[nivel_]; }
  int nivel() const { return nivel_; }
  /** Média (s) da última janela fechada: para o log. */
  float media() const { return media_; }
  /** Já desceu tudo e continua lento: hora de baixar a qualidade (só no modo AUTOMÁTICO). */
  bool esgotado() const { return esgotado_; }
  /** Um quadro de `dt` segundos. true = o nível mudou neste quadro. */
  bool quadro(float dt) {
    relogio_ += dt;
    soma_ += std::min(dt, 0.1f); ++n_; // travada isolada (bloco, notícia) pesa pouco
    if (soma_ < JANELA && !(soma_ >= JANELA_CURTA && n_ >= 5 && soma_ > float(n_) * MUITO_LENTO)) return false;
    media_ = soma_ / float(n_); soma_ = 0; n_ = 0;
    esgotado_ = media_ > LENTO && nivel_ + 1 == NIVEIS && relogio_ - mudou_ > JANELA_CURTA * 1.5f;
    if (media_ > LENTO && relogio_ >= bloqueio_) {
      if (nivel_ == 0) mediaCheia_ = media_;
      if (nivel_ + 1 < NIVEIS) {
        if (subiu_ && relogio_ - mudou_ < 20.f) espera_ = std::min(espera_ * 2.f, 240.f); // subir não deu certo
        return mudar(std::min(nivel_ + (media_ > MUITO_LENTO ? 2 : 1), NIVEIS - 1), false);
      }
      if (media_ <= MUITO_LENTO && media_ > mediaCheia_ * GANHO_MIN) { bloqueio_ = relogio_ + 120.f; return mudar(0, false); } // o gargalo é outro
      return false;
    }
    if (media_ < FOLGA && nivel_ > 0 && relogio_ - mudou_ > espera_) return mudar(nivel_ - 1, true);
    return false;
  }

private:
  bool mudar(int n, bool subiu) { esgotado_ = false; nivel_ = n; subiu_ = subiu; mudou_ = relogio_; return true; }
  int nivel_ = 0, n_ = 0;
  bool subiu_ = false, esgotado_ = false;
  float soma_ = 0, media_ = 0, mediaCheia_ = 0, relogio_ = 0, mudou_ = 0, bloqueio_ = 0, espera_ = 15.f;
};
