-- Missões de Auto Theft Jundiaí (versão C++).
--
-- Cada ETAPA é um dado: { tipo = ..., parâmetros }. O motor em C++ confere a condição a cada quadro (sem chamar o
-- Lua, sem alocar). O Lua só roda nas transições e nos EVENTOS (batida, atropelamento, prisão), pelas funções
-- opcionais da missão: ao_iniciar(), ao_evento(ev, a, b), ao_concluir().
--
-- Tipos de etapa:
--   entrar_carro { carro = "taxi" (opcional) }        entrar num carro (de um tipo, se pedir)
--   ir_ate      { lugar | distancia, prazo, raio, carga, a_pe }
--                                                     chegar num lugar (Guia ou ponto de jogo) ou num ponto da rua a
--                                                     `distancia` m; carga = dano máximo (carga frágil); a_pe = sem carro
--   comprar     { lugar, custo }                      entrar na loja a pé e pagar no caixa (tecla E)
--   esperar     { segundos }                          pausa curta (diálogo)
--   corrida     { pontos = {lugares...}, prazo }      passar por todos os pontos, em ordem, no tempo
--   perseguir   { ate = lugar | distancia, prazo }    um carro foge até o lugar: encoste nele e segure 2,5 s
--   fugir       { estrelas, prazo }                   a polícia chega com N estrelas: despiste todas
--   taxi        { corridas }                          completar corridas de táxi (T dentro do táxi)
--   escolha     { opcoes = { {texto, etapas}, ... } } o jogador escolhe (tecla 1 ou 2): as etapas da opção entram em seguida
--   falar       { com, lugar | distancia, falas, da, tira, embarca, prazo }
--                                                     encontrar um personagem 3D na calçada e conversar (cena com câmera);
--                                                     falas = { {"quem", "texto", "gesto"}, ... }, quem = id ou "andre";
--                                                     gesto = parado, acenar, apontar, comemorar, empurrar, pular, torcer;
--                                                     da = objeto que o André recebe · tira = entrega o que tem na mão ·
--                                                     embarca = quem conversou passa a acompanhar o André
--   coletar     { objeto, n, distancia, prazo }       pegar N objetos 3D espalhados pelas calçadas em volta
--   seguir      { distancia | lugar, min, max, prazo } ir atrás de um carro sem encostar nem perder de vista
--   fim         {}                                    encerra o jogo (opcional: a última missão já encerra)
-- Qualquer etapa aceita `conversa` (falas em legenda, enquanto se dirige) e `desce = true` (o acompanhante desembarca).
-- Falhar volta ao último ponto de retorno: o começo da etapa (ou o "pegue um carro" logo antes dela), com o objeto na
-- mão e o acompanhante que havia ali. Nenhuma falha recomeça a missão.
-- `se = função` numa etapa: ela só existe se a função devolver verdadeiro. `ligacao` e `diario` podem ser função também.
-- As escolhas ficam em `decisoes[<id da missão>] = 1 ou 2` e vão para o jogo salvo.
-- Objetos: maleta, sacola, caixa_uva, envelope.
-- Lugares: os ids do Guia (src/map/LugaresJundiai.json) ou os pontos de jogo "caixa" (caixa do Bela Vinha),
-- "dom" (porta do Dom) e "casa" (onde o André começa). A POSIÇÃO vem dos dados do mapa em tempo de execução.
--
-- A história nasceu das 8 missões do jogo web e cresceu: 13 missões com personagens em 3D. O jogo salvo guarda o `id`
-- da missão; `ordem_antiga` converte os salvos de antes (que só tinham o número).
--
-- Funções que o jogo oferece ao Lua (tabela `jogo`):
--   jogo.hud(texto) · jogo.ligacao(de, texto) · jogo.falhar(motivo) · jogo.dinheiro(n) · jogo.procurado(n)
--   jogo.dano(n) -> dano total da carga · jogo.var (tabela livre para a missão guardar coisas)

