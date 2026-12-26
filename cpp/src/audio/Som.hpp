#pragma once
/**
 * Som 100% procedural (nenhum arquivo de áudio), como no jogo web: motor (harmônicos + ruído, rotação pela
 * velocidade e acelerador), sirene brasileira de dois tons (volume pela distância da viatura), buzina e pancada
 * nas batidas. O áudio roda na thread do raylib/miniaudio (callbacks); o jogo só troca números atômicos por
 * quadro — sem alocação. Sem placa de som (servidor de testes), fica mudo sem erro.
 */
namespace Som {
void init();
void shutdown();
/** Todo quadro: vel (m/s, 0 a pé), acelerador 0..1, dirigindo, distância da viatura mais perto em perseguição (m, <0 = nenhuma), buzina. */
void update(float vel, float acel, bool dirigindo, float sirene, bool buzina, bool moto = false);
void batida(float intensidade); // 0..1
/** Lata raspando na parede, 0..1: chamar todo quadro (0 = parou). */
void raspao(float forca);
/** Pneu cantando no asfalto, 0..1: chamar todo quadro (0 = parou). */
void pneu(float forca);
/** Dinheiro: duas notas que sobem (entrou) ou descem (saiu). */
void dinheiro(bool entrou);
bool ativo();
/** A pé: passos (velocidade em m/s), ambiente da cidade e passarinhos de dia (como o jogo JS). */
void ambiente(float pe, bool noite);
/** Mata em volta, 0..1: cigarras e grilos, vento nas copas, mais pássaros; a cidade some. */
void mata(float forca);
/** Opção do menu: som ligado/desligado (volume geral). */
/** Barulho da chuva (0..1; mais baixo dentro de carro ou prédio). */
void chuva(float forca);
void ligar(bool sim);
}
