#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>
/** Uma fala da história: `quem` é o índice do personagem no roteiro (-1 = André) e `clipe` o gesto (Multidao::Clipe). */
struct Fala { int quem = -1; std::string texto; int clipe = 0; };

/**
 * DIÁLOGO da história: percorre uma lista de falas. Dois modos:
 *  - cena (`automatico` = false): texto aparece letra a letra e o jogador passa com E (ou sozinho, depois de lido);
 *  - legenda (`automatico` = true): conversa durante a direção, cada fala dura o tempo de leitura.
 * Só avança índices e tempo: nada aloca no laço (a lista é de quem chamou e precisa continuar viva).
 */
class Dialogo {
public:
  static constexpr float LETRAS_S = 42.f; // letras por segundo
  void iniciar(const std::vector<Fala> &f, bool automatico) { falas = f.empty() ? nullptr : &f; auto_ = automatico; i = 0; t = 0; }
  void parar() { falas = nullptr; }
  bool ativo() const { return falas != nullptr; }
  const Fala &atual() const { return (*falas)[std::size_t(i)]; }
  int linha() const { return i; }
  bool ultima() const { return falas && i + 1 >= int(falas->size()); }
  float tempo() const { return t; }
  bool completo() const { return auto_ || t * LETRAS_S >= float(atual().texto.size()); }
  /** Bytes do texto já revelados (nunca corta um caractere UTF-8 no meio). */
  std::size_t revelado() const {
    const std::string &s = atual().texto;
    if (completo()) return s.size();
    std::size_t n = std::min(s.size(), std::size_t(t * LETRAS_S));
    while (n < s.size() && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) ++n;
    return n;
  }
  void update(float dt, bool avancar) {
    if (!falas) return;
    t += dt;
    const float leitura = 1.7f + float(atual().texto.size()) * 0.055f;
    if (auto_) { if (t > leitura) proxima(); return; }
    if (avancar && t > 0.15f) { if (!completo()) t = float(atual().texto.size()) / LETRAS_S + 0.01f; else proxima(); }
    else if (t > leitura + 6.f) proxima(); // ninguém apertou: segue sozinho
  }
private:
  void proxima() { t = 0; if (++i >= int(falas->size())) falas = nullptr; }
  const std::vector<Fala> *falas = nullptr;
  bool auto_ = false; int i = 0; float t = 0;
};