-- Personagens da história: nome no diálogo e modelo 3D (public/models/pessoas/<modelo>.glb).
personagens = {
  mae    = { nome = "Dona Rosa (mãe)", modelo = "rosa" },
  ze     = { nome = "Zé",              modelo = "tiao" },
  rafa   = { nome = "Rafa",            modelo = "rafa" },
  bento  = { nome = "Bento",           modelo = "bento" },
  chefe  = { nome = "Cardim, o Chefe", modelo = "cardim" },
  marta  = { nome = "Marta, repórter", modelo = "marta" },
  lu     = { nome = "Lu da Uva",       modelo = "lu" },
  zelia  = { nome = "Dona Zélia",      modelo = "zelia" },
  dito   = { nome = "Seu Dito",        modelo = "multidao_15" },
}

-- Jogos salvos antigos: missão de número N (a partir de 0) → id.
ordem_antiga = { "compras_no_dom", "recado", "entrega", "interceptacao", "corrida", "blitz", "carro_do_chefe", "final" }

-- Decisões que mudam a história (sem decisão guardada, vale o caminho da prova entregue).
function vendeu_envelope() return decisoes.na_cola == 2 end
function entregou_envelope() return not vendeu_envelope() end
-- Quem anda com o André depois que a história acaba (id do personagem ou nil).
function parceiro() if decisoes.segunda_lista == 2 then return "ze" end end

