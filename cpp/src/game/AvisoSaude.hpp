#pragma once
#include <algorithm>
#include <cstdio>
/**
 * AVISO DE SAÚDE: diz na tela o que machucou o jogador e onde se cura. A explicação inteira sai na primeira vez e quando a saúde fica baixa (uma vez por
 * descida); nas outras, só a porcentagem. Não muda a vida: só lê.
 */
class AvisoSaude {
public:
  static constexpr float BAIXA = 30.f, BOA = 45.f;
  /** O jogador acabou de ser atropelado. Texto pronto em `b`. */
  void atropelado(float vida, char *b, std::size_t n) {
    if (!explicou || vida < BAIXA) { explicou = true; if (vida < BAIXA) baixa = true; std::snprintf(b, n, "Você foi atropelado! Saúde: %.0f%%. Para se curar, coma numa padaria ou lanchonete, durma em casa ou vá ao hospital. O Guia mostra onde.", double(std::max(0.f, vida))); }
    else std::snprintf(b, n, "Você foi atropelado! Saúde: %.0f%%.", double(std::max(0.f, vida)));
  }
  /** Todo quadro: verdadeiro quando a saúde acabou de ficar baixa (o texto sai em `b`). */
  bool update(float vida, char *b, std::size_t n) {
    if (vida > BOA) baixa = false; if (baixa || vida >= BAIXA || vida <= 0) return false; baixa = explicou = true;
    std::snprintf(b, n, "Saúde baixa: %.0f%%. Coma numa padaria ou lanchonete, durma em casa ou vá ao hospital. O Guia mostra onde.", double(vida)); return true;
  }
private:
  bool explicou = false, baixa = false;
};
