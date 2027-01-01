#pragma once
#include "raylib.h"
#include <cmath>
#include <string>
#include <vector>
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>

class Physics;
struct RoadPiece;

/**
 * EMPÓRIO DOM OLÍVIO — Rua do Retiro, Jundiaí (porte do src/map/Emporio.js do jogo web).
 *
 * Exterior: caixa grande e baixa de painéis cinza-claros com juntas em "V", platibanda branca, marquise vermelha
 * em duas fachadas com vitrine embaixo, letreiro "EMPÓRIO / DOM / olivio" nas duas fachadas, jardim vertical na
 * quina, sebe sobre muro de pedra junto à calçada e estacionamentos dos dois lados com palmeiras.
 * Interior (entra-se a pé pelo vão da porta): piso cerâmico, teto com luminárias, gôndolas com produtos,
 * hortifruti, padaria, açougue, geladeiras de bebidas e 6 caixas.
 *
 * Coordenadas locais: x ao longo da rua, +z aponta para a rua; a fachada fica em z = 0 e o prédio ocupa z ∈ [−D, 0].
 * Toda a geometria vem de código, numa textura-atlas gerada na hora (sem arquivos novos): 3 malhas (fora, dentro,
 * vidro) = 3 desenhos por quadro.
 */
namespace DomCfg {
constexpr float W = 80, D = 50, H = 12, IH = 7.2f, LOT = 30, SET = 16; // largura, fundo, altura, pé-direito, estacionamento, recuo
}

/** Onde o Empório fica: centro da fachada (x,z), giro h (local +z → rua) e altura do piso y. */
struct DomPose {
  bool ok = false;
  float x = 0, z = 0, h = 0, y = 0;
  float regX = 0, regZ = 0; // centro do bairro (de onde se procurou): interiores e parques exploráveis contam a distância daqui, não da loja
  float c = 1, s = 0; // cos/sen do giro (consulta de altura do relevo chama isto muitas vezes)
  void girar(float a) { h = a; c = std::cos(a); s = std::sin(a); }
  /** Ponto local → mundo. */
  void mundo(float lx, float lz, float &wx, float &wz) const {
    wx = x + lx * c + lz * s; wz = z - lx * s + lz * c;
  }
  /** Mundo → local. */
  void local(float wx, float wz, float &lx, float &lz) const {
    const float dx = wx - x, dz = wz - z;
    lx = dx * c - dz * s; lz = dx * s + dz * c;
  }
  /** Dentro da área do Empório + estacionamentos (os prédios genéricos do mapa saem daí)? `pad` alarga. */
  /** Embaixo do telhado da loja (não chove). */
  bool noPredio(float wx, float wz) const {
    if (!ok) return false;
    float lx, lz; local(wx, wz, lx, lz);
    return std::fabs(lx) < DomCfg::W / 2 && lz > -DomCfg::D && lz < 0.f;
  }
  bool naArea(float wx, float wz, float pad = 0) const {
    if (!ok) return false;
    float lx, lz; local(wx, wz, lx, lz);
    return std::fabs(lx) < DomCfg::W / 2 + DomCfg::LOT + 2 + pad && lz > -DomCfg::D - 8 - pad && lz < DomCfg::SET - 4.5f + pad;
  }
  /** Distância (m) até a área nivelada (0 dentro): o relevo em volta é suavizado. */
  float foraDaArea(float wx, float wz) const {
    float lx, lz; local(wx, wz, lx, lz);
    const float dx = std::fmax(0.f, std::fabs(lx) - (DomCfg::W / 2 + DomCfg::LOT + 2));
    const float dz = std::fmax(0.f, std::fmax(-DomCfg::D - 8 - lz, lz - (DomCfg::SET - 4)));
    return std::sqrt(dx * dx + dz * dz);
  }
  /**
   * Acha o lugar: ao longo da Rua do Retiro (nome com "Retiro"), dos dois lados, a loja recuada SET metros do eixo, no ponto mais
   * perto de (sx,sz) em que nenhuma rua do mapa passa por dentro do prédio (antes ela ficava em cima da Avenida Manoela).
   */
  static DomPose achar(const std::vector<RoadPiece> &pistas, const std::vector<std::string> &nomes, float sx, float sz);
};

