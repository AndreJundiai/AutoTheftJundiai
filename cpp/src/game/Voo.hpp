#pragma once
#include "core/Entrada.hpp"
#include "physics/Physics.hpp"
#include "raylib.h"
#include <cmath>
class Streamer;
/** AJUSTE DO VOO (dados): arcade, com peso. Quer mais fácil? Suba `giro` e baixe `decola`. */
struct AjusteVoo {
  float forca = 5.2f, maxima = 62.f, freio = 7.f;                       // avião: m/s², m/s, m/s² no chão
  float decola = 25.f, estol = 19.f, bico = 0.42f, asa = 0.85f, giro = 1.7f; // m/s para sair do chão · abaixo disto afunda · rad de subida · rad de inclinação · quanto a curva é mais fechada que a real
  float heliMax = 38.f, heliForca = 9.f, heliSobe = 8.f, heliGiro = 1.1f; // helicóptero: m/s, m/s², m/s, rad/s
  float teto = 430.f, pousoForte = 5.5f, batida = 9.f;                  // m acima do chão · m/s de descida que quebra · m/s contra parede que quebra
};
/**
 * VOO: avião pequeno e helicóptero pilotados pelo jogador, e o piloto automático das cenas de viagem. Física própria em passo de quadro
 * limitado (sem corpo do Jolt): chão pelo relevo e prédios por raios. O jogo leva o jogador junto (o mapa carrega em volta dele).
 */
class Voo {
public:
  enum Fim : int { NADA, CAIU, SAIU };
  AjusteVoo aj;
  bool ativo = false, auto_ = false; int tipo = 0, cor = 0;
  Vector3 p{}; float yaw = 0, pitch = 0, roll = 0, vel = 0, vy = 0, lado = 0, motor = 0, giro = 0; bool noChao = true;
  float altura = 0, teto = 0, tempoNoAr = 0, descida = 0; int pousos = 0, decolagens = 0; // altura: m acima do chão
  Vector3 choque{}; bool parede = false; // da última queda: onde bateu e se foi em algo de pé
  Vector2 centro{}; float limite = 14000.f; // o mapa onde se voa: perto da beira, a aeronave vira sozinha
  void comecar(int tipo_, int cor_, Vector3 onde, float rumo);
  /** Já no ar, para as cenas: o piloto automático sobe até `sobeAte` m e vira devagar. */
  void cena(int tipo_, int cor_, Vector3 onde, float rumo, float velocidade, bool chao, float curva);
  /** `acelera`/`freia`: botões (no helicóptero, sobe e desce). */
  Fim update(float dt, const FrameInput &in, bool acelera, bool freia, const Streamer *mapa, const Physics &phys);
  void camera(Camera3D &cam, float dt, float olhaYaw, float olhaPitch);
  Matrix matriz() const;
  void desenhar(float luz, float tempo) const;
  bool protegido = false; // dentro das nuvens, na troca de cidade: nada em que bater
  /** Muda de lugar sem o jogador notar: a câmera vai junto. */
  void levar(Vector3 n) { camP = {camP.x + n.x - p.x, camP.y + n.y - p.y, camP.z + n.z - p.z}; p = n; }
  void girar(float rumo) { if (std::fabs(rumo - yaw) > 1e-3f) { yaw = rumo; camPosta = false; } }
  void encerrar() { protegido = false; ativo = auto_ = false; }
  float kmh() const { return vel * 3.6f; }
  bool podeSair() const { return noChao && vel < 2.f; }
private:
  float chao = 0, curvaAuto = 0; bool camPosta = false; Vector3 camP{};
  bool bateu(Vector3 de, Vector3 para, const Physics &phys, Vector3 *onde = nullptr) const;
};
