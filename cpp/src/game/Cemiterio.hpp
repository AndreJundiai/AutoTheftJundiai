#pragma once
#include "game/Quedas.hpp"
#include "map/Jazigos.hpp"
#include "raylib.h"
#include "render/Hud.hpp"
class Multidao; class PlacesIndex;
/**
 * CEMITÉRIO: onde ficam as vítimas das quedas (game/Quedas). O lugar é o cemitério do mapa, numa quadra reservada (map/Jazigos). No dia seguinte à queda há a
 * despedida, com caixão fechado e gente em silêncio; às 11 h a terra cobre. Depois quem conta a passagem do tempo é o lugar: a terra assenta, as flores
 * murcham, a grama cresce e a pedra envelhece. O corpo nunca aparece. Aqui não há violência, prêmio nem deboche.
 */
class Cemiterio {
public:
  static constexpr int PAINEL = 42; static constexpr float PAZ = 60.f, INICIO = 9.f, COBRE = 11.f, FIM = 13.f; // horas da despedida
  enum Fase : int { ESPERA, DESPEDIDA, TERRA, MURCHA, PEDRA, GRAMA, ANTIGA };
  int lugarNoIndice = -1;
  void criar(const Shader &mundo); void descarregar();
  /** Uma vez por quadro, na rua. */
  void update(float dt, Vivo &v, const Streamer &mapa, const PlacesIndex &idx, const Quedas &q, bool fora);
  /** Para o GPS: a quadra, ou o lugar do cemitério no mapa enquanto ela não carregou. */
  bool onde(const PlacesIndex &idx, float &x, float &z) const;
  bool achou() const { return ok; } const CampoSanto &quadra() const { return campo; }
  bool paz(float x, float z) const { return ok && (x - campo.x) * (x - campo.x) + (z - campo.z) * (z - campo.z) < PAZ * PAZ; }
  const char *dica() const { return perto >= 0 ? "ler a lápide" : nullptr; }
  bool aperta(Vivo &v, const Quedas &q); void escolha(int op, Vivo &v, Quedas &q);
  static Fase fase(const Quedas::Vitima &v, float relogio);
  static const char *tempo(Fase f);
  void desenhar(Vector3 cam, const Quedas &q, float relogio, Multidao &md) const;
  void hud(const Hud::Fontes &f, float W, float H, const Quedas &q) const;
private:
  bool ok = false; CampoSanto campo; int perto = -1, lida = -1; float t = 0, tProcura = 0, tSilencio = 0; bool avisou = false; Material mat{};
  enum Peca : int { MONTE, MONTE_BAIXO, RELVA, ESTACA, LAPIDE, LAPIDE_VELHA, FLORES, SECAS, CAIXAO, MEMORIAL, N_PECAS }; Mesh peca[N_PECAS]{};
};
