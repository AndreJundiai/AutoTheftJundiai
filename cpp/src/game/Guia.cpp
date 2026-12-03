#include "game/Guia.hpp"
#include <nlohmann/json.hpp>
#include <cstdio>
#include <fstream>

std::string Guia::semAcento(const std::string &s) {
  // troca as letras acentuadas do português (UTF-8, 2 bytes) pela letra sem acento; o resto vai para minúscula
  static const char *de[] = {"á", "à", "â", "ã", "ä", "é", "ê", "è", "í", "ì", "ó", "ô", "õ", "ò", "ú", "ü", "ù", "ç", "Á", "À", "Â", "Ã", "É", "Ê", "Í", "Ó", "Ô", "Õ", "Ú", "Ç"};
  static const char para[] = "aaaaaeeeiioooouuucaaaaeeiooouc";
  std::string o; o.reserve(s.size());
  for (std::size_t i = 0; i < s.size();) {
    bool ok = false;
    if ((unsigned char)s[i] >= 0xC0 && i + 1 < s.size())
      for (int k = 0; k < 30; ++k) if (s[i] == de[k][0] && s[i + 1] == de[k][1]) { o += para[k]; i += 2; ok = true; break; }
    if (!ok) { o += char(std::tolower((unsigned char)s[i])); ++i; }
  }
  return o;
}

std::string Guia::ascii(const std::string &s) {
  static const char *de[] = {"á", "à", "â", "ã", "ä", "é", "ê", "è", "í", "ì", "ó", "ô", "õ", "ò", "ú", "ü", "ù", "ç", "Á", "À", "Â", "Ã", "É", "Ê", "Í", "Ó", "Ô", "Õ", "Ú", "Ç", "²", "·", "–", "—"};
  static const char para[] = "aaaaaeeeiioooouuucAAAAEEIOOOUC2.--";
  std::string o; o.reserve(s.size());
  for (std::size_t i = 0; i < s.size();) {
    bool ok = false;
    if ((unsigned char)s[i] >= 0xC0 && i + 1 < s.size())
      for (int k = 0; k < 34; ++k) {
        const std::size_t n = std::char_traits<char>::length(de[k]);
        if (s.compare(i, n, de[k]) == 0) { o += para[k]; i += n; ok = true; break; }
      }
    if (!ok) { if ((unsigned char)s[i] < 0x80) o += s[i]; ++i; }
  }
  return o;
}

bool Guia::load(const std::string &path) {
  std::ifstream f(path);
  if (!f) { std::fprintf(stderr, "ATJ: nao achei %s\n", path.c_str()); return false; }
  const nlohmann::json j = nlohmann::json::parse(f, nullptr, false);
  if (j.is_discarded() || !j.contains("lugares")) return false;
  for (const auto &l : j["lugares"]) {
    Lugar L;
    L.id = l.value("id", ""); L.nome = l.value("nome", ""); L.categoria = l.value("categoria", ""); L.texto = l.value("texto", "");
    if (l.contains("placa") && l["placa"].is_array()) { L.placa1 = l["placa"][0].get<std::string>(); if (l["placa"].size() > 1) L.placa2 = l["placa"][1].get<std::string>(); }
    L.raioKm = l.value("raio_km", 0.f); L.raioMinKm = l.value("raio_min_km", 0.f);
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