missoes = {
  {
    id = "compras_no_dom", titulo = "Compras no Bela Vinha", recompensa = 40,
    diario = "Fiz as compras da mãe no Bela Vinha. Ela disse que o Zé andava me procurando, com cara de quem aprontou.",
    ligacao = { de = "Mãe", texto = "André, passa no Bela Vinha aqui na Rua do Retiro e compra pão, leite e café, por favor! Eu te espero na rua de baixo." },
    etapas = {
      { tipo = "comprar", lugar = "caixa", custo = 30.30, da = "sacola", texto = "Entre no Bela Vinha, pegue as compras e pague no caixa" },
      { tipo = "falar", com = "mae", distancia = 140, tira = true, texto = "Leve a sacola até a sua mãe",
        falas = {
          { "mae", "Até que enfim, filho! Achei que tinha ido buscar o café lá na roça.", "acenar" },
          { "andre", "Fila no caixa, mãe. O Bela Vinha tava cheio." },
          { "mae", "Pão quentinho... Você é um anjo. Ó, o Zé passou procurando você. Tava com uma cara de quem aprontou.", "apontar" },
          { "andre", "O Zé sempre tá com essa cara." },
          { "mae", "Juízo, hein! E não volta tarde.", "parado" },
        } },
    },
  },
  {
    id = "recado", titulo = "O Recado na Esquina", recompensa = 60,
    diario = "O Zé arrumou um bico: pegar uma maleta com um tal de Bento. Perguntei o que tinha dentro e ele não gostou.",
    ligacao = { de = "Zé", texto = "André! Arrumei um bico fácil pra nós. Tem um tal de Bento esperando a uns 300 metros daí. Vai A PÉ, ele não gosta de carro parando perto." },
    etapas = {
      { tipo = "falar", com = "bento", distancia = 300, prazo = 200, da = "maleta", texto = "Vá a pé até o Bento",
        falas = {
          { "bento", "Você é o André? O Zé disse que você é de confiança.", "parado" },
          { "andre", "Depende. O que tem pra fazer?" },
          { "bento", "Tá vendo essa maleta? Ela sai daqui e chega em outra pessoa. Só isso.", "apontar" },
          { "andre", "E o que tem dentro?" },
          { "bento", "Tem o seu pagamento, se você não perguntar de novo.", "apontar" },
        } },
    },
  },
  {
    id = "entrega", titulo = "Entrega Sob Pressão", recompensa = 120,
    diario = "Entreguei a maleta ao Cardim, que chamam de Chefe. Uma viatura veio atrás. Ele disse que vai lembrar do meu nome.",
    ligacao = { de = "Bento", texto = "Pega um carro e leva a maleta pelas avenidas. Se a polícia encostar, despista. O Chefe quer receber em mãos." },
    ao_iniciar = function() jogo.item("maleta") end,
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro (ou roube um) — tecla E" },
      { tipo = "ir_ate", distancia = 700, raio = 16, texto = "Leve a maleta pelas avenidas" },
      { tipo = "fugir", estrelas = 1, prazo = 180, texto = "Uma viatura viu a maleta! Despiste a polícia" },
      { tipo = "falar", com = "chefe", distancia = 500, tira = true, texto = "Entregue a maleta ao Chefe",
        falas = {
          { "chefe", "Então é você o rapaz do Retiro. Chegou inteiro. A maleta também?", "parado" },
          { "andre", "Nem um arranhão. Mas a polícia veio atrás de mim." },
          { "chefe", "A polícia vem atrás de todo mundo. Poucos chegam até aqui.", "apontar" },
          { "chefe", "Vou lembrar do seu nome, André. Vai pra casa. Eu ligo.", "parado" },
        } },
    },
  },
  {
    id = "uva_na_rua", titulo = "Uva na Rua", recompensa = 110,
    diario = "Ajudei a Lu a juntar as caixas de uva. Ela contou que sumiu dinheiro da Festa da Uva. Em maletas.",
    ligacao = { de = "Lu da Uva", texto = "Moço, me ajuda! A caçamba abriu e minhas caixas de uva Niágara caíram pela rua toda. Se um carro passar por cima, perdi a safra!" },
    etapas = {
      { tipo = "coletar", objeto = "caixa_uva", n = 5, distancia = 70, prazo = 260, texto = "Recolha as caixas de uva" },
      { tipo = "falar", com = "lu", distancia = 90, tira = true, texto = "Devolva as caixas para a Lu",
        falas = {
          { "lu", "Você achou todas! Nem acredito, eu ia chorar aqui no meio da rua.", "comemorar" },
          { "andre", "Uma eu quase comi, tá? Que cheiro bom." },
          { "lu", "Isso é Niágara de Jundiaí, moço. Minha família planta no Caxambu desde o meu bisavô.", "apontar" },
          { "lu", "Só que a Festa da Uva desse ano tá esquisita. Sumiu dinheiro da organização. Ninguém fala, mas todo mundo sabe.", "parado" },
          { "andre", "Sumiu como?" },
          { "lu", "Em maletas, dizem. Toma, leva uma caixa pra sua mãe.", "acenar" },
        } },
    },
  },
  {
    id = "interceptacao", titulo = "Fecha Ele!", recompensa = 150,
    diario = "Fechei um esportivo com o Zé no banco do lado. Ele recuperou o item do Bento e ficou me devendo um pastel.",
    ligacao = { de = "Zé", texto = "André, me busca! Um cara levou uma coisa do Bento e eu sei que carro é. Tô na calçada, do lado de cá." },
    etapas = {
      { tipo = "falar", com = "ze", distancia = 160, embarca = true, texto = "Encontre o Zé",
        falas = {
          { "ze", "Fala, meu parceiro! Bora que o tempo tá correndo.", "acenar" },
          { "andre", "Zé, em que roubada você me meteu?" },
          { "ze", "Roubada nada, é só um carrinho esportivo que tá com um item nosso. A gente fecha, pega e vai comer um pastel.", "apontar" },
        } },
      { tipo = "entrar_carro", texto = "Pegue um carro (o Zé vai junto)" },
      { tipo = "perseguir", distancia = 700, prazo = 200, desce = true, texto = "Intercepte o carro e feche a frente dele",
        conversa = {
          { "ze", "É aquele ali! Gruda nele e segura do lado!" },
          { "andre", "Segura você no banco!" },
          { "ze", "Não bate muito forte, hein. O Bento quer o item inteiro." },
        } },
      { tipo = "esperar", segundos = 4, texto = "Zé: 'Peguei! Você dirige demais. Agora desce um pastel!'" },
    },
  },
  {
    id = "corrida", titulo = "Corrida na Avenida", recompensa = 180,
    diario = "Corri cinco pontos do Centro contra o relógio. O Rafa, primo do Zé, agora me chama de piloto.",
    ligacao = { de = "Rafa", texto = "Aqui é o Rafa, primo do Zé. Ele jura que você é piloto. Vem me provar: cinco pontos pelo Centro, contra o relógio!" },
    etapas = {
      { tipo = "falar", com = "rafa", distancia = 200, texto = "Encontre o Rafa",
        falas = {
          { "rafa", "Ó o piloto aí! Achei que era mais alto.", "comemorar" },
          { "andre", "Vai falar ou vai correr?" },
          { "rafa", "Você corre, eu marco. Solar do Barão, Polytheama, Pinacoteca, Argos e Fepasa. Cinco minutos.", "apontar" },
          { "rafa", "Se fizer no tempo, te apresento pra quem paga bem. Valendo!", "pular" },
        } },
      { tipo = "entrar_carro", texto = "Entre num carro para correr" },
      { tipo = "corrida", pontos = { "solar", "polytheama", "pinacoteca", "argos", "fepasa" }, prazo = 330,
        texto = "Passe pelos pontos de controle, em ordem" },
      { tipo = "esperar", segundos = 3, texto = "Rafa: 'Que isso! Tá aprovado, piloto.'" },
    },
  },
  {
    id = "dona_zelia", titulo = "Corrida Honesta", recompensa = 90,
    diario = "Levei a Dona Zélia à consulta. Ela conhece o pai do Cardim e me mandou largar essa gente.",
    ligacao = { de = "Mãe", texto = "Filho, a Dona Zélia precisa ir à consulta e não tem ônibus. Pega o táxi do seu tio e leva ela? Com cuidado, que ela tem 78 anos!" },
    etapas = {
      { tipo = "entrar_carro", carro = "taxi", texto = "Pegue o táxi branco (estacionado na Rua do Retiro ou de alguém na rua)" },
      { tipo = "falar", com = "zelia", distancia = 260, embarca = true, texto = "Busque a Dona Zélia",
        falas = {
          { "zelia", "Ô, meu filho! Você é a cara do seu avô.", "acenar" },
          { "andre", "Bom dia, Dona Zélia. O carro tá ali, com ar ligado." },
          { "zelia", "Então vamos. Mas devagarinho: não gosto de carro que pula.", "parado" },
        } },
      { tipo = "entrar_carro", carro = "taxi", texto = "Volte para o táxi com a Dona Zélia" },
      { tipo = "ir_ate", distancia = 900, raio = 14, carga = 3, desce = true, texto = "Leve a Dona Zélia sem bater",
        conversa = {
          { "zelia", "Quando eu era moça, daqui até a Serra era tudo parreira." },
          { "andre", "E a senhora trabalhava na uva?" },
          { "zelia", "Colhia de dia e dançava de noite! A primeira Festa da Uva foi em 1934, minha mãe contava." },
          { "zelia", "Esse Cardim que anda por aí de terno... conheço o pai dele. Gente que não presta." },
          { "andre", "Cardim? O Chefe?" },
          { "zelia", "Chefe de nada. Olha pra frente, menino!" },
        } },
      { tipo = "esperar", segundos = 4, texto = "Dona Zélia: 'Deus te abençoe. E larga essa gente, viu?'" },
    },
    ao_evento = function(ev, a, b)
      if ev == "batida" and a > 4 then
        local total = jogo.dano(1)
        if total < 3 then jogo.hud(string.format("Dona Zélia: 'Ai, meu Deus!' (%d/3 batidas)", math.floor(total))) end
      end
    end,
  },
  {
    id = "blitz", titulo = "Fuga da Blitz", recompensa = 200,
    diario = "Tirei o Zé de uma blitz. Ele viu dentro de uma maleta: dinheiro, com etiqueta da Festa da Uva. A gente está do lado errado.",
    ligacao = { de = "Bento", texto = "André, a polícia montou uma blitz e anotou a placa do carro que você usou. O Zé tá aí perto e é o próximo. Tira ele de lá!" },
    etapas = {
      { tipo = "falar", com = "ze", distancia = 180, embarca = true, prazo = 200, texto = "Ache o Zé antes da polícia",
        falas = {
          { "ze", "André! Graças a Deus. Tem viatura em cada esquina!", "torcer" },
          { "andre", "O que você fez, Zé?" },
          { "ze", "Nada! Só levei umas maletas... umas dez. Corre, corre!", "pular" },
        } },
      { tipo = "entrar_carro", texto = "Entre num carro com o Zé" },
      { tipo = "fugir", estrelas = 2, prazo = 180, desce = true, texto = "Despiste a polícia — fique longe das viaturas",
        conversa = {
          { "ze", "Atrás! Atrás! Vira em qualquer lugar!" },
          { "andre", "Dez maletas, Zé? E você viu o que tinha dentro?" },
          { "ze", "Vi uma. Dinheiro. Muito. Com etiqueta da Festa da Uva." },
          { "andre", "O dinheiro que sumiu..." },
        } },
      { tipo = "esperar", segundos = 4, texto = "Zé: 'Sumiram. André... a gente tá do lado errado, né?'" },
    },
  },
  {
    id = "carro_do_chefe", titulo = "O Carro do Chefe", recompensa = 250,
    diario = "Levei o carro do Chefe sem um arranhão. Ele me deu um envelope para guardar e falou do serviço grande.",
    ligacao = { de = "Cardim, o Chefe", texto = "Preciso de um carro na minha garagem SEM UM ARRANHÃO. Três batidas fortes e você está fora. Venha: quero falar olho no olho." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para o Chefe" },
      { tipo = "ir_ate", distancia = 900, raio = 14, carga = 3, texto = "Leve o carro até a garagem do Chefe (sem bater)" },
      { tipo = "falar", com = "chefe", distancia = 60, da = "envelope", texto = "Fale com o Chefe",
        falas = {
          { "chefe", "Inteirinho. Você tem mão boa, André.", "parado" },
          { "andre", "E você tem muita maleta pra pouca explicação." },
          { "chefe", "Curiosidade é caro nesta cidade. Pega esse envelope e guarda. Amanhã tem o serviço grande.", "apontar" },
          { "chefe", "Depois da festa, ninguém vai lembrar de uns trocados.", "apontar" },
        } },
    },
    ao_evento = function(ev, a, b)
      if ev == "batida" and a > 4 then
        local total = jogo.dano(1)
        if total < 3 then jogo.hud(string.format("Batida! (%d/3) — cuidado com o carro do Chefe", math.floor(total))) end
      end
    end,
  },
  {
    id = "na_cola", titulo = "Na Cola", recompensa = 220,
    diario = function()
      if decisoes.na_cola == 2 then return "Segui o homem do Cardim para a Marta. Depois vendi o envelope ao Chefe por R$ 400, e ele me entregou para a polícia." end
      return "Segui o homem do Cardim para a Marta, repórter. Entreguei a ela o envelope com a lista de quem recebeu."
    end,
    ligacao = { de = "Marta, repórter", texto = "André? Sou repórter e investigo o dinheiro da Festa da Uva. Um homem do Cardim saiu de carro agora. Descubra aonde ele vai, sem ser visto." },
    ao_iniciar = function() jogo.item("envelope") end,
    etapas = {
      { tipo = "entrar_carro", texto = "Entre num carro discreto" },
      { tipo = "seguir", distancia = 800, min = 13, max = 120, prazo = 240, texto = "Siga o carro de longe",
        conversa = {
          { "marta", "Estou na linha. Não encosta nele, mas não perde de vista." },
          { "andre", "Como você achou o meu número?" },
          { "marta", "Sua mãe. Ela acha que você está andando com gente errada." },
          { "marta", "Se ele parar, é lá que guardam as maletas." },
        } },
      { tipo = "falar", com = "marta", distancia = 200, texto = "Encontre a Marta",
        falas = {
          { "marta", "Você conseguiu! Tenho o endereço. Falta a prova.", "comemorar" },
          { "andre", "O Chefe me deu um envelope. Eu ainda não abri." },
          { "marta", "André... isso é a lista de quem recebeu. Com isso o jornal publica amanhã.", "apontar" },
          { "marta", "Ou você guarda, e ele te paga pelo silêncio. A decisão é sua.", "parado" },
        } },
      { tipo = "escolha", texto = "O que fazer com o envelope?", opcoes = {
        { texto = "1 · Entregar a prova para a Marta", etapas = {
          { tipo = "falar", com = "marta", distancia = 0, aqui = true, tira = true, texto = "Entregue o envelope",
            falas = {
              { "andre", "Toma. Minha mãe merece uma festa de verdade." },
              { "marta", "Você acabou de fazer a coisa certa. Agora se cuida: ele vai saber.", "acenar" },
            } } } },
        { texto = "2 · Cobrar do Chefe pelo silêncio (+ R$ 400, e a polícia fica sabendo)", etapas = {
          { tipo = "falar", com = "chefe", distancia = 260, tira = true, texto = "Leve o envelope ao Chefe",
            falas = {
              { "andre", "Quatrocentos reais e esse envelope nunca existiu." },
              { "chefe", "Barato. Barato demais. Quem vende uma vez vende de novo...", "parado" },
              { "chefe", "Pega o dinheiro. E corre, que eu também sei telefonar.", "apontar" },
            } },
          { tipo = "fugir", estrelas = 2, prazo = 200, texto = "O Chefe te entregou! Despiste a polícia" } } },
      } },
    },
    ao_concluir = function() if jogo.var.escolha == 2 then jogo.dinheiro(400) end end,
  },
  {
    id = "festa_da_uva", titulo = "Véspera de Festa", recompensa = 160,
    diario = "Ajudei a montar as barracas no Parque da Uva. O Zé avisou que o Cardim ia fugir com o resto do dinheiro.",
    ligacao = function()
      if vendeu_envelope() then return { de = "Lu da Uva", texto = "André, a Marta me contou do envelope. Ela publicou o que tinha, sem a prova. Quer consertar? Então vem montar barraca, que a festa vai sair na raça." } end
      return { de = "Lu da Uva", texto = "André! A reportagem saiu, tá todo mundo falando. Mas a festa vai acontecer, nem que seja na raça. Vem ajudar a montar as barracas!" }
    end,
    etapas = {
      { tipo = "falar", com = "lu", lugar = "parque-uva", texto = "Encontre a Lu no Parque da Uva", se = vendeu_envelope,
        falas = {
          { "lu", "Quatrocentos reais, André? Foi isso que valeu a festa?", "parado" },
          { "andre", "Foi burrice. Eu vim carregar caixa." },
          { "ze", "Eu também já fiz burrice maior. Ó eu aqui.", "pular" },
          { "lu", "Então prova. Faltam seis caixas na calçada em volta. Busca pra gente.", "apontar" },
        } },
      { tipo = "falar", com = "lu", lugar = "parque-uva", texto = "Encontre a Lu no Parque da Uva", se = entregou_envelope,
        falas = {
          { "lu", "Você veio! Olha isso, o povo todo trouxe caixa de casa.", "comemorar" },
          { "ze", "Até eu tô trabalhando, acredita?", "pular" },
          { "andre", "Agora sim eu vi de tudo nessa vida." },
          { "lu", "Faltam seis caixas que deixaram na calçada em volta. Busca pra gente?", "apontar" },
        } },
      { tipo = "coletar", objeto = "caixa_uva", n = 6, distancia = 85, prazo = 320, texto = "Busque as caixas em volta do parque" },
      { tipo = "falar", com = "lu", lugar = "parque-uva", tira = true, texto = "Leve as caixas para a Lu",
        falas = {
          { "lu", "Completou! Essa vai ser a melhor festa em anos.", "comemorar" },
          { "ze", "André... o Cardim tá carregando um carro agora. Vai fugir com o resto do dinheiro!", "apontar" },
          { "andre", "Não com o dinheiro da festa." },
        } },
    },
  },
  {
    id = "final", titulo = "Acerto de Contas", recompensa = 500,
    diario = "Fechei o carro do Cardim, peguei a maleta e voltei para casa. O dinheiro da festa foi devolvido. Tinha pão, café e uva.",
    ligacao = { de = "Zé", texto = "É agora, André! O Chefe saiu com o dinheiro da Festa da Uva. Fecha ele! Depois some da polícia e vai pra casa." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro, rápido!" },
      { tipo = "perseguir", distancia = 900, prazo = 260, texto = "Persiga e feche o carro do Chefe",
        conversa = {
          { "ze", "Ele tá indo pra rodovia! Não deixa passar!" },
          { "chefe", "André! Quanto você quer? Diz um número!" },
          { "andre", "O número tá na etiqueta: Festa da Uva." },
        } },
      { tipo = "falar", com = "chefe", distancia = 40, da = "maleta", texto = "Encare o Chefe",
        falas = {
          { "chefe", "Você podia ter ficado rico, garoto.", "apontar" },
          { "andre", "Eu moro no Retiro. Já tenho tudo que preciso." },
          { "chefe", "Pega. Mas a polícia já tá vindo, e quem vai estar com a maleta é você!", "apontar" },
        } },
      { tipo = "entrar_carro", texto = "Volte para um carro com a maleta" },
      { tipo = "fugir", estrelas = 2, prazo = 220, texto = "Alguém chamou a polícia! Despiste" },
      { tipo = "falar", com = "mae", lugar = "casa", tira = true, texto = "Volte para casa, na Rua do Retiro", se = vendeu_envelope,
        falas = {
          { "mae", "André! Prenderam aquele Cardim e devolveram o dinheiro. Você tá metido nisso?", "acenar" },
          { "marta", "Ele devolveu a maleta, Dona Rosa. Antes tinha vendido a prova. As duas coisas saem no jornal.", "apontar" },
          { "andre", "É justo." },
          { "mae", "Errou e voltou. Entra, que o café tá na mesa. Mas amanhã você lava a louça.", "apontar" },
        } },
      { tipo = "falar", com = "mae", lugar = "casa", tira = true, texto = "Volte para casa, na Rua do Retiro", se = entregou_envelope,
        falas = {
          { "mae", "André! Vi na televisão. Aquele Cardim preso, o dinheiro devolvido... foi você?", "acenar" },
          { "marta", "Foi ele, Dona Rosa. Mas ele pediu pra não pôr o nome na matéria.", "apontar" },
          { "ze", "Eu deixei pôr o meu!", "comemorar" },
          { "andre", "Mãe, tem pão?" },
          { "mae", "Tem pão, tem café e tem uva. Entra, meu filho.", "comemorar" },
        } },
    },
  },
  {
    id = "segunda_lista", titulo = "A Segunda Lista", recompensa = 300,
    diario = function()
      if decisoes.segunda_lista == 1 then return "O Seu Dito, ex-motorista do Cardim, me levou à folha que faltava. O nome do Zé estava nela. Entreguei para a Marta. O Zé não atende mais o telefone." end
      if decisoes.segunda_lista == 2 then return "O Seu Dito, ex-motorista do Cardim, me levou à folha que faltava. O nome do Zé estava nela. Rasguei. A Marta desconfia, e o Zé não sai mais do meu lado." end
      return "A lista do envelope tinha uma folha faltando. A Marta quer saber de quem é o nome."
    end,
    ligacao = function()
      if vendeu_envelope() then return { de = "Marta, repórter", texto = "André, você me deve uma. A lista que você vendeu tinha duas folhas, e a segunda nunca apareceu. Me encontra. Desta vez, sem negócio." } end
      return { de = "Marta, repórter", texto = "André, o envelope que você me deu tinha marca de grampo. Faltava uma folha. Tem mais gente nessa história. Me encontra?" }
    end,
    etapas = {
      { tipo = "falar", com = "marta", distancia = 220, texto = "Encontre a Marta", se = vendeu_envelope,
        falas = {
          { "marta", "Vou ser direta: não confio em você. Mas ninguém mais viu aquele envelope.", "parado" },
          { "andre", "Fala o que precisa. Eu faço." },
          { "marta", "O Cardim tinha um motorista, o Seu Dito. Foi mandado embora e joga dominó no Solar do Barão.", "apontar" },
          { "marta", "Ele sabe quem ficou com a segunda folha. Não me vende essa também.", "apontar" },
        } },
      { tipo = "falar", com = "marta", distancia = 220, texto = "Encontre a Marta", se = entregou_envelope,
        falas = {
          { "marta", "Olha o canto do papel: rasgaram uma folha antes de te dar.", "apontar" },
          { "andre", "Então o Cardim não tava sozinho." },
          { "marta", "Nunca tá. Ele tinha um motorista, o Seu Dito. Foi mandado embora e joga dominó no Solar do Barão.", "apontar" },
          { "marta", "Vai com calma. Ele tem medo até da sombra.", "acenar" },
        } },
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao Centro" },
      { tipo = "falar", com = "dito", lugar = "solar", texto = "Procure o Seu Dito no Solar do Barão",
        falas = {
          { "dito", "Não sei de nada, não vi nada e meu nome não é Dito.", "torcer" },
          { "andre", "Calma, Seu Dito. O Cardim tá preso." },
          { "dito", "Preso ele, solto o dono da folha! O rapaz que guarda sai de carro toda tarde, por aqui mesmo.", "apontar" },
          { "dito", "Vai de longe. Se ele te vir, joga tudo fora na primeira esquina.", "apontar" },
        } },
      { tipo = "entrar_carro", texto = "Entre num carro" },
      { tipo = "seguir", distancia = 700, min = 13, max = 120, prazo = 240, texto = "Siga o carro de longe",
        conversa = {
          { "marta", "Estou ouvindo. Mantém distância." },
          { "andre", "Conheço esse caminho. O Zé fazia entrega por aqui." },
          { "marta", "O Zé? O seu amigo Zé?" },
          { "andre", "...Deixa eu dirigir." },
        } },
      { tipo = "coletar", objeto = "envelope", n = 4, distancia = 45, prazo = 180, texto = "Ele percebeu e jogou os papéis na rua! Recolha tudo" },
      { tipo = "falar", com = "ze", distancia = 70, da = "envelope", texto = "O Zé está vindo a pé. Fale com ele",
        falas = {
          { "ze", "André, espera! Não abre isso, não.", "acenar" },
          { "andre", "Já abri, Zé. É o seu nome. Doze entregas." },
          { "ze", "Eu não sabia o que era! Depois eu soube... e fiz mais duas. Eu tava devendo aluguel.", "torcer" },
          { "ze", "Se isso sair, minha mãe lê no jornal. Mas a folha tá na sua mão. Eu não vou correr.", "parado" },
        } },
      { tipo = "escolha", texto = "O que fazer com a folha que tem o nome do Zé?", opcoes = {
        { texto = "1 · Entregar à Marta (+ R$ 150, e o Zé se afasta)", etapas = {
          { tipo = "falar", com = "marta", distancia = 200, tira = true, texto = "Leve a folha à Marta",
            falas = {
              { "andre", "Tá aqui. O nome é do Zé. Escreve que ele se arrependeu." },
              { "marta", "Escrevo o que aconteceu. Isso inclui quem mandava nele.", "parado" },
              { "marta", "Deve ter doído. Obrigada, André.", "acenar" },
            } } } },
        { texto = "2 · Rasgar a folha (o Zé fica do seu lado, e a Marta desconfia)", etapas = {
          { tipo = "falar", com = "ze", distancia = 0, aqui = true, tira = true, texto = "Rasgue a folha na frente do Zé",
            falas = {
              { "andre", "Que folha? Não tinha folha nenhuma." },
              { "ze", "André... eu nem sei o que falar.", "comemorar" },
              { "andre", "Fala que acabou. E que agora você anda comigo." },
              { "ze", "Acabou. Juro pela minha mãe. Pra onde a gente vai?", "pular" },
            } },
          { tipo = "esperar", segundos = 5, texto = "Mensagem da Marta: 'Nenhuma folha, André? Tá bom. Vou anotar que você disse isso.'" } } },
      } },
    },
    ao_concluir = function() if decisoes.segunda_lista == 1 then jogo.dinheiro(150) end end,
  },
}

-- Ajudante usado pelo motor: põe as etapas da opção escolhida logo depois da etapa atual.
function __escolher(mi, si, k)
  local m = missoes[mi]
  local op = m.etapas[si].opcoes[k]
  for i, e in ipairs(op.etapas) do table.insert(m.etapas, si + i, e) end
  jogo.var.escolha = k
  decisoes[m.id] = k -- vai para o jogo salvo
end
