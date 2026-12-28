-- Missões de Auto Theft Jundiaí (versão C++).
--
-- Cada ETAPA é um dado: { tipo = ..., parâmetros }. O motor em C++ confere a condição a cada quadro (sem chamar o
-- Lua, sem alocar). O Lua só roda nas transições e nos EVENTOS (batida, atropelamento, prisão), pelas funções
-- opcionais da missão: ao_iniciar(), ao_evento(ev, a, b), ao_concluir().
--
-- Tipos de etapa:
--   entrar_carro { carro = "taxi", traz }             entrar num carro; de um tipo, se pedir: sedan, hatch, picape, taxi,
--                                                     esportivo, suv, furgao, moto; traz = ele vem estacionado para perto
--   ir_ate      { lugar | distancia, prazo, raio, carga, a_pe }
--                                                     chegar num lugar (Guia ou ponto de jogo) ou num ponto da rua a
--                                                     `distancia` m; carga = dano máximo (carga frágil); a_pe = sem carro
--   comprar     { lugar, custo }                      entrar na loja a pé e pagar no caixa (tecla E)
--   esperar     { segundos }                          pausa curta (diálogo)
--   corrida     { pontos = {lugares...}, prazo, rivais } passar por todos os pontos, em ordem; rivais = quantos carros disputam (até 4)
--   perseguir   { ate = lugar | distancia, prazo }    um carro foge até o lugar: encoste nele e segure 2,5 s
--                                                     (perseguir e seguir: veiculo = "moto"..., nome = "a moto", vel = m/s)
--   escoltar    { lugar | distancia, n, agressores }  1 ou 2 caminhões vão até o lugar: feche quem tentar encostar
--   despistar   { agressores, max }                   carros (não a polícia) perseguem: abra `max` metros por 4 s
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
-- Objetos: maleta, sacola, caixa_uva, envelope, marmita, nota.
-- Lugares: os ids do Guia (src/map/LugaresJundiai.json) ou os pontos de jogo "caixa" (caixa do Bela Vinha),
-- "dom" (porta do Dom) e "casa" (onde o André começa). A POSIÇÃO vem dos dados do mapa em tempo de execução.
--
-- A história nasceu das 8 missões do jogo web e cresceu: 25 missões (roteiro das 50 em docs/roteiro-50-missoes.md) com personagens em 3D. O jogo salvo guarda o `id`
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
  prado  = { nome = "Silas Prado",     modelo = "prado" },
  nina   = { nome = "Nina",            modelo = "nina" },
  nivaldo = { nome = "Nivaldo, motorista", modelo = "nivaldo" },
  tonho  = { nome = "Tonho da oficina", modelo = "tipo_pedreiro" },
  fiscal_onibus = { nome = "Fiscal do terminal", modelo = "multidao_06" },
  enfermeira = { nome = "Enfermeira",  modelo = "tipo_enfermeira" },
}

-- Jogos salvos antigos: missão de número N (a partir de 0) → id.
ordem_antiga = { "compras_no_dom", "recado", "entrega", "interceptacao", "corrida", "blitz", "carro_do_chefe", "final" }

-- Decisões que mudam a história (sem decisão guardada, vale o caminho da prova entregue).
function vendeu_envelope() return decisoes.na_cola == 2 end
function entregou_envelope() return not vendeu_envelope() end
-- Quem anda com o André depois que a história acaba (id do personagem ou nil).
function parceiro() if decisoes.segunda_lista == 2 then return "ze" end end

-- Carga frágil: cada batida forte conta. Quem falha a missão é a etapa (`carga` = quantas ela aguenta).
function carga_fragil(ev, forca, o_que, aguenta)
  if ev ~= "batida" or forca <= 4 then return end
  local total, max = jogo.dano(1), aguenta or 3
  if total < max then jogo.hud(string.format("Batida! (%d/%d) — cuidado com %s", math.floor(total), max, o_que)) end
