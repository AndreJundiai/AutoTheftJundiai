#include "game/Truco.hpp"
#include <algorithm>
#include <cstdio>
#include <utility>

template <class... A> void Truco::diz(const char *f, A... a) { if constexpr (sizeof...(a) == 0) std::snprintf(recado, sizeof recado, "%s", f); else std::snprintf(recado, sizeof recado, f, a...); }

void Truco::comecar(unsigned s) { rng = s | 1u; for (int k = 0; k < 4; ++k) acaso(); pontos = {0, 0}; venceu = -1; comeca = 1; dar(); }
void Truco::dar() {
  std::array<int, 40> b; for (int k = 0; k < 40; ++k) b[std::size_t(k)] = k; for (int k = 0; k < 7; ++k) std::swap(b[std::size_t(k)], b[std::size_t(k + int(acaso() * float(40 - k)))]);
  for (std::size_t k = 0; k < 3; ++k) { mao[0][k] = b[k]; mao[1][k] = b[k + 3]; } vira = b[6]; mesa = {-1, -1}; vaza = {-1, -1, -1}; nVaza = 0; vale = 1; donoPedido = -1; pedido = 0; comeca = 1 - comeca; primeiro = comeca; t = 0;
  const bool eu = pontos[0] == ALVO - 1, ele = pontos[1] == ALVO - 1;
  if (eu && ele) { diz("Mão de ferro: vale tudo!"); vezDe(comeca); }
  else if (eu) { fase = ONZE; diz("Mão de onze: olhe as cartas. Jogar vale 3"); }
  else if (ele) { vale = mede() > 0.42f ? 3 : 1; if (vale == 1) { fecharMao(0, true); return; } diz("Mão de onze dele: ele joga valendo 3"); vezDe(comeca); }
  else { diz(comeca ? "Ele começa" : "Você começa"); vezDe(comeca); }
}
void Truco::onze(bool joga) { if (fase != ONZE) return; if (!joga) { fecharMao(1, true); return; } vale = 3; diz("Valendo 3"); vezDe(comeca); }

