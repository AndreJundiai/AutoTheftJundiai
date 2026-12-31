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
/** Voz do motor de cada veículo (tabela em game/Timbres.hpp). */
struct Timbre {
  float agudo = 1;     // rotação: 1 = carro; moto gira mais alto, caminhão e trator mais baixo
  float diesel = 0;    // 0..1: batida seca do motor a diesel
  float marcha = 28;   // km/h por marcha
  float volume = 1;    // 0 = sem motor
  bool corrente = false; // bicicleta: catraca quando não pedala e campainha no lugar da buzina
};
void update(float vel, float acel, bool dirigindo, float sirene, bool buzina, const Timbre &t = {});
void batida(float intensidade); // 0..1
/** Golpe no corpo: soco, chute, empurrão (0..1). */
void golpe(float forca);
/** Água: braçada (~0,25), passo no raso (~0,15) ou o tombo na água (1). */
void agua(float forca);
/** Tiro ao longe ou perto (0..1) e o toque curto de sirene quando a polícia acha o jogador. */
void tiro(float perto);
void apito();
/** Explosão: `perto` 0..1; o som chega depois de `atraso` s. */
void explosao(float perto, float atraso);
/** Fogo estalando, 0..1: chamar todo quadro (0 = apagou). */
void fogo(float forca);
void algema();
/** Hélice do helicóptero, 0..1: chamar todo quadro. */
void helice(float forca);
/** Avião perto: 0..1 e o giro do motor (0 = lento, 1 = tudo). Chamar todo quadro. */
void aviao(float forca, float giro);
/** Voz de animal: 0 cachorro, 1 gato, 2 pombo. */
void bicho(int tipo);
/** Alguém tossindo por perto. */
void tosse();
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
/** Trovão que acabou de chegar (0..1): perto estala e ronca, longe só ronca. */
void trovao(float forca);
/** Carros passando por perto: `forca` 0..1 (distância) e `vel` do mais audível, em m/s. */
void transito(float forca, float vel);
/** Entrou na cidade: fica mudo enquanto o carregamento engasga e abre aos poucos quando os quadros firmam (`quadro` a cada quadro). */
void entrando();
void quadro(float dt);
void ligar(bool sim);
}