end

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
    ao_evento = function(ev, a) carga_fragil(ev, a, "o carro do Chefe") end,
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
  -- ================= CAPÍTULO 2: CORRERIA (14 a 20) =================
  {
    id = "oficina_do_dito", titulo = "Só Pega no Tranco", recompensa = 180,
    diario = "Levei um carro velho para a oficina do Tonho, irmão do Seu Dito, sem quebrar. O porta-malas abriu: estava cheio de recibos de uma tal Prado Cargas.",
    ligacao = { de = "Seu Dito", texto = "André, é o Dito. Eu tenho um carro velho e um irmão com oficina parada. Se um chegar no outro, a gente volta a trabalhar. Me encontra no Mercadão?" },
    etapas = {
      { tipo = "falar", com = "dito", lugar = "mercadao", texto = "Encontre o Seu Dito no Mercadão",
        falas = {
          { "dito", "Dirigi pro Cardim onze anos. Sabe o que eu ganhei? Esse carro. Tá ali, ó.", "apontar" },
          { "andre", "Seu Dito, ele tá soltando fumaça parado." },
          { "dito", "É charme. A oficina do meu irmão fica perto da Estação. Mas devagar: três pancadas e ele desmonta.", "torcer" },
        } },
      { tipo = "entrar_carro", carro = "hatch", traz = true, texto = "Entre no carro velho do Seu Dito" },
      { tipo = "ir_ate", lugar = "estacao", raio = 45, carga = 3, prazo = 300, texto = "Leve o carro velho até a oficina, sem bater",
        conversa = {
          { "dito", "Se ele tossir, elogia. Funciona." },
          { "andre", "Que carro bonito. Que carro valente." },
          { "dito", "Viu? Até andou melhor." },
        } },
      { tipo = "falar", com = "tonho", distancia = 40, da = "nota", texto = "Fale com o Tonho, o irmão do Seu Dito",
        falas = {
          { "tonho", "Chegou inteiro? Então não foi o Dito que trouxe.", "comemorar" },
          { "andre", "O porta-malas abriu na última esquina. Tá cheio de papel." },
          { "tonho", "Recibo. Tudo da mesma firma: Prado Cargas. Meu irmão guardava isso por quê?", "apontar" },
          { "andre", "Acho que nem ele sabia. Fica com o carro. O papel vai comigo." },
        } },
    },
    ao_evento = function(ev, a) carga_fragil(ev, a, "o carro do Seu Dito") end,
  },
  {
    id = "marmita_quente", titulo = "Marmita Quente", recompensa = 160,
    diario = "Entreguei três marmitas da mãe. O último cliente foi o Silas Prado, dono da Prado Cargas. Ele elogiou a comida e já sabia o meu nome.",
    ligacao = { de = "Mãe", texto = "Filho, abri uma cozinha! Tá, é a minha mesma, mas agora tem cliente. São três marmitas e comida fria eu não vendo. Passa aqui em casa." },
    etapas = {
      { tipo = "falar", com = "mae", lugar = "casa", da = "marmita", texto = "Pegue as marmitas com a sua mãe",
        falas = {
          { "mae", "Arroz, feijão, bife e farofa. Três endereços. Repete comigo.", "apontar" },
          { "andre", "Terminal, hospital, Paço." },
          { "mae", "E não come no caminho. Eu contei os bifes.", "apontar" },
        } },
      { tipo = "entrar_carro", texto = "Pegue um veículo para as entregas" },
      { tipo = "falar", com = "fiscal_onibus", lugar = "terminal-vila-arens", prazo = 260, texto = "1ª marmita: Terminal Vila Arens, antes de esfriar",
        falas = {
          { "fiscal_onibus", "Ainda tá quente! O último entregador me trouxe um picolé de feijão.", "comemorar" },
          { "andre", "Elogio pra cozinheira eu entrego de graça." },
        } },
      { tipo = "entrar_carro", texto = "Volte para o veículo" },
      { tipo = "falar", com = "enfermeira", lugar = "sao-vicente", prazo = 220, texto = "2ª marmita: Hospital da Colina, antes de esfriar",
        falas = {
          { "enfermeira", "Doze horas de plantão e cheiro de bife. Eu vou chorar.", "comemorar" },
          { "andre", "Chora depois. Come primeiro." },
        } },
      { tipo = "entrar_carro", texto = "Volte para o veículo" },
      { tipo = "falar", com = "prado", lugar = "paco", tira = true, prazo = 280, texto = "3ª marmita: Paço Municipal, antes de esfriar",
        falas = {
          { "prado", "Pontual. Isso é raro no meu ramo.", "parado" },
          { "andre", "E qual é o seu ramo?" },
          { "prado", "Eu levo coisas de um lado para o outro. Como você. Silas Prado, prazer.", "acenar" },
          { "prado", "Diga à Dona Rosa que a farofa estava ótima... André.", "parado" },
          { "andre", "Eu não falei o meu nome." },
        } },
    },
  },
  {
    id = "carona_do_estadio", titulo = "Saída do Estádio", recompensa = 200,
    diario = "Tirei o Rafa do estádio antes que uma turma o alcançasse. A moto dele sumiu. E a aposta, ele tinha ganhado: quem perdeu é que não quis pagar.",
    ligacao = { de = "Rafa", texto = "André, corre aqui no Jayme Cintra! O jogo acabou, minha moto sumiu e tem uma turma querendo conversar comigo. Conversar com aspas!" },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro e vá buscar o Rafa" },
      { tipo = "falar", com = "rafa", lugar = "jayme-cintra", embarca = true, texto = "Ache o Rafa na saída do estádio",
        falas = {
          { "rafa", "Nunca fiquei tão feliz de ver a sua cara!", "comemorar" },
          { "andre", "Cadê a moto?" },
          { "rafa", "Boa pergunta! Faz ela depois. Tá vendo aqueles dois ali? Então. Vamos.", "torcer" },
        } },
      { tipo = "entrar_carro", texto = "Entre no carro com o Rafa. Rápido!" },
      { tipo = "despistar", agressores = 1, max = 140, desce = true, texto = "Despiste a turma do estádio",
        conversa = {
          { "rafa", "Eles tão vindo! Vira! Vira de novo!" },
          { "andre", "Quanto você perdeu nessa aposta, Rafa?" },
          { "rafa", "Perdi? Eu GANHEI. Eles é que não querem pagar!" },
          { "andre", "E por que você tá fugindo?" },
          { "rafa", "Porque eu comemorei demais." },
        } },
      { tipo = "esperar", segundos = 5, texto = "Rafa: 'Fico te devendo. Agora só falta achar quem pegou a minha moto.'" },
    },
  },
  {
    id = "moto_do_rafa", titulo = "A Moto do Rafa", recompensa = 220,
    diario = "Achei a moto do Rafa com a Nina, que comprou sem saber que era roubada. Ela devolveu. Pilota melhor que nós dois juntos.",
    ligacao = { de = "Rafa", texto = "ACHARAM! Tem alguém desfilando com a minha moto perto do Complexo Argos. Para ela, André, mas pelo amor de Deus, sem riscar!" },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro ou uma moto" },
      { tipo = "ir_ate", lugar = "argos", raio = 60, texto = "Vá até o Complexo Argos" },
      { tipo = "perseguir", distancia = 900, veiculo = "moto", nome = "a moto", vel = 14.5, prazo = 220, texto = "Encoste na moto do Rafa até ela parar",
        conversa = {
          { "rafa", "É ela! Eu conheço esse ronco! Tá vendo o adesivo de uva?" },
          { "andre", "Quem tá em cima pilota muito, Rafa." },
          { "rafa", "Para de elogiar e alcança!" },
        } },
      { tipo = "falar", com = "nina", distancia = 35, texto = "Fale com quem estava na moto",
        falas = {
          { "nina", "Você dirige feio, mas não desiste. O que foi?", "apontar" },
          { "andre", "Essa moto é de um amigo meu. Foi roubada no estádio." },
          { "nina", "Roubada? Eu paguei por ela. Tenho até recibo... de uma tal Prado Cargas.", "torcer" },
          { "andre", "De novo esse nome." },
          { "nina", "Leva a moto. Mas me deve uma corrida. Nina, a que ia ganhar de você.", "acenar" },
        } },
    },
  },
  {
    id = "noite_no_polytheama", titulo = "Noite no Teatro", recompensa = 230,
    diario = "Segui um assessor do Prado desde o Polytheama. Ele entregou uma pasta a um fiscal de cargas, que acenou para mim como se me conhecesse.",
    ligacao = { de = "Marta, repórter", texto = "André, a firma dos seus recibos paga camarote no Polytheama. Hoje um assessor do Prado saiu com uma pasta embaixo do braço. Me encontra na frente do teatro." },
    etapas = {
      { tipo = "falar", com = "marta", lugar = "polytheama", texto = "Encontre a Marta no Teatro Polytheama",
        falas = {
          { "marta", "Silas Prado. Empresa limpa, sorriso limpo, caminhão que nunca para em fiscalização.", "parado" },
          { "andre", "Eu entreguei marmita pra ele. Ele sabia o meu nome." },
          { "marta", "Então ele também está investigando. O assessor sai por aquela rua. De longe, André.", "apontar" },
        } },
      { tipo = "entrar_carro", texto = "Entre num carro discreto" },
      { tipo = "seguir", distancia = 850, min = 14, max = 120, veiculo = "sedan", nome = "o assessor", prazo = 260, texto = "Siga o assessor até o encontro",
        conversa = {
          { "marta", "Se ele olhar pelo retrovisor, você está procurando vaga." },
          { "andre", "Procurando vaga há dez quarteirões." },
          { "marta", "No Centro? Totalmente possível." },
        } },
      { tipo = "falar", com = "marta", distancia = 70, texto = "Conte à Marta o que você viu",
        falas = {
          { "andre", "Ele deu a pasta pra um homem de colete. Fiscal de cargas." },
          { "marta", "O fiscal que nunca acha nada nos caminhões do Prado. Agora a gente sabe por quê.", "apontar" },
          { "andre", "Tem mais. O fiscal olhou pra mim e acenou. Como se me conhecesse." },
          { "marta", "...Você tem certeza de que nunca viu esse homem?", "parado" },
        } },
    },
  },
  {
    id = "cinco_curvas", titulo = "Cinco Curvas", recompensa = 350,
    diario = function()
      if decisoes.cinco_curvas == 2 then return "Ganhei o racha das cinco curvas, da Ponte Torta à Ponte Torta. O carro rival era da Prado Cargas. Escolhi ganhar dinheiro com frete antes de mexer nos papéis." end
      return "Ganhei o racha das cinco curvas, da Ponte Torta à Ponte Torta. O carro rival era da Prado Cargas. Escolhi ir atrás dos papéis primeiro."
    end,
    ligacao = { de = "Nina", texto = "Lembra que você me deve uma corrida? Ponte Torta, agora. Cinco curvas pelo Centro. Quem ganhar escolhe o próximo trabalho." },
    etapas = {
      { tipo = "falar", com = "nina", lugar = "ponte-torta", texto = "Encontre a Nina na Ponte Torta",
        falas = {
          { "nina", "Catedral, teatro, Argos, Mercadão e volta pra Ponte. Sem atropelar ninguém.", "apontar" },
          { "rafa", "Eu narro! \"Lá vem o André, em último...\"", "comemorar" },
          { "andre", "E aquele carro preto?" },
          { "nina", "Não convidei. Mas se quer perder também, que venha.", "parado" },
        } },
      { tipo = "entrar_carro", texto = "Entre num veículo rápido" },
      { tipo = "corrida", pontos = { "catedral", "polytheama", "argos", "mercadao", "ponte-torta" }, rivais = 2, raio = 32, texto = "Chegue antes dos rivais",
        conversa = {
          { "rafa", "Largaram! E o André já errou o câmbio!" },
          { "nina", "O preto joga sujo. Não deixa ele fechar você." },
          { "rafa", "Peraí... o que é aquele adesivo na porta dele?" },
        } },
      { tipo = "falar", com = "nina", distancia = 40, texto = "Fale com a Nina",
        falas = {
          { "nina", "Tá bom. Você dirige menos feio do que eu pensava.", "comemorar" },
          { "rafa", "Gente, o adesivo do carro preto: Prado Cargas! Eles tavam medindo a gente!", "apontar" },
          { "andre", "Então vamos dar trabalho pra eles medirem." },
          { "nina", "Trato é trato. Você ganhou, você escolhe.", "parado" },
        } },
      { tipo = "escolha", texto = "Qual é o próximo trabalho?", opcoes = {
        { texto = "1 · Os papéis: a Marta paga R$ 100 a mais pela investigação", etapas = {
          { tipo = "esperar", segundos = 4, texto = "Nina: 'Papelada. Que emoção. Me chama quando tiver motor.'" } } },
        { texto = "2 · O frete: a Nina arruma carga melhor, R$ 100 a mais", etapas = {
          { tipo = "esperar", segundos = 4, texto = "Nina: 'Agora sim! Vou falar com um pessoal da Estação.'" } } },
      } },
    },
  },
  {
    id = "folha_do_prado", titulo = "O Nome no Topo", recompensa = 260,
    diario = "Juntei os recibos com a folha arrancada: o dinheiro do Cardim vinha do Silas Prado. E uma das assinaturas é do antigo dono da casa onde eu moro.",
    ligacao = { de = "Marta, repórter", texto = "Os recibos do porta-malas têm número. Se eu juntar com a folha que faltava na lista, a gente acha quem pagava o Cardim. O Seu Dito disse que escondeu o resto na Pinacoteca." },
    etapas = {
      { tipo = "falar", com = "dito", lugar = "pinacoteca", texto = "Encontre o Seu Dito na Pinacoteca",
        falas = {
          { "dito", "Escondi os papéis aqui em volta. Ninguém procura papel velho perto de quadro.", "apontar" },
          { "andre", "Escondeu na rua, Seu Dito?" },
          { "dito", "Escondi BEM. O problema é que hoje ventou.", "torcer" },
        } },
      { tipo = "coletar", objeto = "nota", n = 5, distancia = 48, prazo = 240, texto = "Ache os papéis em volta da Pinacoteca" },
      { tipo = "falar", com = "dito", distancia = 45, da = "envelope", texto = "Mostre os papéis ao Seu Dito",
        falas = {
          { "dito", "Tá tudo aí. Ó: pagamento, pagamento, pagamento. E sempre a mesma letra no topo.", "apontar" },
          { "andre", "S. P. ... Silas Prado." },
          { "dito", "O Cardim era só o carteiro, menino. Leva pra moça do jornal, lá no Solar.", "parado" },
        } },
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao Solar do Barão" },
      { tipo = "falar", com = "marta", lugar = "solar", tira = true, texto = "Leve os papéis à Marta, no Solar do Barão",
        falas = {
          { "marta", "Fecha. O dinheiro da festa saiu do Prado, passou pelo Cardim e voltou em dobro para o Prado.", "comemorar" },
          { "andre", "E essa outra assinatura, embaixo?" },
          { "marta", "Eu ia falar disso. É de quem vendeu uma casa na Rua do Retiro, anos atrás.", "parado" },
          { "andre", "Que casa?" },
          { "marta", "A sua, André.", "apontar" },
        } },
    },
    ao_concluir = function() if decisoes.cinco_curvas == 1 then jogo.dinheiro(100) end end,
  },
  -- ================= CAPÍTULO 3: ESTRADA (21 a 25) =================
  {
    id = "primeiro_frete", titulo = "Primeiro Frete", recompensa = 280,
    diario = "Fiz o meu primeiro frete limpo. No meio do caminho o cliente cancelou: o Prado ofereceu metade do preço. A Lu ficou com a carga.",
    ligacao = { de = "Seu Dito", texto = "André, arrumei um furgão emprestado e um frete honesto. Honesto, ouviu? Até estranhei. Me encontra na Estação." },
    etapas = {
      { tipo = "falar", com = "dito", lugar = "estacao", texto = "Encontre o Seu Dito na Estação",
        falas = {
          { "dito", "Louça de restaurante. Se chacoalhar, vira caco.", "apontar" },
          { "andre", "Quem é o cliente?" },
          { "dito", "Um armazém, na saída pra rodovia. Paga na entrega. Se pagar.", "torcer" },
        } },
      { tipo = "entrar_carro", carro = "furgao", traz = true, texto = "Entre no furgão carregado" },
      { tipo = "ir_ate", distancia = 1100, raio = 22, carga = 4, prazo = 260, texto = "Leve a louça até o armazém",
        conversa = {
          { "dito", "Firma nova: você dirige, eu dou palpite. Meio a meio." },
          { "andre", "O palpite vale metade?" },
          { "dito", "O meu? Vale mais, tô fazendo desconto." },
        } },
      { tipo = "ir_ate", lugar = "parque-uva", raio = 45, carga = 4, prazo = 480, texto = "O cliente cancelou! A Lu fica com a louça: Parque da Uva",
        conversa = {
          { "dito", "O homem do armazém ligou. Cancelou. O Prado faz pela metade do preço." },
          { "andre", "Metade nem paga o combustível." },
          { "dito", "Ele não quer ganhar, menino. Ele quer que você perca." },
          { "lu", "André, é a Lu. O Dito me contou. Eu preciso de louça pra festa. Traz pra cá!" },
        } },
      { tipo = "falar", com = "lu", distancia = 40, texto = "Entregue a louça à Lu",
        falas = {
          { "lu", "Tudo inteiro! Você devia fazer isso da vida.", "comemorar" },
          { "andre", "Tão tentando não deixar." },
          { "lu", "O Prado, né? Ele também leva a minha uva. Levava. Me liga amanhã.", "apontar" },
        } },
    },
    ao_evento = function(ev, a) carga_fragil(ev, a, "a louça", 4) end,
    ao_concluir = function() if decisoes.cinco_curvas == 2 then jogo.dinheiro(100) end end,
  },
  {
    id = "pedagio_do_prado", titulo = "O Pedágio do Prado", recompensa = 300,
    diario = "Dois carros da Prado Cargas tentaram me tirar da rua. Despistei os dois. Um dos motoristas pediu desculpa pelo rádio: está há três meses sem salário.",
    ligacao = { de = "Nina", texto = "André, tem dois carros pretos parados na rua do furgão. Não vieram admirar a pintura. Tira a carga daí que eu vou olhando de longe." },
    etapas = {
      { tipo = "entrar_carro", carro = "furgao", traz = true, texto = "Entre no furgão antes deles" },
      { tipo = "despistar", agressores = 2, max = 150, texto = "Despiste os carros da Prado Cargas",
        conversa = {
          { "nina", "Os dois saíram atrás de você. Usa as ruas pequenas!" },
          { "nivaldo", "Ô do furgão... tá na escuta? Aqui é do carro de trás." },
          { "andre", "Quem tá falando?" },
          { "nivaldo", "Desculpa, moço. É ordem. Se eu não vier, não recebo. E já são três meses sem receber." },
          { "andre", "Então freia um pouquinho." },
          { "nivaldo", "...O freio tá mesmo meio esquisito hoje." },
        } },
      { tipo = "ir_ate", distancia = 500, raio = 20, texto = "Leve o furgão até a Nina" },
      { tipo = "falar", com = "nina", distancia = 40, texto = "Fale com a Nina",
        falas = {
          { "nina", "Eu ouvi pelo rádio. O motorista deles pediu desculpa?", "parado" },
          { "andre", "Três meses sem salário. O Prado não paga nem quem bate por ele." },
          { "nina", "Quem não paga motorista acaba andando a pé.", "comemorar" },
        } },
    },
  },
  {
    id = "comboio", titulo = "Comboio", recompensa = 380,
    diario = "Escoltei dois caminhões da Lu até a Rota da Uva e do Vinho. O segundo estava vazio de propósito: ela queria ver quem ia atacar.",
    ligacao = { de = "Lu da Uva", texto = "André, a safra sai hoje, em dois caminhões, e não é com o Prado. Já me avisaram que \"a estrada anda perigosa\". Vem comigo?" },
    etapas = {
      { tipo = "falar", com = "lu", distancia = 220, texto = "Encontre a Lu",
        falas = {
          { "lu", "Os caminhões esperam na estrada do Caxambu. Você vai junto e não deixa ninguém encostar.", "apontar" },
          { "rafa", "Eu vou no segundo! Sempre quis buzinar um caminhão.", "comemorar" },
          { "andre", "E se encostarem?" },
          { "lu", "Fecha eles. Do seu jeito feio.", "apontar" },
        } },
      { tipo = "entrar_carro", texto = "Pegue um carro resistente" },
      { tipo = "ir_ate", lugar = "rota-vinho", raio = 950, texto = "Encontre os caminhões na estrada do Caxambu" },
      { tipo = "escoltar", lugar = "rota-vinho", n = 2, agressores = 4, texto = "Fique perto do comboio",
        conversa = {
          { "lu", "Tô vendo você no retrovisor. Devagar que uva não gosta de pressa." },
          { "rafa", "Aqui atrás tudo certo! Aliás, tá um vazio aqui..." },
          { "lu", "Rafa, quieto." },
          { "andre", "Carro preto vindo. Segura firme." },
        } },
      { tipo = "falar", com = "lu", distancia = 45, texto = "Fale com a Lu",
        falas = {
          { "lu", "Chegou tudo! Quer dizer... chegou um.", "comemorar" },
          { "rafa", "O meu tava VAZIO, André! Eu protegi ar!", "torcer" },
          { "lu", "De propósito. Só três pessoas sabiam qual era o cheio. E eles foram direto no caminhão.", "apontar" },
          { "andre", "Então alguém contou." },
          { "lu", "Contou. E agora eu sei quem não convidar pra festa.", "parado" },
        } },
    },
  },
  {
    id = "vagao_esquecido", titulo = "O Vagão Esquecido", recompensa = 300,
    diario = "Achei quatro notas fiscais no Complexo Fepasa. São de cargas que nunca existiram: o Prado recebe duas vezes pelo mesmo caminhão.",
    ligacao = { de = "Seu Dito", texto = "Menino, lembrei de uma coisa. No tempo do Cardim eu deixava umas notas lá na Fepasa, perto dos vagões. O vigia fecha o portão cedo. Vem ligeiro!" },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao Complexo Fepasa" },
      { tipo = "falar", com = "dito", lugar = "fepasa", texto = "Encontre o Seu Dito no Complexo Fepasa",
        falas = {
          { "dito", "Trabalhei aqui antes do Cardim. Esse lugar era só barulho e café.", "acenar" },
          { "andre", "Onde estão as notas, Seu Dito?" },
          { "dito", "Quatro. Em volta. Eu escondia uma em cada canto, por segurança. E esqueci os cantos.", "torcer" },
        } },
      { tipo = "coletar", objeto = "nota", n = 4, distancia = 62, prazo = 170, texto = "Ache as notas antes de o vigia fechar o portão" },
      { tipo = "ir_ate", distancia = 130, a_pe = true, raio = 9, prazo = 75, texto = "O vigia vem vindo! Saia a pé, sem chamar atenção",
        conversa = {
          { "dito", "Anda normal. Assobia." },
          { "andre", "Eu não sei assobiar." },
          { "dito", "Então anda normal e reza." },
        } },
      { tipo = "falar", com = "marta", distancia = 60, da = "envelope", texto = "Mostre as notas à Marta",
        falas = {
          { "marta", "Essa carga aqui... quarenta toneladas de telha, para um endereço que é um lago.", "apontar" },
          { "andre", "Telha para peixe." },
          { "marta", "A carga nunca existiu. Ele recebe pelo frete que faz e pelo que inventa. Duas vezes.", "parado" },
          { "marta", "Falta alguém de dentro que confirme. Você conhece algum motorista dele?", "apontar" },
          { "andre", "Conheço uma voz." },
        } },
    },
  },
  {
    id = "motorista_sem_salario", titulo = "Motorista Sem Salário", recompensa = 320,
    diario = function()
      if decisoes.segunda_lista == 1 then return "Busquei o Nivaldo, largado na estrada por falar demais. Ele é primo do Zé. Foi o Zé quem me ligou pedindo ajuda: a gente voltou a se falar." end
      return "Busquei o Nivaldo, largado na estrada por falar demais. Ele é primo do Zé e topa contar o que sabe do Prado."
    end,
    ligacao = function()
      if decisoes.segunda_lista == 1 then return { de = "Zé", texto = "André... sou eu, o Zé. Eu sei que faz tempo. Não é por mim. Largaram o meu primo na estrada, no meio do nada. Você é o único que eu tenho pra ligar." } end
      return { de = "Zé", texto = "André! Largaram um motorista do Prado na estrada, por falar demais no rádio. É o meu primo Nivaldo! A gente tem que buscar ele!" }
    end,
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro" },
      { tipo = "falar", com = "nivaldo", distancia = 1300, embarca = true, prazo = 300, texto = "Ache o motorista na beira da estrada",
        falas = {
          { "nivaldo", "Você é o do furgão! Eu conheço essa voz.", "acenar" },
          { "andre", "E você é o do freio esquisito." },
          { "nivaldo", "Tomaram a chave, o celular e a marmita. A marmita doeu.", "torcer" },
          { "andre", "Entra. Vão voltar pra ver se você ainda tá aqui." },
        } },
      { tipo = "entrar_carro", texto = "Volte para o carro com o Nivaldo" },
      { tipo = "ir_ate", lugar = "terminal-central", raio = 45, carga = 4, prazo = 420, texto = "Leve o Nivaldo ao Terminal Central. Ele está machucado: vá macio",
        conversa = {
          { "nivaldo", "Tem dia que eu carrego o caminhão. Tem dia que eu carrego só a nota." },
          { "andre", "Só a nota?" },
          { "nivaldo", "Caminhão vazio, nota cheia. Passa na balança e o fiscal nem olha." },
          { "andre", "Você contaria isso pra uma repórter?" },
          { "nivaldo", "Três meses sem salário, moço. Eu conto até cantando." },
        } },
      { tipo = "falar", com = "ze", distancia = 40, desce = true, texto = "Fale com o Zé", se = function() return decisoes.segunda_lista == 1 end,
        falas = {
          { "ze", "Nivaldo! Primo! Você tá inteiro?", "comemorar" },
          { "nivaldo", "Tô com fome. Mas inteiro." },
          { "ze", "André... depois da folha, eu achei que você nunca mais ia atender.", "parado" },
          { "andre", "Eu também achei. Mas você ligou por ele, não por você." },
          { "ze", "Tô trabalhando direito agora. Se precisar de mim, eu venho.", "acenar" },
        } },
      { tipo = "falar", com = "ze", distancia = 40, desce = true, texto = "Fale com o Zé", se = function() return decisoes.segunda_lista ~= 1 end,
        falas = {
          { "ze", "Nivaldo! Primo! Você tá inteiro?", "comemorar" },
          { "nivaldo", "Tô com fome. Mas inteiro." },
          { "ze", "Eu falei que o André buscava. Eu falei!", "pular" },
          { "andre", "Primo, Zé? Por que você nunca me contou?" },
          { "ze", "Porque ele trabalhava pro Prado. E eu já tinha dado trabalho demais.", "torcer" },
        } },
      { tipo = "esperar", segundos = 6, texto = "Mensagem de número desconhecido: 'Belo resgate, André. O próximo frete é seu. Vamos conversar. S. P.'" },
    },
    ao_evento = function(ev, a) carga_fragil(ev, a, "o Nivaldo", 4) end,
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
