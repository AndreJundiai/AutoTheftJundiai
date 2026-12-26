#pragma once
#include "raylib.h"
/**
 * AERONAVES: modelos originais feitos em código (sem marca de fabricante nem de companhia): monomotor, bimotor de passageiros e helicóptero.
 * Origem no chão, entre as rodas; frente para +z. Uma malha por tipo, compartilhada; hélices à parte (giram).
 */
namespace Aeronaves {
enum Tipo : int { MONOMOTOR, BIMOTOR, HELICOPTERO, N_TIPOS };
void criar(const Shader &mundo);
void descarregar();
bool pronto();
/** Metros da ponta do nariz à cauda / de asa a asa / do chão ao meio do corpo. */
struct Medida { float comprimento, largura, altura; };
Medida medida(int tipo);
/** `giro`: ângulo da hélice (rad); `luz`: pisca-pisca e luzes de navegação (0 = de dia, 1 = noite). `cor`: faixa e cauda. */
void desenhar(int tipo, int cor, const Matrix &m, float giro, float luz, float tempo);
}
