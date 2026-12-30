#include "game/Salvo.hpp"
#include "raylib.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <system_error>

namespace Salvo {
static bool lerDe(const std::string &arquivo, Dados &d) {
  char *txt = FileExists(arquivo.c_str()) ? LoadFileText(arquivo.c_str()) : nullptr;
  if (!txt) return false;
  Dados n; char id[48] = "", dec[400] = "";
  const int lidos = std::sscanf(txt, "missao=%d dinheiro=%f visitados=%llu id=%47s decisoes=%399s", &n.missao, &n.dinheiro, &n.visitados, id, dec);
  if (const char *q = std::strstr(txt, " divida=")) n.divida = float(std::atof(q + 8)); // campo novo: arquivos antigos não têm
  if (const char *q = std::strstr(txt, " dia=")) n.dia = std::atoi(q + 5);
  if (const char *q = std::strstr(txt, " hora=")) n.hora = float(std::atof(q + 6));
  if (const char *q = std::strstr(txt, " casa=")) { int c = 0; if (std::sscanf(q + 6, "%d,%f,%f", &c, &n.casaX, &n.casaZ) == 3) n.casa = c != 0; }
  if (const char *q = std::strstr(txt, " casa2=")) n.casaCentro = std::atoi(q + 7) != 0;
  if (const char *q = std::strstr(txt, " radio=")) { int r = 1; if (std::sscanf(q + 7, "%d,%d,%d", &n.estacao, &n.volume, &r) == 3) n.radio = r != 0; }
  if (const char *q = std::strstr(txt, " voo=")) std::sscanf(q + 5, "%d,%d", &n.voo, &n.passagem);
  if (const char *q = std::strstr(txt, " hosp=")) n.hospital = float(std::atof(q + 6));
  if (const char *q = std::strstr(txt, " fome=")) n.fome = float(std::atof(q + 6));
  if (char v[260] = ""; const char *q = std::strstr(txt, " veiculos=")) if (std::sscanf(q + 10, "%259s", v) == 1) n.veiculos = v;
  if (char v[160] = ""; const char *q = std::strstr(txt, " viagem=")) if (std::sscanf(q + 8, "%159s", v) == 1) n.viagem = v;
  if (char v[48] = ""; const char *q = std::strstr(txt, " visual=")) if (std::sscanf(q + 8, "%47s", v) == 1) n.visual = v;
  if (char v[160] = ""; const char *q = std::strstr(txt, " economia=")) if (std::sscanf(q + 10, "%159s", v) == 1) n.economia = v;
  if (char v[160] = ""; const char *q = std::strstr(txt, " shopping=")) if (std::sscanf(q + 10, "%159s", v) == 1) n.shopping = v;
  if (char v[480] = ""; const char *q = std::strstr(txt, " imoveis=")) if (std::sscanf(q + 9, "%479s", v) == 1) n.imoveis = v;
  if (char v[320] = ""; const char *q = std::strstr(txt, " trabalhos=")) if (std::sscanf(q + 11, "%319s", v) == 1) n.trabalhos = v;
  if (static char v[4000]; const char *q = std::strstr(txt, " oficio=")) if (std::sscanf(q + 8, "%3999s", v) == 1) n.oficio = v;
  if (char v[160] = ""; const char *q = std::strstr(txt, " passatempos=")) if (std::sscanf(q + 13, "%159s", v) == 1) n.passatempos = v;
  if (char v[100] = ""; const char *q = std::strstr(txt, " evolucao=")) if (std::sscanf(q + 10, "%99s", v) == 1) n.evolucao = v;
  if (static char v[6000]; const char *q = std::strstr(txt, " quedas=")) if (std::sscanf(q + 8, "%5999s", v) == 1) n.quedas = v;
  UnloadFileText(txt);
  if (lidos < 2) return false;
  n.id = id; n.decisoes = dec; d = n;
  return true;
}

bool ler(const std::string &arquivo, Dados &d) { return lerDe(arquivo, d) || lerDe(arquivo + ".novo", d); }

bool gravar(const std::string &arquivo, const Dados &d) {
  const std::string novo = arquivo + ".novo";
  static char linha[13000];
  std::snprintf(linha, sizeof linha, "missao=%d dinheiro=%.2f visitados=%llu id=%s%s%s divida=%.2f dia=%d hora=%.2f casa=%d,%.1f,%.1f radio=%d,%d,%d voo=%d,%d hosp=%.2f fome=%.0f%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s\n", d.missao, double(d.dinheiro), d.visitados, d.id.c_str(), d.decisoes.empty() ? "" : " decisoes=", d.decisoes.c_str(), double(d.divida), d.dia, double(d.hora), int(d.casa), double(d.casaX), double(d.casaZ), d.estacao, d.volume, int(d.radio), d.voo, d.passagem, double(d.hospital), double(d.fome), d.casaCentro ? " casa2=1" : "", d.veiculos.empty() ? "" : " veiculos=", d.veiculos.c_str(), d.viagem.empty() ? "" : " viagem=", d.viagem.c_str(), d.economia.empty() ? "" : " economia=", d.economia.c_str(), d.visual.empty() ? "" : " visual=", d.visual.c_str(), d.shopping.empty() ? "" : " shopping=", d.shopping.c_str(), d.imoveis.empty() ? "" : " imoveis=", d.imoveis.c_str(), d.trabalhos.empty() ? "" : " trabalhos=", d.trabalhos.c_str(), d.oficio.empty() ? "" : " oficio=", d.oficio.c_str(), d.passatempos.empty() ? "" : " passatempos=", d.passatempos.c_str(), d.evolucao.empty() ? "" : " evolucao=", d.evolucao.c_str(), d.quedas.empty() ? "" : " quedas=", d.quedas.c_str());
  if (!SaveFileText(novo.c_str(), linha)) return false;
  Dados volta; // confere antes de trocar: disco cheio pode gravar só um pedaço
  if (!lerDe(novo, volta) || !(volta == d)) return false;
  std::error_code erro;
  std::filesystem::rename(novo, arquivo, erro); // troca de uma vez, também no Windows
  if (erro) TraceLog(LOG_WARNING, "RJ: jogo nao salvo: %s", erro.message().c_str());
  return !erro;
}

void apagar(const std::string &arquivo) { std::error_code e; std::filesystem::remove(arquivo, e); std::filesystem::remove(arquivo + ".novo", e); }
}
