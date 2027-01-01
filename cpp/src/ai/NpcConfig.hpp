#pragma once
/**
 * NPC_CONFIG: todos os números do comportamento das pessoas da rua, num lugar só (dados, sem código).
 * Quem usa: ai/Percepcao (sentidos), ai/Peds (movimento e corpo), game/VidaRua (reações), ai/Traffic (motoristas),
 * game/Policia e game/Socorro.
 */
/** O que pode ser percebido. A ordem é a da tabela `estimulo`. */
enum class Est : int { TIRO, BATIDA, ATROPELO, ROUBO, AGRESSAO, CORPO, SIRENE, N };

/** Corpo do pedestre: atropelamento, esquiva e vida; a reação depende da velocidade do carro (m/s). */
struct NpcCorpo {
  float tropeca = 1.2f;    // 4 km/h: tropeça e sai do caminho
  float derruba = 4.5f;    // 16 km/h: cai e levanta sozinho
  float arremessa = 10.f;  // 36 km/h: é jogado (física) e precisa da ambulância
  float raspao = 0.22f;    // m do canto do carro que só esfregam na pessoa (gira o corpo, não derruba)
  // ESBARRÃO DO JOGADOR A PÉ: conta a velocidade CONTRA a pessoa (de raspão não derruba, por mais que ele corra)
  float relar = 0.5f, trombar = 3.6f, cairCom = 6.6f; // m/s: vira o ombro e abre espaço · cambaleia · de frente e em disparada: cai
  float deFrente = 0.24f, irritaCom = 3.f;            // m de lado para ser "de frente" · esbarrões seguidos até a pessoa perder a paciência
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

/**
 * MOTORISTAS E CUSTO DO TRÂNSITO (ai/Traffic):
 *  - LOD de atualização: carro civil longe do jogador roda a IA completa (obstáculos N², nós, relevo, corpo do
 *    Jolt) só a cada `passoLonge` quadros, com o dt acumulado; nos quadros pulados só desliza na direção que já
 *    tinha (barato e sem "pulo" na tela). Viatura e alvo de missão sempre rodam todo quadro;
 *  - LOD de desenho: carro fora do cone da câmera não é desenhado; rodas só perto; na sombra, só a carroceria
 *    dos carros dentro da área da sombra (rodas só bem perto).
 */
struct AjusteTransito {
  float policiaRodovia = 1.15f, somePerto = 90.f; // viatura em perseguição: vezes a velocidade de cruzeiro da via (mínimo 17 m/s) · m: quem só tem a contramão pela frente some além disto
  float viaRodovia = 13.f, rodovia = 29.f, viaExpressa = 11.5f, expressa = 24.f; // m de largura a partir da qual a pista é rodovia (Anhanguera, Bandeirantes) ou via expressa, e a velocidade de cruzeiro nela (m/s)
  float pesadoRodovia = 23.f, afastaRodovia = 45.f; // m/s: teto de ônibus e caminhão · m livres em volta de quem nasce na rodovia
  float cautela = 1.f;      // multiplica a velocidade de cruzeiro (menos na chuva)
  float longe = 110.f;      // m do jogador a partir do qual a IA roda em passo reduzido
  int passoLonge = 4;       // quadros entre duas atualizações completas de um carro longe
  float dtMax = 0.25f;      // s: teto do dt acumulado (quadro travado não teleporta o carro)
  float raioCarro = 3.2f;   // m: esfera que envolve o carro (teste de visibilidade)
  float detalheAte = 20.f, meioAte = 46.f; // m da câmera: modelo detalhado · de meia distância; depois, a versão simples
  float rodasAte = 70.f;    // m da câmera: mais longe que isso, as rodas não são desenhadas
  float rodasSombraAte = 30.f; // m da câmera: rodas na sombra só bem perto
  float suavePos = 0.35f;   // fração por quadro a 60 Hz: troca de faixa nas esquinas
  float ultimoGuiado = 8.f; // s: o carro da corrida por aplicativo abre caminho antes dos outros (tem gente esperando)
  float suaveRumo = 0.25f;  // fração por quadro a 60 Hz: giro do carro
  float giroPorMetro = 0.8f, giroParado = 0.3f; // rad por metro andado e rad/s com o carro parado: ninguém gira no lugar
  float motoristaAte = 26.f, motoqueiroAte = 80.f; // m da câmera: gente ao volante; piloto da moto (moto sem piloto se nota)
  float folga = 1.3f;       // m entre para-choques parado
  float freada = 4.5f;      // m/s²: freada confortável (sinal, pedestre)
  float toque = 1.2f;       // m/s: encostão mais fraco que isto não tira o carro da faixa
  float atrito = 0.3f;      // do carro solto (com o do asfalto dá ~5 m/s²: pneu arrastando)
  float susto = 7.f, sustoPolicia = 1.5f; // s parado de pisca-alerta depois da batida
  float amassa = 2.2f, danoPorMs = 0.06f; // m/s de tranco para amassar; dano por m/s
  float nasceDe = 60.f, nasceAte = 170.f, somem = 150.f; // m do jogador: anel onde os carros nascem; além de `somem`, atrás da câmera, saem de cena
  float vemPara = 0.8f;     // chance de nascer andando para o lado do jogador
  float puxa = 0.7f, puxaDe = 80.f; // longe do jogador (m), as esquinas que trazem para cá valem mais
  float passagem = 0.9f, passagemDe = 45.f, meioDaRua = 1.5f; // sirene atrás ou vindo: m que os carros chegam para a direita, a partir de que distância; m que a viatura vai para o meio
  float impaciencia = 7.f;  // s travado atrás de outro carro sem motivo: dá um jeito de passar (desvia; depois, dá ré)
  float cansaVez = 6.f, cansaSaida = 10.f; // s parado na esquina: depois disso não espera mais a vez, nem a saída esvaziar
  float raspa = 0.12f, raspaMais = 0.3f, cansaRaspar = 2.f; // m que as pontas de dois carros em rumos diferentes podem se sobrepor na esquina; com s parado por isso, mais
  float insiste = 8.f, vInsiste = 1.f; // s e m/s avançando devagar entre pessoas que não saem da frente (nunca entra nelas)
  float folgaMuro = 0.25f;  // m entre o carro e um prédio do mapa que avança sobre a pista
  float empurraDe = 2.5f, vEmpurra = 2.2f; // s parado atrás de um objeto caído leve até empurrá-lo, e a que velocidade (m/s)
  float ultimoPolicia = 7.f; // s parada, para a viatura em atendimento ou perseguição (dar ré zerava a paciência dela)
  float ultimoCaso = 18.f;  // s travado (metade para quem bateu e volta à faixa): passa devagar mesmo encostando (último recurso, para a rua nunca parar de vez)
  float retorna = 15.f;     // s travado com a rua fechada: faz o retorno
  float vManobra = 2.6f, tManobra = 26.f, descansaManobra = 20.f; // meia-volta em três tempos: m/s para a frente (de ré, 65%) · s até desistir e seguir como der
  float destranca = 3.f, recua = 5.f, daVez = 3.f; // s trancado na esquina com carro de outra rua até dar ré · m de ré · s esperando o outro passar
  float saiDeCena = 24.f;   // m: carro travado só some atrás da câmera e a mais que isto (o jogador vira e ele tem de estar lá)
  float desvio = 4.f;       // m/s ao passar por carro parado, corpo no chão ou obstáculo
  float folgaLado = 0.45f;  // m de lado ao desviar
  float vemVindo = 30.f;    // m livres na outra mão para invadir
  float filaEsquina = 45.f; // m até o fim da rua: parado ali, no mesmo sentido, é fila — ninguém a ultrapassa
  float raspaMuito = 0.12f; // m que a lataria pode raspar na de outro no último recurso
  int apertaAntes = 3;      // vezes que tenta sair só raspando antes de passar por dentro (a rua nunca para de vez)
  float passaPor = 4.f;     // s que dura essa passagem
  float paciencia = 3.5f;    // s esperando uma pessoa parada na frente: depois, contorna ou dá ré
  float cruza = 14.f;       // m da esquina sem sinal: daqui em diante, quem está mais perto passa primeiro
};

/** POLÍCIA (game/Policia). */
struct AjustePolicia {
  float veCarro = 75.f, vePe = 55.f, veHeli = 95.f, veDisfarce = 16.f;   // m
  float ligacao = 5.f, testemunhaAte = 40.f, notar = 1.2f;                              // s para a testemunha terminar a ligação · m
  float busca[6] = {0, 14, 22, 30, 38, 46};                              // s sem ver até desistir
  float chegar = 35.f;                                                   // s a mais para a primeira viatura chegar ao endereço da ligação
  int viaturas[6] = {1, 1, 2, 3, 4, 4}, policiais[6] = {0, 1, 2, 4, 4, 6};
  float raioBusca = 55.f, raioPorEstrela = 14.f;                         // m: círculo no radar
  float foraDoCirculo = 1.6f, comDisfarce = 2.2f;                        // o tempo passa mais rápido
  float vCorre[6] = {0, 3.4f, 5.4f, 5.6f, 5.8f, 6.0f};                   // m/s a pé (o jogador dispara a 7)
  float danoTiro = 6.f, tiroCada = 1.1f, tiroAte = 34.f;
  float acerta = 0.62f, erraPorM = 0.012f, erraPorVel = 0.035f, erraCarro = 0.12f; // chance de acertar colado e parado; quanto cai por metro, por m/s do jogador e com ele no carro
  float acertaMin = 0.08f, acertaMax = 0.6f, erroMin = 0.8f, erroVar = 1.f; // limites da chance · m: por quanto erra
  float reto = 25.f;                                                    // m: daqui para perto, com o caminho livre, a viatura sai da faixa e vai até o jogador
  int multa[6] = {0, 40, 120, 260, 450, 700};
  float descontoRendicao = 0.6f;
};

/** Ambulância e socorristas (game/Socorro). */
struct AjusteSocorro {
  float ligacao = 4.f;       // s entre a queda e a chamada
  float nasceDe = 90.f, nasceAte = 170.f; // m do jogador: onde a ambulância aparece
  float paraA = 13.f;        // m da vítima: distância de parar
  float presa = 8.f;         // s parada na fila, longe da vítima, até outra ambulância sair de mais perto
  float desiste = 50.f;      // s: se a rua não deixa chegar, a ambulância aparece na esquina mais perto fora da vista
  float vPasso = 1.7f, vCorre = 3.4f, vMaca = 1.15f; // m/s dos socorristas: perto, longe da vítima e com a maca
  float atende = 4.f;        // s agachados junto da vítima
};

/** TODOS os ajustes dos NPCs num lugar só: pessoas, sentidos, movimento, motoristas, polícia e socorro. */
struct NpcConfig {
  struct Obra { int quantos = 4; float nasceVisivel = 75.f, medoCarro = 9.f, longe = 40.f; } obra; // pedreira: trabalhadores · m a partir de onde um pode aparecer à vista · m do carro que assusta · m até onde fogem
  NpcCorpo corpo; AjusteTransito transito; AjustePolicia policia; AjusteSocorro socorro;
  // ---- sentidos ----
  float veDia = 40.f, veNoite = 24.f;   // m
  float cosVisao = 0.17f;               // meio ângulo de 80 graus para cada lado
  float colado = 2.5f;                  // m: percebe quem está encostado, mesmo de costas
  float paredeAbafa = 0.45f;            // o som atrás da parede chega a esta fração da distância
  float reacaoDe = 0.2f, reacaoAte = 0.8f; // s entre perceber e reagir (distraído fica perto do máximo)
  int raiosPorQuadro = 8;               // testes de parede por quadro, para todos juntos
  float olhaAtras = 0.75f, curioso = 0.35f, curiosoDe = 9.f, curiosoAte = 30.f, curiosoPerto = 4.5f; // chance de olhar para trás depois de fugir; de ir ver de perto uma batida ou alguém caído (entre tantos m, parando a tantos)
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
  float espacoNascer = 1.3f;                // m: não nasce mais perto que isto de alguém
  float somePerto = 14.f, someSempre = 90.f; // m: atrás da câmera pode sumir daqui em diante; à frente, só além de `someSempre`
  float sustoSeguido = 4.f;                 // s: assustado de novo logo depois de se acalmar, foge pelo menos isto (não fica trocando de ideia)
  float folgaCarro = 0.38f, contorna = 1.3f; // m de folga ao contornar um carro parado; m/s de lado
  float cansaCercada = 7.f; // s cercada por carros até sair andando reto para a calçada
  float tPassagem = 1.4f, vPassagem = 1.5f; // s e m/s do passo de lado de quem dá passagem a um carro
  float paredeDe = 0.6f;                    // m: parede ou poste à frente que a malha não conhece
  float simplesDe = 45.f;                   // m: daqui em diante anda sem o desvio fino dos outros
};
inline NpcConfig NPC_CONFIG;
