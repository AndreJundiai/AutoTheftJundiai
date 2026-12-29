#include "game/Guia.hpp"
#include "raylib.h"
#include <nlohmann/json.hpp>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace {
const char *ACENTOS[] = {"á", "à", "â", "ã", "ä", "é", "ê", "è", "í", "ì", "ó", "ô", "õ", "ò", "ú", "ü", "ù", "ç", "Á", "À", "Â", "Ã", "É", "Ê", "Í", "Ó", "Ô", "Õ", "Ú", "Ç", "²", "·", "–", "—"};
const char SEM_ACENTO[] = "aaaaaeeeiioooouuucAAAAEEIOOOUC2.--";
// troca acentos (UTF-8) pela letra simples; minusc: tudo minúsculo e só as 30 letras; senão também ², ·, –, —
std::size_t converte(const char *s, std::size_t n, char *o, std::size_t cap, bool minusc) {
  std::size_t k = 0;
  const int nAc = minusc ? 30 : 34;
  for (std::size_t i = 0; i < n && k + 1 < cap;) {
    bool ok = false;
    if ((unsigned char)s[i] >= 0xC0)
      for (int a = 0; a < nAc; ++a) {
        const std::size_t L = std::strlen(ACENTOS[a]);
        if (i + L <= n && std::memcmp(s + i, ACENTOS[a], L) == 0) {
          const char c = SEM_ACENTO[a]; o[k++] = minusc ? char(std::tolower((unsigned char)c)) : c; i += L; ok = true; break;
        }
      }
    if (ok) continue;
    if (minusc) o[k++] = char(std::tolower((unsigned char)s[i]));
    else if ((unsigned char)s[i] < 0x80) o[k++] = s[i];
    ++i;
  }
  if (cap) o[k] = 0;
  return k;
}
}

std::size_t Guia::semAcento(const char *s, std::size_t n, char *out, std::size_t cap) { return converte(s, n, out, cap, true); }
std::size_t Guia::ascii(const char *s, std::size_t n, char *out, std::size_t cap) { return converte(s, n, out, cap, false); }

std::size_t Guia::chaveRua(const char *s, char *out, std::size_t cap) {
  static constexpr const char *FORA[] = {"rua", "r", "avenida", "av", "alameda", "al", "travessa", "tv", "rodovia", "rod", "estrada", "estr", "professor", "professora", "prof", "profa", "doutor", "doutora", "dr", "dra", "engenheiro", "eng"};
  char b[128]; std::size_t n = semAcento(s, std::strlen(s), b, sizeof b), o = 0; bool corpo = false; if (!cap) return 0;
  for (std::size_t i = 0; i < n;) { // palavra por palavra
    while (i < n && (b[i] == ' ' || b[i] == '.')) ++i; const std::size_t a = i; while (i < n && b[i] != ' ' && b[i] != '.' && b[i] != ',' && b[i] != '-') ++i;
    const std::size_t t = i - a; bool fora = t == 0; if (t && corpo && b[a] >= '0' && b[a] <= '9') break; // número da casa
    if (!corpo) for (const char *f : FORA) fora = fora || (std::strlen(f) == t && std::strncmp(f, b + a, t) == 0);
    if (!fora) { corpo = true; if (o + t + 2 > cap) break; if (o) out[o++] = ' '; std::memcpy(out + o, b + a, t); o += t; }
    if (i < n && (b[i] == ',' || b[i] == '-')) break;
  }
  out[o] = 0; return o;
}

std::string Guia::semAcento(const std::string &s) {
  std::string o(s.size() + 1, '\0'); o.resize(converte(s.data(), s.size(), o.data(), o.size(), true)); return o;
}
std::string Guia::ascii(const std::string &s) {
  std::string o(s.size() + 1, '\0'); o.resize(converte(s.data(), s.size(), o.data(), o.size(), false)); return o;
}

bool Guia::load(const std::string &path) {
  std::ifstream f(path);
  if (!f) { TraceLog(LOG_ERROR, "RJ: nao achei %s", path.c_str()); return false; }
  const nlohmann::json j = nlohmann::json::parse(f, nullptr, false);
  if (j.is_discarded() || !j.contains("lugares")) return false;
  for (const auto &l : j["lugares"]) {
    Lugar L;
    L.id = l.value("id", ""); L.nome = l.value("nome", ""); L.categoria = l.value("categoria", ""); L.texto = l.value("texto", "");
    if (l.contains("placa") && l["placa"].is_array()) { L.placa1 = l["placa"][0].get<std::string>(); if (l["placa"].size() > 1) L.placa2 = l["placa"][1].get<std::string>(); }
    L.raioKm = l.value("raio_km", 0.f); L.raioMinKm = l.value("raio_min_km", 0.f);
    L.osmWay = l.value("osmWay", 0LL);
    try { L.re = std::regex(semAcento(l.value("busca", "")), std::regex::icase | std::regex::ECMAScript); } catch (...) { continue; }
    L.nomeAscii = ascii(L.nome); L.textoAscii = ascii(L.texto);
    lugares.push_back(std::move(L));
  }
  return !lugares.empty();
}

int Guia::match(const std::string &nome) const {
  const std::string n = semAcento(nome);
  for (std::size_t i = 0; i < lugares.size(); ++i) if (std::regex_search(n, lugares[i].re)) return int(i);
  return -1;
}
