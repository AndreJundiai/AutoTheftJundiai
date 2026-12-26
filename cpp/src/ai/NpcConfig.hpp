#pragma once
/**
 * NPC_CONFIG: todos os números do comportamento das pessoas da rua, num lugar só (dados, sem código).
 * Quem usa: ai/Percepcao (sentidos), ai/Peds (movimento e corpo), game/VidaRua (reações) e game/Policia (testemunha).
 */
/** O que pode ser percebido. A ordem é a da tabela `estimulo`. */
enum class Est : int { TIRO, BATIDA, ATROPELO, ROUBO, AGRESSAO, CORPO, SIRENE, N };

/** Corpo do pedestre: atropelamento, esquiva e vida; a reação depende da velocidade do carro (m/s). */
struct NpcCorpo {
  float tropeca = 1.2f;    // 4 km/h: tropeça e sai do caminho
  float derruba = 4.5f;    // 16 km/h: cai e levanta sozinho
  float arremessa = 10.f;  // 36 km/h: é jogado (física) e precisa da ambulância
  float aviso = 0.95f;     // s antes do choque em que a pessoa percebe o carro
  float chancePular = 0.8f, chanceDistraido = 0.3f; // pular para o lado: atento / no celular ou conversando
  float tPulo = 0.55f;     // s do pulo (a distância é a que falta para sair da frente)
  float nasceDe = 22.f, nasceAte = 85.f, somem = 80.f; // m do jogador: onde nascem; além de `somem`, atrás da câmera, saem de cena
  // VIDA: 100 ao nascer. A zero, morre: corpo solto, nenhuma IA, não levanta
  float dano[5] = {0, 13.f, 15.f, 27.f, 4.f};     // por Player::Golpe: -, soco, soco, chute, empurrão
  float derrubaCom[5] = {0, 0.05f, 0.10f, 0.7f, 0.35f}; // chance de ir ao chão
  float desmaiaAbaixo = 32.f, chanceDesmaio = 0.6f, tDesmaio = 14.f; // golpe fraco em quem já está mal: às vezes só apaga
  float danoCarro = 0.5f, danoCarroDe = 1.5f;     // dano = 0,5 × (m/s - 1,5)²
  float socoNoJogador = 7.f, desisteCom = 40.f, tBriga = 14.f; // de quem revida
  float corpoFica = 45.f;                          // s no chão antes de poder sumir (e só fora da vista)
};

struct NpcConfig {
  NpcCorpo corpo;
  // ---- sentidos ----
  float veDia = 40.f, veNoite = 24.f;   // m
  float cosVisao = 0.17f;               // meio ângulo de 80 graus para cada lado
  float colado = 2.5f;                  // m: percebe quem está encostado, mesmo de costas
  float paredeAbafa = 0.45f;            // o som atrás da parede chega a esta fração da distância
  float reacaoDe = 0.2f, reacaoAte = 0.8f; // s entre perceber e reagir (distraído fica perto do máximo)
  int raiosPorQuadro = 8;               // testes de parede por quadro, para todos juntos
  float refaz = 0.3f;                   // s até tentar de novo o que não percebeu
  float lembraCrime = 25.f;             // s em que ainda serve de testemunha
  /** Por acontecimento: até onde se ouve (0 = só vendo), gravidade (0 a 1) e quantos segundos dá para notar. */
  struct Estimulo { float ouve, gravidade, dura; };
  Estimulo estimulo[int(Est::N)] = {
    {95.f, 1.00f, 1.6f},   // TIRO
    {45.f, 0.55f, 3.0f},   // BATIDA
    {30.f, 0.85f, 3.0f},   // ATROPELO
    {18.f, 0.65f, 3.0f},   // ROUBO
    {14.f, 0.60f, 2.2f},   // AGRESSAO
    { 0.f, 0.50f, 45.f},   // CORPO
    {70.f, 0.10f, 2.0f},   // SIRENE
  };
  float urgente = 0.8f;    // daqui para cima interrompe qualquer coisa
  float corpoDepois = 2.5f; // s entre a pessoa cair e o corpo passar a ser "achado" por quem chega
  float junta = 9.f;       // m: tiros seguidos no mesmo lugar são um acontecimento só
  // ---- movimento ----
  float andaMin = 1.0f, andaVar = 0.6f, foge = 4.6f; // m/s
  float preso = 2.f;       // s sem sair do lugar: refaz a rota
  float desiste = 13.f;    // s: pedaço ilhado de calçada; longe do jogador, sai de cena
  float medoVel = 7.f, medoRaio = 16.f, medoLado = 2.6f, medoTempo = 1.7f; // carro dá medo se vem PARA a pessoa: m/s, m, m de lado, s até chegar
  // ---- custo por distância do jogador ----
  float perto = 30.f, medio = 70.f;         // m
  float decideMedio = 0.5f, decideLonge = 1.f; // s entre decisões
  float simplesDe = 45.f;                   // m: daqui em diante anda sem o desvio fino dos outros
};
inline NpcConfig NPC_CONFIG;
