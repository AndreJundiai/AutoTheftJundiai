#include "game/Fofoca.hpp"
#include <utility>

namespace Fofoca {
Versao distorce(Mania m, Versao v) {
  switch (m) {
    case Mania::DOBRA: v.numero *= 2; break;
    case Mania::MAIS_CINCO: v.numero += 5; break;
    case Mania::TROCA_LUGAR: v.lugar = (v.lugar + 1) % LUGARES; break;
    case Mania::CULPA_VIZINHO: if (v.quem >= 0) v.quem = (v.quem + 1) % N; break;
    case Mania::ESCONDE_NOME: v.quem = ALGUEM; break;
    case Mania::ADIANTA_DIA: v.dia = (v.dia + 1) % DIAS; break;
  }
  return v;
}

bool desfaz(Mania m, const Versao &v, Versao &a) {
  a = v;
  switch (m) {
    case Mania::DOBRA: if (v.numero % 2) return false; a.numero /= 2; break;
    case Mania::MAIS_CINCO: if (v.numero <= 5) return false; a.numero -= 5; break;
    case Mania::TROCA_LUGAR: a.lugar = (v.lugar + LUGARES - 1) % LUGARES; break;
    case Mania::CULPA_VIZINHO: if (v.quem >= 0) a.quem = (v.quem + N - 1) % N; break;
    case Mania::ESCONDE_NOME: if (v.quem != ALGUEM) return false; a.quem = QUALQUER; break;
    case Mania::ADIANTA_DIA: a.dia = (v.dia + DIAS - 1) % DIAS; break;
  }
  return true;
}

bool bate(const Versao &a, const Versao &b) {
  return a.numero == b.numero && a.lugar == b.lugar && a.dia == b.dia && (a.quem == b.quem || a.quem == QUALQUER || b.quem == QUALQUER);
}

void Partida::nova(std::uint32_t semente, bool primeira) {
  rng = semente * 2654435761u ^ 0x9e3779b9u; if (!rng) rng = 1;
  for (int k = 0; k < 8; ++k) sorteia(2);
  m = {}; fase = Fase::INVESTIGA; confianca = aj.confianca; tempo = 0; transmissoes = seguradas = erros = 0; reagiu = false;
  std::array<Mania, MANIAS> ms;
  for (int i = 0; i < MANIAS; ++i) ms[std::size_t(i)] = Mania(i);
  if (!primeira) for (int i = MANIAS - 1; i > 0; --i) std::swap(ms[std::size_t(i)], ms[sorteia(std::uint32_t(i + 1))]);
  for (int i = 0; i < N; ++i) m[std::size_t(i)].mania = ms[std::size_t(i)];
  impostor = int(sorteia(N));
  // números em que dobrar e somar cinco nunca dão o mesmo resultado (n ≠ 5)
  static constexpr int NUM[] = {3, 4, 6, 7, 8};
  fato = {int(sorteia(N)), NUM[sorteia(5)], int(sorteia(LUGARES)), int(sorteia(DIAS))};
  do { original = {int(sorteia(N)), NUM[sorteia(5)], int(sorteia(LUGARES)), int(sorteia(DIAS))}; } while (original.quem == impostor || original == fato);
  Morador &I = m[std::size_t(impostor)];
  I.sabe = true; I.ouviu = original; I.disse = distorce(I.mania, original);
}

void Partida::perde(float q) {
  confianca -= q;
  if (confianca > 100) confianca = 100;
  if (confianca <= 0) { confianca = 0; if (fase == Fase::INVESTIGA || fase == Fase::LIMPA) fase = Fase::FINAL_RUIM; }
}

void Partida::passar(float seg) {
  if (fase != Fase::INVESTIGA && fase != Fase::LIMPA) return;
  tempo += seg; perde(aj.porMinuto * seg / 60.f);
}

bool Partida::fecha(int i) const {
  const Morador &a = m[std::size_t(i)];
  Versao antes;
  if (a.alega < 0 || !desfaz(a.mania, a.disse, antes)) return false;
  const Morador &f = m[std::size_t(a.alega)];
  return f.sabe && bate(antes, f.disse);
}

int Partida::peloCalculo(bool soCaderno) const {
  int achado = -1;
  for (int i = 0; i < N; ++i) {
    const Morador &a = m[std::size_t(i)];
    if (!a.sabe || (soCaderno && (!a.ouvi || !a.ouviFato || a.alega < 0 || !m[std::size_t(a.alega)].ouvi))) continue;
    if (fecha(i)) continue;
    if (achado >= 0) return -1;
    achado = i;
  }
  return achado;
}

int Partida::maniasPossiveis(int i, Mania *qual) const {
  const Versao r = distorce(m[std::size_t(i)].mania, fato);
  int n = 0;
  for (int k = 0; k < MANIAS; ++k) if (distorce(Mania(k), fato) == r) { ++n; if (qual) *qual = Mania(k); }
  return n;
}

int Partida::encontro(int a, int b, int lugar) {
  if (a == b || a < 0 || b < 0) return -1;
  for (int k = 0; k < 2; ++k, std::swap(a, b)) { // o segredo e o boato contra o jogador só saem da boca do impostor
    Morador &A = m[std::size_t(a)], &B = m[std::size_t(b)];
    if (a == impostor && fase == Fase::INVESTIGA) {
      if (A.isca >= 0 && B.retorno < 0) B.retorno = A.isca;
      if (reagiu && !B.contraVoce) { B.contraVoce = true; perde(aj.contraMim); }
    }
  }
  if (fase != Fase::INVESTIGA) return -1;
  if (m[std::size_t(b)].sabe) std::swap(a, b);
  Morador &A = m[std::size_t(a)], &B = m[std::size_t(b)];
  if (!A.sabe || B.sabe || B.prevenido) return -1;
  const Morador antes = B;
  B.sabe = true; B.ouviu = A.disse; B.disse = distorce(B.mania, B.ouviu); B.fonte = B.alega = a; B.lugar = lugar;
  // a conta tem de continuar valendo: nenhuma frase pode servir de desculpa para o impostor
  const Morador &I = m[std::size_t(impostor)];
  Versao v; bool ok = fecha(b);
  if (desfaz(I.mania, I.disse, v)) for (int i = 0; i < N && ok; ++i) if (i != impostor && m[std::size_t(i)].sabe && bate(v, m[std::size_t(i)].disse)) ok = false;
  if (!ok) { B = antes; ++seguradas; return -1; } // "não deu tempo de contar": tenta de novo com outra pessoa
  ++transmissoes; perde(aj.espalhou);
  return b;
}

bool Partida::desconfia(int i) {
  Morador &a = m[std::size_t(i)];
  if (!a.contraVoce || a.avisouContra) return false;
  a.avisouContra = true; return true;
}

bool Partida::perguntar(int i) {
  Morador &a = m[std::size_t(i)];
  if (!a.sabe) return false;
  if (i == impostor && a.alega < 0) { // aponta um inocente, de preferência alguém que já sabe
    int n = 0, op[N];
    for (int k = 0; k < N; ++k) if (k != impostor && m[std::size_t(k)].sabe) op[n++] = k;
    if (!n) for (int k = 0; k < N; ++k) if (k != impostor) op[n++] = k;
    a.alega = op[sorteia(std::uint32_t(n))];
  }
  a.ouvi = true;
  if (a.retorno >= 0) a.ouviRetorno = true;
  int ouvidos = 0; for (const Morador &k : m) ouvidos += k.ouvi;
  if (ouvidos >= aj.reageCom) reagiu = true;
  return true;
}

bool Partida::prevenir(int i) {
  Morador &a = m[std::size_t(i)];
  if (a.sabe || a.prevenido || fase != Fase::INVESTIGA) return false;
  a.prevenido = true; perde(-aj.preveniu); return true;
}

bool Partida::iscar(int i) {
  Morador &a = m[std::size_t(i)];
  if (a.isca >= 0 || a.fora || fase != Fase::INVESTIGA) return false;
  a.isca = i; perde(aj.isca); return true; // cada um recebe um segredo diferente (o de número i)
}

Resultado Partida::acusar(int i) {
  if (fase != Fase::INVESTIGA || m[std::size_t(i)].fora) return Resultado::NADA;
  if (i != impostor) { m[std::size_t(i)].fora = true; ++erros; reagiu = true; perde(aj.erroAcusar); return Resultado::ERRADO; }
  m[std::size_t(i)].fora = true; fase = Fase::LIMPA;
  for (int k = 0; k < 200; ++k) { verdade = {impostor, 11 + int(sorteia(12)), int(sorteia(LUGARES)), int(sorteia(DIAS))}; if (temContraBoato()) break; }
  return Resultado::CERTO;
}

int Partida::confidente(int x) const {
  for (int k = 1; k < N; ++k) { const int c = (x + k) % N; if (!m[std::size_t(c)].fora) return c; }
  return -1;
}

Versao Partida::chegaNaBanca(int x, const Versao &v) const {
  const int c = confidente(x);
  const Versao a = distorce(m[std::size_t(x)].mania, v);
  return c < 0 ? a : distorce(m[std::size_t(c)].mania, a);
}

Resultado Partida::contraBoato(int x, const Versao &v) {
  if (fase != Fase::LIMPA || m[std::size_t(x)].fora) return Resultado::NADA;
  if (chegaNaBanca(x, v) == verdade) { fase = Fase::FINAL_BOM; return Resultado::CERTO; }
  perde(aj.erroContra); return Resultado::ERRADO;
}

bool Partida::temContraBoato(int *px, Versao *pv) const {
  for (int x = 0; x < N; ++x) {
    if (m[std::size_t(x)].fora) continue;
    const int c = confidente(x);
    Versao a, b;
    if (c < 0 || !desfaz(m[std::size_t(c)].mania, verdade, a) || !desfaz(m[std::size_t(x)].mania, a, b) || b.quem < 0) continue;
    if (!(chegaNaBanca(x, b) == verdade)) continue;
    if (px) *px = x;
    if (pv) *pv = b;
    return true;
  }
  return false;
}
}