class Emporio {
public:
  /** Monta malhas, textura e colisão (fora do laço: aloca à vontade). `fonte` desenha o letreiro e as placas. */
  bool build(const DomPose &p, Physics &phys, const Shader &fog, const Font &fonte);
  void unload(Physics &phys);
  /** Desenha as partes opacas (interior só perto da câmera). */
  void draw(Vector3 cam) const;
  /** Vitrine de vidro: depois de tudo o que é opaco (transparente). */
  void drawVidro(Vector3 cam) const;
  /** Passada da sombra (só o exterior). */
  void drawCasters(const Shader &depth) const;
  bool pronto() const { return pose.ok && fora.meshCount > 0; }
  const DomPose &onde() const { return pose; }
  /** Pontos de jogo no mundo: caixa (onde se paga), porta e onde o André começa (com o giro da câmera). */
  static constexpr int CAIXAS_ABERTOS = 3; // dos 6, os que têm atendente (game/EmporioVivo)
  /** Onde o cliente fica para pagar no caixa `k`: do lado de fora da esteira, com o pé no chão livre. */
  void caixa(float &x, float &z, int k = 0) const { pose.mundo(7.05f + 4.2f * float(k), -6.7f, x, z); }
  void porta(float &x, float &z) const { pose.mundo(0, 2.5f, x, z); }
  void inicio(float &x, float &z) const { pose.mundo(-2, DomCfg::SET - 9.5f, x, z); }
  /** Pracinha (à esquerda da entrada) e mesas da frente (à direita), em metros locais. */
  static constexpr float PRACA_X = -29.f, PRACA_Z = 3.7f, MESA_X = 19.f, MESA_VAO = 4.2f, MESA_Z = 5.1f; static constexpr int MESAS = 4;
  /** Balcão do pão: onde o cliente fica. */
  void padaria(float &x, float &z) const { pose.mundo(-23.5f, -42.85f, x, z); }
  /** Vagas dos dois estacionamentos (2 pátios × 2 fileiras de 12, costas com costas): meio da vaga, piso e rumo do carro. Da mais perto da porta para a mais longe. */
  static constexpr int VAGAS = 96;
  void vaga(int k, float &x, float &z, float &rumo) const {
    const int col = k / 8, r = k % 8; const float lado = r & 1 ? -1.f : 1.f, fila = float((r >> 1) & 1), fundo = float(r >> 2);
    const float perto = lado > 0 ? DomCfg::W / 2 : -DomCfg::W / 2 - 4; // beira do pátio junto da loja
    pose.mundo(perto + lado * (0.06f + 2.49f * (float(col) + 0.5f)), -21.f * fundo - 2.5f - 5.f * fila, x, z); rumo = pose.h + (fila > 0 ? PI : 0.f);
  }
  /** Lâmpadas da marquise que iluminam a calçada à noite; devolve quantas. */
  int lampadas(Vector3 *v) const { int n = 0; for (float x : {-20.f, -4.f, 4.f, 20.f}) { v[n].y = pose.y + 3.f; pose.mundo(x, 2.2f, v[n].x, v[n].z); ++n; } return n; }
  /** Giro (yaw da câmera) para o André começar olhando a fachada. */
  float giroOlhandoLoja() const { return pose.h; }
  float alcance = 900.f; // distância de desenho (m): a névoa opaca da qualidade em uso
private:
  bool naCamera(Vector3 cam, float d) const;
  DomPose pose;
  Model fora{}, dentro{}, vidro{};
  Texture2D atlas{};
  std::vector<JPH::BodyID> corpos;
};