int Truco::resultado(const std::array<int, 3> &v) {
  int n[2] = {0, 0}; for (const int k : v) if (k == 0 || k == 1) ++n[k]; if (n[0] == 2) return 0; if (n[1] == 2) return 1;
  if (v[1] < 0) return -1;
  if (v[0] == 2) { if (v[1] != 2) return v[1]; return v[2]; }  // empatou a primeira: a próxima que alguém ganhar decide
  if (v[1] == 2) return v[0];                                  // empatou depois: vale a primeira
  return v[2] == 2 ? v[0] : v[2];
}
bool Truco::jogar(int q) {
  if (fase != JOGAR || q < 0 || q > 2 || mao[0][std::size_t(q)] < 0) return false; mesa[0] = mao[0][std::size_t(q)]; mao[0][std::size_t(q)] = -1; recado[0] = 0; if (mesa[1] < 0) vezDe(1); else { fase = FIM_VAZA; t = 0; } return true;
}
void Truco::fecharVaza() {
  const int a = forca(mesa[0]), b = forca(mesa[1]), q = a > b ? 0 : b > a ? 1 : 2; vaza[std::size_t(nVaza++)] = q; mesa = {-1, -1}; if (q < 2) primeiro = q;
  const int r = resultado(vaza); if (r >= 0) { fecharMao(r, false); return; } diz(q == 2 ? "Empatou a vaza" : q ? "Vaza dele" : "Vaza sua"); vezDe(primeiro);
}
void Truco::fecharMao(int q, bool correu) {
  if (q < 2) pontos[std::size_t(q)] = std::min(ALVO, pontos[std::size_t(q)] + vale); mesa = {-1, -1};
  if (q == 2) diz("Tudo empatado: ninguém marca"); else if (correu) diz(q ? "Você correu: +%d para ele" : "Ele correu: +%d para você", vale); else diz(q ? "Mão dele: +%d" : "Mão sua: +%d", vale);
  if (q < 2 && pontos[std::size_t(q)] >= ALVO) { venceu = q; fase = ACABOU; } else fase = FIM_MAO; t = 0;
}
/** Quem pede: a pergunta vai para o outro. */
bool Truco::aumentar(int q) { if (!podePedir(q)) return false; pedido = proximo(vale); volta = fase == ELE || fase == ESPERA ? 1 : 0; donoPedido = q; fase = q ? RESPONDER : ESPERA; t = 0; return true; }
bool Truco::pedir() { if (fase != JOGAR || !aumentar(0)) return false; volta = 0; diz("Você: %s!", nome(pedido)); return true; }
void Truco::responder(int r) {
  if (fase != RESPONDER) return; if (r == 0) { fecharMao(1, true); return; } vale = pedido; const int quem = volta;
  if (r == 2 && vale < 12) { const int v = volta; donoPedido = 1; if (aumentar(0)) { volta = v; diz("Você: %s!", nome(pedido)); return; } }
  pedido = 0; diz("Aceitou. Vale %d", vale); vezDe(quem);
}
/** 0..1: quão boa é a mão dele, contando o que já ganhou e a carta que você pôs na mesa. */
float Truco::mede() const {
  float s = 0; int n = 0, maior = 0; for (const int c : mao[1]) if (c >= 0) { const int f = forca(c); s += float(f) / 13.f; maior = std::max(maior, f); ++n; } float r = n ? 0.45f * s / float(n) + 0.55f * float(maior) / 13.f : mesa[1] >= 0 ? float(forca(mesa[1])) / 13.f : 0.f;
  for (const int v : vaza) r += v == 1 ? 0.18f : v == 0 ? -0.15f : 0.f; if (mesa[0] >= 0 && mesa[1] < 0) r += maior > forca(mesa[0]) ? 0.08f : -0.2f; return std::clamp(r, 0.f, 1.f);
}
void Truco::pensar() {
  const float m = mede(); if (podePedir(1) && ((m > 0.78f && acaso() < 0.6f) || acaso() < 0.05f)) { if (aumentar(1)) { volta = 1; diz("Ele: %s!", nome(pedido)); return; } }
  int q = -1; if (mesa[0] >= 0) { // a menor que ganha; se nenhuma, descarta a pior
    int f0 = forca(mesa[0]), bf = 99; for (int k = 0; k < 3; ++k) if (const int c = mao[1][std::size_t(k)]; c >= 0 && forca(c) > f0 && forca(c) < bf) { bf = forca(c); q = k; }
    if (q < 0) { bf = 99; for (int k = 0; k < 3; ++k) if (const int c = mao[1][std::size_t(k)]; c >= 0 && forca(c) < bf) { bf = forca(c); q = k; } }
  } else { int bf = -1; for (int k = 0; k < 3; ++k) if (const int c = mao[1][std::size_t(k)]; c >= 0) { const int f = forca(c); if (f > bf) { bf = f; q = k; } } }
  if (q < 0) return; mesa[1] = mao[1][std::size_t(q)]; mao[1][std::size_t(q)] = -1; if (mesa[0] < 0) vezDe(0); else { fase = FIM_VAZA; t = 0; }
}
void Truco::update(float dt) {
  t += dt;
  switch (fase) {
  case ELE: if (t > 1.0f) pensar(); break;
  case ESPERA: if (t > 1.2f) { const float m = mede() + (acaso() - 0.5f) * 0.16f; const int v = volta;
    if (m < 0.38f + 0.02f * float(pedido)) { fecharMao(0, true); break; } vale = pedido; donoPedido = 0; if (m > 0.86f && vale < 12 && aumentar(1)) { volta = v; diz("Ele: %s!", nome(pedido)); break; } pedido = 0; diz("Ele aceitou. Vale %d", vale); vezDe(v); } break;
  case FIM_VAZA: if (t > 1.3f) fecharVaza(); break;
  case FIM_MAO: if (t > 2.0f) dar(); break;
  default: break;
  }
}
