-- Missões de Resenha Jundiaí (versão C++).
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
--   comprar     { lugar, custo, pega = ponto do balcão onde se pega antes de pagar }                      entrar na loja a pé e pagar no caixa (tecla E)
--   esperar     { segundos }                          pausa curta (diálogo)
--   corrida     { pontos = {lugares...}, prazo, rivais } passar por todos os pontos, em ordem; rivais = quantos carros disputam (até 4);
--                                                     freia = o rival para de propósito antes da chegada
--   perseguir   { ate = lugar | distancia, prazo }    um carro foge até o lugar: encoste nele e segure 2,5 s
--                                                     (perseguir e seguir: veiculo = "moto"..., nome = "a moto", vel = m/s)
--   escoltar    { lugar | distancia, n, agressores }  de 1 a 10 veículos (caminhões, `carro` ou a lista `frota`) vão até o lugar: feche quem tentar encostar
--   despistar   { agressores, max }                   carros (não a polícia) perseguem: abra `max` metros por 4 s
--   fugir       { estrelas, prazo }                   a polícia chega com N estrelas: despiste todas; troca = ela procura o
--                                                     CARRO: só acaba trocando de carro sem ninguém ver (`carro` = o que deixam perto)
--   voo         { lugar, n, distancia, raio, alto }   pilotar (a missão empresta o avião) por N anéis no céu, em volta do lugar;
--                                                     presa = atrás de um avião em fuga, que no fim pousa num terreno dali
--   taxi        { corridas }                          completar corridas de táxi (T dentro do táxi)
--   escolha     { opcoes = { {texto, etapas}, ... } } o jogador escolhe (tecla 1 ou 2): as etapas da opção entram em seguida
--   falar       { com, lugar | distancia, falas, da, tira, embarca, prazo }
--                                                     encontrar um personagem 3D na calçada e conversar (cena com câmera);
--                                                     falas = { {"quem", "texto", "gesto"}, ... }, quem = id ou "andre";
--                                                     gesto = parado, acenar, apontar, comemorar, empurrar, pular, torcer;
--                                                     da = objeto que o André recebe · tira = entrega o que tem na mão ·
--                                                     juntos = {ids} de quem só está ali · mesa = mesa do café: os presentes sentam em volta ·
--                                                     embarca = quem conversou passa a acompanhar o André
--   coletar     { objeto, n, distancia, prazo }       pegar N objetos 3D espalhados pelas calçadas em volta
--                                                     (falar e coletar: trilha = true onde não há calçada, como na Serra)
--   seguir      { distancia | lugar, min, max, prazo } ir atrás de um carro sem encostar nem perder de vista
--   fim         {}                                    encerra o jogo (opcional: a última missão já encerra)
-- Qualquer etapa aceita `conversa` (falas em legenda, enquanto se dirige) e `desce = true` (o acompanhante desembarca).
-- Falhar volta ao último ponto de retorno: o começo da etapa (ou o "pegue um carro" logo antes dela), com o objeto na
-- mão e o acompanhante que havia ali. Nenhuma falha recomeça a missão.
-- `se = função` numa etapa: ela só existe se a função devolver verdadeiro. `ligacao` e `diario` podem ser função também.
-- As escolhas ficam em `decisoes[<id da missão>] = 1 ou 2` e vão para o jogo salvo.
-- Objetos: maleta, sacola, caixa_uva, envelope, marmita, nota, agua, amostra, vitral, mapa, lona, contrato, gravador, chave.
-- Qualquer texto, número ou lista de falas pode ser uma função, chamada quando a etapa começa (muda conforme as decisões).
-- `chuva = 0..1` na missão fecha o tempo enquanto ela durar.
-- Lugares: os ids do Guia (src/map/LugaresJundiai.json) ou os pontos de jogo "caixa" (caixa do Empório da Resenha),
-- "dom" (porta do Empório), "casa" (onde o André começa) e "aeroporto" (porta do terminal). A POSIÇÃO vem dos dados do mapa em tempo de execução.
--
-- A história nasceu das 8 missões do jogo web e cresceu: 50 missões (docs/roteiro-50-missoes.md) com personagens em 3D. O jogo salvo guarda o `id`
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
  cida   = { nome = "Cida, motorista", modelo = "multidao_32" },
  vitor  = { nome = "Vítor, piloto",   modelo = "multidao_18" },
  ines   = { nome = "Inês, guarda-parque", modelo = "ines" },
  caio   = { nome = "Caio, topógrafo", modelo = "caio" },
  angelo = { nome = "Seu Ângelo",      modelo = "angelo" },
  bia    = { nome = "Bia da vinícola", modelo = "multidao_36" },
  otavio = { nome = "Seu Otávio",      modelo = "multidao_33" },
  capataz = { nome = "Encarregado da obra", modelo = "multidao_31" },
  assessor = { nome = "Assessor do Prado", modelo = "multidao_35" },
  amelia = { nome = "Dona Amélia, do cartório", modelo = "multidao_34" },
  delegada = { nome = "Sargento Lívia", modelo = "tipo_policial_f" },
}

-- Jogos salvos antigos: missão de número N (a partir de 0) → id.
ordem_antiga = { "compras_no_dom", "recado", "entrega", "interceptacao", "corrida", "blitz", "carro_do_chefe", "final" }

-- Decisões que mudam a história (sem decisão guardada, vale o caminho da prova entregue).
function vendeu_envelope() return decisoes.na_cola == 2 end
function entregou_envelope() return not vendeu_envelope() end
-- Quem anda com o André depois que a história acaba (id do personagem ou nil).
function parceiro()
  if decisoes.dono_da_cidade == 2 then return nil end -- ficou com a empresa: anda sozinho
  if decisoes.segunda_lista == 2 or (decisoes.segunda_lista == 1 and decisoes.perdoar == 1) then return "ze" end
end
-- Quem entregava os passos do André ao Prado: o Zé, magoado, se o nome dele foi para o jornal; senão, o Rafa, endividado.
function traidor() return decisoes.segunda_lista == 1 and "ze" or "rafa" end
function foi_o_ze() return traidor() == "ze" end
function perdoou() return decisoes.perdoar == 1 end
function rasgou_cheque() return decisoes.vindima ~= 1 end
-- Quem voa com o André na 49: o Rafa, se ainda estiver por perto; senão, a Nina.
function copiloto() return (foi_o_ze() or perdoou()) and "rafa" or "nina" end
-- Carreata da 47: cada pessoa ajudada no caminho põe o seu veículo na fila (de 4 a 10).
function carreata()
  local f = { "caminhao", "moto", "caminhao", "caminhao" }                                     -- Nivaldo, Nina e os motoristas
  if rasgou_cheque() then for _, v in ipairs({ "trator", "picape", "trator" }) do f[#f + 1] = v end end -- a Lu e os produtores
  if perdoou() then f[#f + 1] = "hatch" end                                                      -- quem traiu e foi perdoado
  if decisoes.segunda_lista ~= 1 then f[#f + 1] = "sedan" end                                   -- o Zé, que nunca saiu do lado
  if entregou_envelope() then f[#f + 1] = "taxi" end                                             -- a Marta e a imprensa
  return f
end

-- Carga frágil: cada batida forte conta. Quem falha a missão é a etapa (`carga` = quantas ela aguenta).
function carga_fragil(ev, forca, o_que, aguenta)
  if ev ~= "batida" or forca <= 4 then return end
  local total, max = jogo.dano(1), aguenta or 3
  if total < max then jogo.hud(string.format("Batida! (%d/%d) — cuidado com %s", math.floor(total), max, o_que)) end
end

missoes = {
  {
    id = "compras_no_dom", titulo = "Compras no Empório da Resenha", recompensa = 40,
    diario = "Fiz as compras da mãe no Empório da Resenha. Ela disse que o Zé andava me procurando, com cara de quem aprontou.",
    ligacao = { de = "Mãe", texto = "André, passa no Empório da Resenha aqui na Rua do Retiro e compra pão, leite e café, por favor! Eu te espero na rua de baixo." },
    etapas = {
      { tipo = "comprar", lugar = "caixa", pega = "padaria", custo = 30.30, da = "sacola", texto = "Entre no Empório da Resenha, pegue as compras e pague no caixa" },
      { tipo = "falar", com = "mae", distancia = 140, tira = true, texto = "Leve a sacola até a sua mãe",
        falas = {
          { "mae", "Até que enfim, filho! Achei que tinha ido buscar o café lá na roça.", "acenar" },
          { "andre", "Fila no caixa, mãe. O Empório da Resenha tava cheio." },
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
  {
    id = "vidro", titulo = "Cuidado, Vidro!", recompensa = 320,
    diario = "Levei os vitrais do JundiAQUI até o Centro de Cultura sem quebrar nada. Um deles tem o logotipo da Prado Cargas bem no meio. Até a reforma ele batiza.",
    ligacao = { de = "Dona Zélia", texto = "André, meu filho! Os vitrais da reforma do Centro de Cultura estão no JundiAQUI Shopping. A transportadora sumiu. Adivinha qual era." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao JundiAQUI Shopping" },
      { tipo = "falar", com = "zelia", lugar = "jundiai-shopping", texto = "Encontre a Dona Zélia no JundiAQUI Shopping",
        falas = {
          { "zelia", "São quatro vitrais. Feitos à mão. Um deles levou três meses.", "apontar" },
          { "andre", "E se eu bater?" },
          { "zelia", "Aí eu choro, o artista chora e você varre.", "parado" },
        } },
      { tipo = "coletar", objeto = "vitral", n = 4, distancia = 34, prazo = 200, texto = "Junte os vitrais que deixaram na calçada" },
      { tipo = "entrar_carro", carro = "furgao", traz = true, texto = "Leve os vitrais para o furgão" },
      { tipo = "ir_ate", lugar = "sesc", raio = 40, carga = 3, prazo = 540, texto = "Leve os vitrais ao Centro de Cultura e Esporte",
        conversa = {
          { "zelia", "Devagar na lombada. E no buraco. E na curva." },
          { "andre", "Dona Zélia, sobrou algum lugar para acelerar?" },
          { "zelia", "Na subida, meu filho. Na subida pode." },
        } },
      { tipo = "falar", com = "zelia", distancia = 45, texto = "Confira os vitrais com a Dona Zélia",
        falas = {
          { "zelia", "Inteirinhos! Olha a luz passando...", "comemorar" },
          { "andre", "Dona Zélia. Esse aqui, no meio. Isso é um caminhãozinho?" },
          { "zelia", "É a marca da Prado Cargas. Ele \"doou\" a reforma. Pôs o nome até na janela.", "apontar" },
          { "andre", "Quem doa não precisa assinar no vidro." },
        } },
    },
    ao_evento = function(ev, a) carga_fragil(ev, a, "os vitrais", 3) end,
  },
  {
    id = "sombra", titulo = "A Sombra", recompensa = 280,
    diario = "Segui o fiscal do teatro do Míni Shopping até o Paço. A mala dele estava vazia. Era isca: agora sabem qual é o meu carro.",
    ligacao = { de = "Marta, repórter", texto = "Lembra do fiscal que acenou para você no teatro? Ele está no Míni Shopping com uma mala. Eu quero saber onde ela para." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao Míni Shopping" },
      { tipo = "falar", com = "marta", lugar = "maxi-shopping", texto = "Encontre a Marta no Míni Shopping",
        falas = {
          { "marta", "Ele entrou com a mala, comeu um pastel e está saindo com a mala. Suspeitíssimo.", "apontar" },
          { "andre", "O pastel ou a mala?" },
          { "marta", "Segue de longe. Nem colado, nem perdido.", "parado" },
        } },
      { tipo = "entrar_carro", texto = "Entre num carro discreto" },
      { tipo = "seguir", lugar = "paco", min = 14, max = 120, veiculo = "sedan", nome = "o fiscal", prazo = 320, texto = "Siga o fiscal com a mala",
        conversa = {
          { "marta", "Está vendo ele?" },
          { "andre", "Estou. Ele dá seta até para mudar de estação no rádio." },
          { "marta", "Gente que anda certinho demais está querendo ser vista." },
        } },
      { tipo = "coletar", objeto = "maleta", n = 1, distancia = 30, texto = "Ele largou a mala e sumiu. Pegue a mala" },
      { tipo = "falar", com = "marta", distancia = 60, texto = "Abra a mala com a Marta",
        falas = {
          { "andre", "Vazia. Só tem um bilhete: \"Bom motorista\"." },
          { "marta", "Era isca. Ele queria ver quem vinha atrás.", "torcer" },
          { "andre", "Então agora eles sabem qual é o meu carro." },
          { "marta", "E a placa. Não dorme com ele na frente de casa hoje.", "apontar" },
        } },
    },
  },
  {
    id = "carro_marcado", titulo = "Carro Marcado", recompensa = 340,
    diario = "Fizeram uma denúncia falsa e todas as viaturas procuraram o meu carro. Troquei de carro sem ninguém ver e sumi. A ligação saiu do telefone da cozinha da minha mãe.",
    ligacao = { de = "Nina", texto = "André, sai daí! Está no rádio da polícia: a cor e a placa do seu carro. Denúncia de roubo. Eu deixo outro carro no caminho, mas ninguém pode ver você trocar." },
    etapas = {
      { tipo = "entrar_carro", texto = "Entre no carro e saia dessa rua" },
      { tipo = "fugir", troca = true, estrelas = 2, carro = "hatch", prazo = 420, texto = "Suma da vista das viaturas",
        conversa = {
          { "nina", "Eles não procuram você. Procuram o CARRO." },
          { "andre", "Eu gosto desse carro." },
          { "nina", "Gosta dele amanhã. Vira a esquina, some e troca." },
        } },
      { tipo = "falar", com = "nina", distancia = 200, texto = "Encontre a Nina",
        falas = {
          { "nina", "Limparam a ocorrência. Denúncia falsa. Quer saber de onde ligaram?", "parado" },
          { "andre", "Do escritório do Prado?" },
          { "nina", "Rua do Retiro. O número é da casa da sua mãe.", "apontar" },
        } },
      { tipo = "falar", com = "mae", lugar = "casa", texto = "Fale com a sua mãe",
        falas = {
          { "andre", "Mãe, quem usou o telefone da cozinha hoje?" },
          { "mae", "Um moço da companhia telefônica. Tão educado! Fez uma ligação de teste. Dei até bolo.", "acenar" },
          { "andre", "Ele me denunciou para a polícia, mãe." },
          { "mae", "E eu dei o pedaço da ponta, que é o seu!", "torcer" },
          { "mae", "Da próxima vez ele leva é vassourada.", "apontar" },
        } },
    },
  },
  {
    id = "greve", titulo = "Dia de Greve", recompensa = 300,
    diario = "Levei água e comida aos motoristas parados nos dois terminais e na Estação. O Prado apareceu com lanche para todo mundo e quase virou a greve a favor dele.",
    ligacao = { de = "Nivaldo", texto = "André, a gente parou. Todo mundo, até os do Prado. Só que ninguém trouxe almoço. Dá para alimentar uma greve?" },
    etapas = {
      { tipo = "coletar", objeto = "agua", n = 4, distancia = 45, texto = "Junte os fardos de água que o pessoal separou" },
      { tipo = "entrar_carro", texto = "Ponha tudo no carro" },
      { tipo = "falar", com = "cida", lugar = "terminal-vila-arens", prazo = 420, da = "marmita", texto = "Leve água ao Terminal Vila Arens",
        falas = {
          { "cida", "Água gelada! Você é da firma?", "comemorar" },
          { "andre", "Sou do furgão. Quem manda aqui?" },
          { "cida", "Ninguém manda. É por isso que está funcionando. Leva estas marmitas ao Central.", "apontar" },
        } },
      { tipo = "entrar_carro", texto = "Volte para o carro" },
      { tipo = "falar", com = "nivaldo", lugar = "terminal-central", prazo = 300, tira = true, texto = "Leve as marmitas ao Terminal Central",
        falas = {
          { "nivaldo", "Marmita! Desta vez ninguém toma de mim.", "comemorar" },
          { "andre", "Quantos pararam?" },
          { "nivaldo", "Todos. Corre na Estação, que lá o pessoal está desanimando.", "apontar" },
        } },
      { tipo = "entrar_carro", texto = "Volte para o carro" },
      { tipo = "falar", com = "prado", lugar = "estacao", prazo = 300, texto = "Chegue à Estação antes do fim da tarde",
        falas = {
          { "prado", "André! Pegue um lanche. Eu pago o de todo mundo.", "acenar" },
          { "cida", "Gente... ele trouxe lanche com batata.", "torcer" },
          { "andre", "Pergunta para ele do salário de três meses." },
          { "prado", "Salário é um assunto para o departamento de salário.", "parado" },
          { "cida", "Então o meu trabalho é assunto para o departamento de amanhã. Devolve a batata, pessoal!", "apontar" },
          { "prado", "Você está me saindo caro, rapaz.", "parado" },
        } },
    },
  },
  {
    id = "racha_da_anhanguera", titulo = "Racha da Anhanguera", recompensa = 400,
    diario = "Corri contra o Vítor, o melhor piloto do Prado, até o Míni Shopping, na beira da Anhanguera. Ele freou na última curva de propósito. Ele também não recebe.",
    ligacao = { de = "Nina", texto = "O Prado mandou um desafio: o Vítor contra você, até a beira da Anhanguera. Se você ganhar, eles largam um contrato de frete. Eu nunca ganhei do Vítor." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao Terminal Vila Arens" },
      { tipo = "falar", com = "vitor", lugar = "terminal-vila-arens", texto = "Encontre o piloto do Prado",
        falas = {
          { "vitor", "Centro de Cultura, Paço, Míni Shopping. Quem chegar primeiro leva o contrato.", "apontar" },
          { "nina", "Ele é bom, André. Muito bom.", "parado" },
          { "andre", "Obrigado pela confiança." },
          { "vitor", "Presta atenção na última curva. Só isso.", "parado" },
        } },
      { tipo = "entrar_carro", texto = "Entre num veículo rápido" },
      { tipo = "corrida", pontos = { "sesc", "paco", "maxi-shopping" }, rivais = 1, freia = true, raio = 34, texto = "Chegue antes do Vítor",
        conversa = {
          { "nina", "Ele está com o motor cheio. Aguenta aí!" },
          { "vitor", "Você dirige direito, furgão." },
          { "andre", "Você também. Para quem não recebe." },
          { "vitor", "...Quem te contou?" },
        } },
      { tipo = "falar", com = "vitor", distancia = 40, texto = "Fale com o Vítor",
        falas = {
          { "andre", "Você freou. Eu vi a luz." },
          { "vitor", "Freio? Que freio? Entrou poeira no meu olho.", "torcer" },
          { "vitor", "Quatro meses sem salário. Se eu ganho, ele fica com o contrato. Se eu perco, quem paga é você.", "parado" },
          { "andre", "Eu pago. Em dia." },
          { "vitor", "Então prazer. Vítor. Seu novo motorista.", "comemorar" },
        } },
    },
  },
  -- ================= CAPÍTULO 4: SERRA E VINHO (31 a 38) =================
  {
    id = "terra_a_venda", titulo = "Terra à Venda", recompensa = 300,
    diario = "Visitei três vinícolas da Rota da Uva. Todas receberam a mesma proposta, no mesmo dia, da mesma mão. A Lu também recebeu, e demorou para me contar.",
    ligacao = { de = "Lu da Uva", texto = "André, três vizinhos meus receberam proposta pela terra. No mesmo dia, com o mesmo papel. Isso não é negócio, é plano. Vem conversar com eles." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir à Rota da Uva" },
      { tipo = "falar", com = "angelo", lugar = "rota-vinho", texto = "Visite a primeira vinícola: seu Ângelo",
        falas = {
          { "angelo", "Meu avô plantou essas parreiras. O homem de gravata disse que elas \"atrapalham a vista\".", "apontar" },
          { "andre", "Que dia ele veio?" },
          { "angelo", "Terça. Ofereceu dinheiro, chaveiro e calendário. O calendário eu aceitei.", "parado" },
        } },
      { tipo = "falar", com = "bia", distancia = 260, texto = "Visite a segunda vinícola: Bia",
        falas = {
          { "bia", "Terça também! O mesmo valor. Até o mesmo erro de português no contrato.", "apontar" },
          { "andre", "Que erro?" },
          { "bia", "\"Venda sem volta\", com S. Sem trocadilho.", "torcer" },
        } },
      { tipo = "falar", com = "otavio", distancia = 260, texto = "Visite a terceira vinícola: seu Otávio",
        falas = {
          { "otavio", "Eu quase assinei. A água veio barrenta e a uva não vingou. Aí aparece alguém com dinheiro...", "parado" },
          { "andre", "Água barrenta? Desde quando?" },
          { "otavio", "Desde que abriram uma estrada lá em cima. Estrada que ninguém pediu.", "apontar" },
        } },
      { tipo = "falar", com = "lu", distancia = 200, da = "envelope", texto = "Conte à Lu o que você descobriu",
        falas = {
          { "andre", "Terça-feira, os três. Mesmo papel, mesmo valor. Quem compra é uma firma sem telefone." },
          { "lu", "Quatro.", "parado" },
          { "andre", "Quatro o quê?" },
          { "lu", "Quatro propostas. Eu também recebi. Está aqui.", "apontar" },
          { "lu", "E eu pensei em aceitar, André. Eu devia ter contado.", "torcer" },
        } },
    },
  },
  {
    id = "agua_da_serra", titulo = "Água da Serra", recompensa = 320,
    diario = "Colhi água em cinco pontos da trilha com a Inês, guarda-parque da Serra. Em cima ela é limpa, embaixo é barro. Tem máquina trabalhando escondida.",
    ligacao = { de = "Lu da Uva", texto = "A água das parreiras chegou turva de novo. Conheço quem pode ajudar: a Inês, guarda-parque da Serra do Japi. Ela não gosta de barulho. Então deixa que ela fale." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir à Serra do Japi" },
      { tipo = "falar", com = "ines", lugar = "serra-japi", trilha = true, texto = "Encontre a Inês na Serra do Japi",
        falas = {
          { "ines", "Aqui a regra é: fique na trilha, não leve nada, não deixe nada. Nem piada.", "apontar" },
          { "andre", "E água, pode levar?" },
          { "ines", "Cinco frascos, com autorização. Anota de onde veio cada um.", "parado" },
        } },
      { tipo = "coletar", objeto = "amostra", n = 5, distancia = 85, trilha = true, texto = "Colha as amostras ao longo da trilha",
        conversa = {
          { "ines", "O primeiro ponto é nascente. Dá para beber." },
          { "andre", "E o último?" },
          { "ines", "O último eu não daria nem para o carro." },
        } },
      { tipo = "falar", com = "ines", distancia = 60, trilha = true, texto = "Mostre as amostras à Inês",
        falas = {
          { "ines", "Limpa, limpa, limpa... barro, barro.", "apontar" },
          { "andre", "Sai limpa e chega suja. O que tem no meio?" },
          { "ines", "Máquina. Pesada, e trabalhando de noite. Eu ouço e nunca acho.", "parado" },
          { "ines", "Quem esconde trator no mato sabe que não podia estar aqui.", "apontar" },
        } },
    },
  },
  {
    id = "tres_dias_na_trilha", titulo = "Perdido na Trilha", recompensa = 340,
    diario = "Achei na Serra um topógrafo que trabalhava para o Prado. Ele não estava perdido: estava fugindo com o mapa verdadeiro do projeto.",
    ligacao = { de = "Inês, guarda-parque", texto = "André, um topógrafo sumiu na mata. Três dias. Eu cubro o lado de lá, você cobre o de cá. Depois que escurece, ninguém acha ninguém." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir à Serra do Japi" },
      { tipo = "falar", com = "ines", lugar = "serra-japi", trilha = true, texto = "Encontre a Inês na trilha",
        falas = {
          { "ines", "Ele se chama Caio. Colete laranja. Não deve ser difícil de ver.", "apontar" },
          { "andre", "E se ele não quiser ser visto?" },
          { "ines", "Pergunta estranha. Boa, mas estranha.", "parado" },
        } },
      { tipo = "falar", com = "caio", distancia = 260, trilha = true, prazo = 300, embarca = true, texto = "Ache o topógrafo antes de escurecer",
        falas = {
          { "caio", "Não chega perto! Quem mandou você?", "empurrar" },
          { "andre", "A Inês. E a minha mãe, indiretamente. Trouxe bolo." },
          { "caio", "Bolo de quê?", "parado" },
          { "andre", "Fubá." },
          { "caio", "...Tá. Eu vou com você.", "acenar" },
        } },
      { tipo = "entrar_carro", texto = "Leve o Caio a pé até o carro",
        conversa = {
          { "caio", "Eu não me perdi. Eu sou topógrafo. Eu faço MAPA." },
          { "andre", "Então por que três dias no mato?" },
          { "caio", "Porque no mato ninguém me liga." },
        } },
      { tipo = "ir_ate", distancia = 700, raio = 26, texto = "Tire o Caio da Serra" },
      { tipo = "falar", com = "caio", distancia = 40, desce = true, da = "mapa", texto = "Pare e converse com o Caio",
        falas = {
          { "caio", "O Prado mostra um mapa na prefeitura. Este aqui é o outro. O verdadeiro.", "apontar" },
          { "andre", "Isso é uma estrada? Passando por cima das vinícolas?" },
          { "caio", "E pela nascente. Ele compra barato, põe asfalto e vende caro.", "parado" },
          { "andre", "Guarda essa cópia no lugar mais seguro que você conhece." },
          { "caio", "Já guardei. Com você.", "acenar" },
        } },
    },
  },
  {
    id = "barril", titulo = "Barril de Safra Velha", recompensa = 380,
    diario = "Desci da Rota da Uva ao Mercadão com um barril de cem anos no furgão. Ele vale mais que o terreno da Lu. Agora ela pode dizer não ao Prado.",
    ligacao = { de = "Lu da Uva", texto = "Achei no porão um barril do meu bisavô. Cem anos. Tem um avaliador no Mercadão, só hoje. Se balançar demais, vira vinagre. Você vem?" },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir à Rota da Uva" },
      { tipo = "falar", com = "lu", lugar = "rota-vinho", embarca = true, texto = "Encontre a Lu na Rota da Uva",
        falas = {
          { "lu", "Está no furgão, amarrado, calçado e benzido.", "apontar" },
          { "andre", "Benzido por quem?" },
          { "lu", "Pela sua mãe. Por telefone.", "comemorar" },
        } },
      { tipo = "entrar_carro", carro = "furgao", traz = true, texto = "Entre no furgão com o barril" },
      { tipo = "ir_ate", lugar = "mercadao", raio = 40, carga = 3, prazo = 780, texto = "Leve o barril ao Mercadão, macio",
        conversa = {
          { "lu", "Ouviu esse barulho?" },
          { "andre", "Foi o meu estômago." },
          { "lu", "Ainda bem. O barril não pode fazer barulho nenhum." },
          { "lu", "Se não valer nada, eu assino com o Prado. Prometi para mim mesma." },
        } },
      { tipo = "falar", com = "otavio", distancia = 45, desce = true, texto = "Ouça a avaliação",
        falas = {
          { "otavio", "Minha nossa. Eu avalio vinho há quarenta anos. Nunca vi um destes.", "comemorar" },
          { "lu", "Isso é bom? Diz que é bom.", "torcer" },
          { "otavio", "Moça, este barril vale mais que o terreno em que ele estava.", "apontar" },
          { "andre", "Então a resposta para o Prado é..." },
          { "lu", "Não. Com a letra do meu bisavô: NÃO.", "comemorar" },
        } },
    },
    ao_evento = function(ev, a) carga_fragil(ev, a, "o barril", 3) end,
  },
  {
    id = "visto_de_cima", titulo = "Visto de Cima", recompensa = 420,
    diario = "Voei sobre a Serra e o Rafa fotografou a obra escondida em quatro pontos. Ele tem pavor de altura e só me contou depois da decolagem.",
    ligacao = { de = "Inês, guarda-parque", texto = "Do chão eu não acho a obra. Do alto, ela aparece. A escola de voo empresta um avião e o Rafa leva a câmera. Você consegue pilotar?" },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao aeroporto" },
      { tipo = "falar", com = "rafa", lugar = "aeroporto", embarca = true, texto = "Encontre o Rafa na porta do aeroporto",
        falas = {
          { "rafa", "Câmera, bateria, lanche. Pronto. Vamos de quê?", "comemorar" },
          { "andre", "De avião. Está no hangar, a escola emprestou." },
          { "rafa", "De... avião. Claro. Avião. Ótimo.", "torcer" },
        } },
      { tipo = "voo", lugar = "serra-japi", n = 4, distancia = 480, raio = 75, alto = 95, texto = "Vá ao avião do hangar, decole e voe até a Serra do Japi",
        conversa = {
          { "rafa", "André. Preciso contar uma coisa. Eu tenho pavor de altura." },
          { "andre", "Você conta isso AGORA?" },
          { "rafa", "Lá embaixo eu estava com vergonha. Aqui em cima eu só tenho medo." },
          { "andre", "Fecha os olhos e aperta o botão." },
        } },
      { tipo = "falar", com = "ines", lugar = "aeroporto", desce = true, da = "envelope", texto = "Volte ao aeroporto e fale com a Inês",
        falas = {
          { "rafa", "Chão! Chão lindo! Eu nunca mais saio de você!", "pular" },
          { "ines", "Deixa eu ver as fotos... Olha aqui. Uma clareira, dois tratores e uma placa.", "apontar" },
          { "andre", "O que está escrito na placa?" },
          { "ines", "\"Área de preservação\". Eles puseram a placa e cortaram atrás dela.", "parado" },
          { "andre", "A Marta vai gostar dessa." },
        } },
    },
  },
  {
    id = "trator", titulo = "Pé no Trator", recompensa = 400,
    diario = "Doze produtores desceram de trator para protestar, e eu protegi a fila. A imprensa toda foi. Menos a Marta. Ela sumiu.",
    ligacao = { de = "Seu Ângelo", texto = "Moço, a gente vai descer de trator. Doze! Devagar, bonito e no meio da rua. A Lu disse que tem gente querendo furar a fila. Você segura?" },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro resistente" },
      { tipo = "ir_ate", lugar = "rota-vinho", raio = 700, texto = "Encontre os produtores na estrada da Rota da Uva" },
      { tipo = "falar", com = "angelo", distancia = 90, texto = "Fale com o seu Ângelo",
        falas = {
          { "angelo", "Seis já foram na frente, abrindo caminho. Você vem com os outros seis.", "apontar" },
          { "andre", "A que velocidade vocês vão?" },
          { "angelo", "Na máxima! Vinte e três por hora, na descida.", "comemorar" },
        } },
      { tipo = "entrar_carro", texto = "Entre no carro" },
      { tipo = "escoltar", distancia = 800, carro = "trator", n = 6, vel = 6.5, agressores = 3, nome = "a fila de tratores", texto = "Proteja a fila de tratores",
        conversa = {
          { "angelo", "Buzina, pessoal! Buzina que a televisão gosta!" },
          { "bia", "Seu Ângelo, trator não tem buzina." },
          { "angelo", "Então grita!" },
          { "andre", "Carro preto atrás. Segue reto, que eu fecho." },
        } },
      { tipo = "falar", com = "lu", distancia = 45, texto = "Fale com a Lu",
        falas = {
          { "lu", "Rádio, jornal, televisão, até o moço do blog! Todo mundo veio!", "comemorar" },
          { "andre", "Cadê a Marta?" },
          { "lu", "...Ela não perderia isso por nada. Ela não atende desde ontem.", "parado" },
          { "andre", "O celular dela está ligado?" },
          { "lu", "Está. E está andando.", "apontar" },
        } },
    },
  },
  {
    id = "cade_a_marta", titulo = "Cadê a Marta?", recompensa = 360,
    diario = "Segui o celular da Marta até o Argos. Ela não tinha sido levada: está infiltrada na Prado Cargas, e eu quase estraguei tudo.",
    ligacao = { de = "Rafa", texto = "Achei o sinal do celular da Marta! Está num furgão, no Centro, perto do teatro. Ela nunca andaria num carro com adesivo da Prado Cargas. Vem rápido!" },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao Centro" },
      { tipo = "falar", com = "rafa", lugar = "polytheama", embarca = true, texto = "Encontre o Rafa perto da galeria do Centro",
        falas = {
          { "rafa", "Ó o pontinho. Parado. Parado. Andando!", "apontar" },
          { "andre", "Vem comigo e não tira o olho dele." },
          { "rafa", "É no chão que a gente vai, né? Só confirmando.", "torcer" },
        } },
      { tipo = "entrar_carro", texto = "Entre no carro com o Rafa" },
      { tipo = "seguir", lugar = "argos", min = 15, max = 115, veiculo = "furgao", nome = "o furgão", prazo = 300, texto = "Siga o furgão sem ser visto",
        conversa = {
          { "rafa", "E se amarraram ela? E se tiraram o caderninho dela?" },
          { "andre", "Se tiraram o caderninho, quem está em perigo são eles." },
          { "rafa", "Verdade. Coitados." },
        } },
      { tipo = "falar", com = "marta", distancia = 45, desce = true, texto = "Corra até a Marta, no Complexo Argos",
        falas = {
          { "andre", "Marta! Você está bem? A gente veio te salvar!" },
          { "marta", "Fala BAIXO! Me salvar do quê? Eu estou TRABALHANDO!", "empurrar" },
          { "rafa", "Você está usando o crachá deles.", "apontar" },
          { "marta", "Há duas semanas eu carrego caixa para o Prado. Hoje eu ia ver o cofre. E chegam vocês dois buzinando.", "torcer" },
          { "andre", "Eu não buzinei." },
          { "marta", "Você ESTACIONOU como quem buzina. Vai embora. Eu ligo quando tiver o nome.", "apontar" },
        } },
    },
  },
  {
    id = "vindima", titulo = "Noite da Vindima", recompensa = 420,
    diario = function()
      if decisoes.vindima == 1 then return "Na festa da colheita, o Prado me ofereceu um cheque na frente de todo mundo. Eu aceitei. A Lu não assinou nada, mas o pessoal da Rota da Uva fechou a cara para mim." end
      if decisoes.vindima == 2 then return "Na festa da colheita, o Prado me ofereceu um cheque na frente de todo mundo. Eu rasguei. A Rota da Uva inteira ficou do meu lado." end
      return "Na festa da colheita, o Prado me ofereceu um cheque na frente de todo mundo para eu convencer a Lu a vender."
    end,
    ligacao = { de = "Lu da Uva", texto = "Hoje é a noite da vindima, no Parque da Uva! Todo mundo vai. Até ele, o cara de pau. Traz uva da boa, que a sua mãe já está dançando." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao Parque da Uva" },
      { tipo = "falar", com = "lu", lugar = "parque-uva", texto = "Encontre a Lu no Parque da Uva",
        falas = {
          { "lu", "Você veio! Faltam as caixas da pisa. Alguém largou tudo por aí.", "acenar" },
          { "mae", "Filho, a música está ótima! Eu já pisei em três pés!", "pular" },
          { "andre", "Em uva, mãe?" },
          { "mae", "Em gente.", "comemorar" },
        } },
      { tipo = "coletar", objeto = "caixa_uva", n = 5, distancia = 42, texto = "Junte as caixas de uva da festa" },
      { tipo = "falar", com = "prado", distancia = 50, texto = "O Prado quer falar com você, na frente de todos",
        falas = {
          { "prado", "André! O homem da noite. Vamos conversar onde todos possam ouvir.", "acenar" },
          { "prado", "Mil e quinhentos reais. Agora. Só para você dar um bom conselho à sua amiga.", "apontar" },
          { "lu", "André?", "parado" },
          { "andre", "A senhora sabe que ele está comprando o conselho, não a terra." },
          { "prado", "Cheque ou fogueira, rapaz. A fogueira está ali.", "parado" },
        } },
      { tipo = "escolha", texto = "O que você faz com o cheque do Prado?", opcoes = {
        { texto = "1 · Aceitar: R$ 1.500 agora, e a Rota da Uva cobra mais caro de você", etapas = {
          { tipo = "falar", com = "lu", distancia = 40, texto = "Explique para a Lu",
            falas = {
              { "lu", "Você pegou.", "parado" },
              { "andre", "Eu peguei o dinheiro. O conselho eu não dei." },
              { "lu", "Eu entendi. O resto do pessoal só viu a sua mão.", "torcer" },
              { "lu", "Eu não vou vender. Mas hoje você vai embora cedo, tá?", "apontar" },
            } } } },
        { texto = "2 · Rasgar: sem dinheiro, com a Rota da Uva do seu lado", etapas = {
          { tipo = "falar", com = "lu", distancia = 40, texto = "Fale com a Lu",
            falas = {
              { "lu", "Você RASGOU! Na cara dele!", "pular" },
              { "mae", "Eu criei esse menino! Fui eu!", "comemorar" },
              { "andre", "Eram mil e quinhentos reais, Lu." },
              { "lu", "Aqui você não paga mais preço de turista. Nunca mais.", "acenar" },
            } } } },
      } },
      { tipo = "esperar", segundos = 6, texto = "Mensagem da Marta: 'Achei o nome. Está no contrato da sua casa. Não conta para ninguém ainda.'" },
    },
    ao_concluir = function() if decisoes.vindima == 1 then jogo.dinheiro(1500) end end,
  },
  {
    id = "chuva_de_granizo", titulo = "Chuva Forte", recompensa = 420, chuva = 1,
    diario = "Levei lonas a quatro parreirais antes da tempestade acabar com a safra. No último, quem segurava a lona era o Nivaldo, com metade dos motoristas do Prado.",
    ligacao = { de = "Lu da Uva", texto = "André, olha para o céu! Vem tempestade com granizo e as uvas estão no pé. As lonas ficaram espalhadas na rua com o vento. Me ajuda a cobrir tudo?" },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir à Rota da Uva" },
      { tipo = "falar", com = "lu", lugar = "rota-vinho", texto = "Encontre a Lu na Rota da Uva",
        falas = {
          { "lu", "O vento levou as lonas! Quatro parreirais e nenhuma cobertura.", "apontar" },
          { "andre", "Quanto tempo a gente tem?" },
          { "lu", "Até a primeira pedra de gelo cair. Corre, que a pista está um sabão!", "empurrar" },
        } },
      { tipo = "coletar", objeto = "lona", n = 4, distancia = 55, prazo = 260, da = "lona", texto = "Junte as lonas que o vento levou" },
      { tipo = "falar", com = "angelo", distancia = 170, prazo = 300, da = "lona", texto = "1º parreiral: leve a lona ao seu Ângelo",
        falas = {
          { "angelo", "Segura essa ponta, moço! Não, a outra. A outra ponta!", "apontar" },
          { "andre", "Lona tem quatro pontas, seu Ângelo." },
          { "angelo", "Na minha idade eu só enxergo duas.", "torcer" },
        } },
      { tipo = "falar", com = "bia", distancia = 190, prazo = 260, da = "lona", texto = "2º parreiral: leve a lona à Bia",
        falas = {
          { "bia", "Prende ali! Se voar, eu voo junto!", "pular" },
          { "andre", "Pronto. Faltam dois." },
          { "bia", "Vai, vai! O seu Otávio está cobrindo uva com guarda-chuva!", "apontar" },
        } },
      { tipo = "falar", com = "otavio", distancia = 190, prazo = 260, da = "lona", texto = "3º parreiral: leve a lona ao seu Otávio",
        falas = {
          { "otavio", "Trinta e dois guarda-chuvas. Cobri três cachos.", "torcer" },
          { "andre", "Agora cobre o resto com isto." },
          { "otavio", "O último parreiral é o da Lu. Já tem gente lá, mas eu não conheço ninguém.", "apontar" },
        } },
      { tipo = "falar", com = "nivaldo", distancia = 200, prazo = 280, tira = true, juntos = { "cida", "vitor" }, texto = "4º parreiral: descubra quem está no da Lu",
        falas = {
          { "nivaldo", "Chegou a última! Estica, pessoal! No três!", "comemorar" },
          { "andre", "Nivaldo? O que vocês estão fazendo aqui?" },
          { "nivaldo", "O Prado mandou a gente buscar máquina na Serra. A gente errou o caminho. De propósito.", "parado" },
          { "cida", "Metade da firma está aqui. A outra metade está sem sinal.", "apontar" },
          { "andre", "Isso vale mais que a safra." },
        } },
    },
  },
  {
    id = "descida_da_serra", titulo = "Descida da Serra", recompensa = 440, chuva = 0.8,
    diario = "O encarregado da obra fugiu com os documentos e eu fechei o carro dele na descida, debaixo de chuva. A inauguração é em uma semana, e eu estou na lista de convidados.",
    ligacao = { de = "Inês, guarda-parque", texto = "André, a chuva parou as máquinas e a obra ficou vazia! Só sobrou o encarregado, pondo caixas no carro. Se ele descer com os papéis, acabou a prova. Vem!" },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir à Serra do Japi" },
      { tipo = "falar", com = "ines", lugar = "serra-japi", trilha = true, texto = "Encontre a Inês na Serra",
        falas = {
          { "ines", "Ele acabou de sair! Caixa no banco de trás, nem fechou a porta direito.", "apontar" },
          { "andre", "E o carro dele?" },
          { "ines", "Uma picape. A pista está molhada: freia antes da curva, não dentro dela.", "parado" },
        } },
      { tipo = "entrar_carro", texto = "Volte para o carro" },
      { tipo = "perseguir", distancia = 900, veiculo = "picape", nome = "a picape", vel = 13, prazo = 280, texto = "Feche a picape do encarregado na descida",
        conversa = {
          { "ines", "Cuidado com quati na pista!" },
          { "andre", "Tem quati na pista?" },
          { "ines", "Agora não. Mas eles sabem que você está vindo." },
        } },
      { tipo = "falar", com = "capataz", distancia = 40, da = "envelope", texto = "Fale com o encarregado",
        falas = {
          { "capataz", "Eu só cumpro ordem! Leva tudo, leva! Só não conta que eu chorei.", "torcer" },
          { "andre", "Licença, planta, nota... e um convite?" },
          { "capataz", "A inauguração é sábado. Festa de gala. O senhor está na lista.", "apontar" },
          { "andre", "Eu? Na lista do Prado?" },
          { "capataz", "É o primeiro nome. Em letra dourada.", "parado" },
        } },
      { tipo = "esperar", segundos = 6, texto = "Mensagem da Marta: 'Vai nessa festa, André. E compra um terno.'" },
    },
  },
  -- ================= CAPÍTULO 5: DONO DA CIDADE (41 a 50) =================
  {
    id = "convite", titulo = "Terno e Gravata", recompensa = 440,
    diario = "Fui à festa do Prado e conversei com cinco convidados. Quem assina os contratos é \"A. do Retiro\". Ele montou tudo no meu nome.",
    ligacao = { de = "Marta, repórter", texto = "Hoje é a festa. Metade no Polytheama, metade no Solar do Barão. Eu não posso entrar, meu crachá era falso. Descobre quem assina os contratos. E sorri, André." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao Centro" },
      { tipo = "falar", com = "zelia", lugar = "polytheama", texto = "1º convidado: comece pela porta do Polytheama",
        falas = {
          { "zelia", "André! Que elegância. Parece até que vai casar ou ser preso.", "comemorar" },
          { "andre", "Dona Zélia? A senhora foi convidada?" },
          { "zelia", "Eu nunca sou convidada. Eu simplesmente como. Fala com aquele de óculos, ele sabe de tudo.", "apontar" },
        } },
      { tipo = "falar", com = "assessor", distancia = 45, texto = "2º convidado: fale com o assessor",
        falas = {
          { "assessor", "Senhor André! O homem dos contratos! Que honra.", "acenar" },
          { "andre", "Que contratos?" },
          { "assessor", "Ha! Discreto. O chefe disse que o senhor era assim. Os papéis estão no Solar.", "apontar" },
        } },
      { tipo = "falar", com = "otavio", lugar = "solar", texto = "3º convidado: vá ao Solar do Barão",
        falas = {
          { "otavio", "Vim avaliar o vinho da festa. É suco.", "torcer" },
          { "andre", "Seu Otávio, quem cuida dos papéis aqui?" },
          { "otavio", "Aquela senhora de pasta. É do cartório. Não ri desde a troca da moeda.", "apontar" },
        } },
      { tipo = "falar", com = "amelia", distancia = 45, da = "contrato", texto = "4ª convidada: fale com a senhora do cartório",
        falas = {
          { "amelia", "Reconheço firma há trinta anos. Esta eu reconheci duzentas vezes.", "parado" },
          { "andre", "Posso ver? ...\"A. do Retiro\"." },
          { "amelia", "O senhor André do Retiro. Dono da obra, das terras e das dívidas. Conhece?", "apontar" },
          { "andre", "Todo dia no espelho. Mas essa letra não é minha." },
          { "amelia", "Eu sei. A sua tem pressa. Esta aqui tem dinheiro.", "parado" },
        } },
      { tipo = "falar", com = "prado", distancia = 45, texto = "5º convidado: o dono da festa",
        falas = {
          { "prado", "Gostou da festa? Está no seu nome. Tudo está no seu nome.", "acenar" },
          { "andre", "Você me escolheu desde a marmita." },
          { "prado", "Escolhi antes. Sua casa era do meu antigo sócio, você nunca se perguntou por que o aluguel era tão barato?", "apontar" },
          { "prado", "Amanhã sai a denúncia. Aproveite o suco.", "parado" },
        } },
    },
  },
  {
    id = "procurado", titulo = "O Homem Mais Procurado", recompensa = 480,
    diario = "A denúncia saiu com o meu nome e a cidade inteira me reconheceu. Escapei de quatro estrelas. Quem abriu o portão para eu me esconder foi o Bento, solto e arrependido.",
    ligacao = { de = "Marta, repórter", texto = "André, saiu! Seu nome, sua foto, tudo. A foto é a da carteira, sinto muito. Me encontra no Paço antes que alguém te reconheça." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao Paço Municipal" },
      { tipo = "falar", com = "marta", lugar = "paco", texto = "Encontre a Marta no Paço",
        falas = {
          { "marta", "Eu tentei entregar o contrato. Sem o original, para eles o culpado é você.", "parado" },
          { "andre", "Aquele guarda está olhando para mim." },
          { "marta", "Todos os guardas estão olhando para você. CORRE!", "empurrar" },
        } },
      { tipo = "entrar_carro", texto = "Entre num carro, rápido!" },
      { tipo = "fugir", estrelas = 4, prazo = 480, texto = "Toda a polícia da cidade! Despiste",
        conversa = {
          { "mae", "Filho, você está na televisão! Por que não penteou o cabelo?" },
          { "andre", "Mãe, eu não fiz nada!" },
          { "mae", "Eu sei. Se tivesse feito, tinha feito malfeito. Corre!" },
        } },
      { tipo = "falar", com = "bento", distancia = 160, texto = "Alguém abriu um portão. Esconda-se",
        falas = {
          { "bento", "Entra, entra! Rápido! Não me bate!", "acenar" },
          { "andre", "Bento? Você me vendeu para o Cardim!" },
          { "bento", "Vendi. Fui preso, saí e pensei bastante. Lá dentro não tem mais nada para fazer.", "torcer" },
          { "bento", "Eu sei onde estão os papéis de verdade. Mas só conto para a sua mãe.", "parado" },
          { "andre", "...Para a minha MÃE?" },
        } },
    },
  },
  {
    id = "bento_volta", titulo = "O Preço do Bento", recompensa = 380,
    diario = "O Bento só falava com a minha mãe. Foi ela quem ensinou ele a ler. Agora a gente sabe: o contrato original foi rasgado em seis e está escondido nas bancas do Mercadão.",
    ligacao = { de = "Mãe", texto = "André, que história é essa de o Bentinho querer falar comigo? Passa em casa e me leva. Eu fiz bolo. Ele sempre gostou de bolo." },
    etapas = {
      { tipo = "falar", com = "mae", lugar = "casa", embarca = true, da = "marmita", texto = "Busque a sua mãe em casa",
        falas = {
          { "andre", "Bentinho, mãe? A senhora conhece o Bento?" },
          { "mae", "Conheço desde que ele escrevia o próprio nome com três erros.", "comemorar" },
          { "andre", "Bento só tem cinco letras." },
          { "mae", "Pois é. Vamos.", "apontar" },
        } },
      { tipo = "entrar_carro", texto = "Leve a sua mãe de carro",
        conversa = {
          { "mae", "Eu dava aula de noite, na igreja do bairro. Ele sentava no fundo." },
          { "andre", "A senhora nunca me contou isso." },
          { "mae", "Você nunca perguntou de quem era a caligrafia bonita na geladeira." },
        } },
      { tipo = "falar", com = "bento", lugar = "ponte-torta", tira = true, desce = true, texto = "Encontre o Bento na Ponte Torta",
        falas = {
          { "mae", "Bentinho! Você emagreceu. Come.", "acenar" },
          { "bento", "Dona Rosa... Eu li todos os livros que a senhora deixou. Até o de receita.", "torcer" },
          { "mae", "Então agora lê para o meu filho onde está esse contrato.", "apontar" },
          { "bento", "O Prado mandou queimar. Eu rasguei em seis e escondi no Mercadão, nas bancas. Papel velho lá ninguém olha.", "parado" },
          { "andre", "Por que você não queimou?" },
          { "bento", "A professora dizia que papel escrito não se joga fora.", "acenar" },
        } },
    },
  },
  {
    id = "mercadao_lotado", titulo = "Mercadão Lotado", recompensa = 400,
    diario = "Juntei cinco pedaços do contrato no Mercadão. O sexto estava com a Nina. Ela já tinha achado e estava esperando para ver em quem confiar.",
    ligacao = { de = "Bento", texto = "André, corre! O Mercadão fecha mais cedo hoje e amanhã eles lavam tudo. São seis pedaços. Eu lembro de cinco bancas. A sexta... mudou de dono." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao Mercadão" },
      { tipo = "falar", com = "bento", lugar = "mercadao", texto = "Encontre o Bento no Mercadão",
        falas = {
          { "bento", "Banca do queijo, do peixe, da vassoura, da pimenta e do chapéu.", "apontar" },
          { "andre", "Você escondeu contrato no peixe?" },
          { "bento", "Ninguém procura duas vezes no peixe.", "parado" },
        } },
      { tipo = "coletar", objeto = "contrato", n = 5, distancia = 62, prazo = 300, texto = "Pegue os pedaços antes que as bancas fechem",
        conversa = {
          { "andre", "Este aqui está com cheiro de peixe." },
          { "bento", "Eu avisei." },
        } },
      { tipo = "falar", com = "nina", distancia = 60, da = "contrato", texto = "Falta um. A última banca é da Nina?",
        falas = {
          { "nina", "Procurando isto? Achei faz uma semana, dentro de um capacete usado.", "apontar" },
          { "andre", "Uma semana? E não me contou?" },
          { "nina", "Alguém conta para o Prado tudo o que a gente faz. Eu quis ver quem vinha buscar.", "parado" },
          { "andre", "E agora?" },
          { "nina", "Agora eu sei que não é você. Só falta saber quem é.", "acenar" },
        } },
    },
  },
  {
    id = "quem_entregou", titulo = "Quem Entregou", recompensa = 420,
    diario = function()
      if foi_o_ze() then return "Segui o carro que saiu da nossa reunião. Quem avisava o Prado era o Zé. Ele nunca me perdoou por ter entregado a folha com o nome dele." end
      return "Segui o carro que saiu da nossa reunião. Quem avisava o Prado era o Rafa. Ele deve dinheiro de aposta e o Prado comprou a dívida."
    end,
    ligacao = { de = "Marta, repórter", texto = "Reunião no Jardim Botânico, todos juntos. Vou falar um plano falso em voz alta. Depois é só ver de quem é o carro que sai com pressa." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao Jardim Botânico" },
      { tipo = "falar", com = "marta", lugar = "jardim-botanico", juntos = { "nina", "lu", "nivaldo" }, texto = "Vá à reunião no Jardim Botânico",
        falas = {
          { "marta", "Então está combinado! Amanhã, ao meio-dia, no Terminal Central, com o contrato!", "apontar" },
          { "lu", "No Terminal? Mas a gente não ia... ai! Quem pisou no meu pé?", "torcer" },
          { "marta", "(baixinho) Saiu alguém. Carro prata. Vai atrás e não deixa ver você.", "parado" },
        } },
      { tipo = "entrar_carro", texto = "Entre no carro" },
      { tipo = "seguir", lugar = "sao-vicente", min = 14, max = 118, veiculo = "sedan", nome = "o carro prata", prazo = 340, texto = "Siga o carro que saiu da reunião",
        conversa = function()
          if foi_o_ze() then return { { "andre", "Esse carro... tem o adesivo do time do bairro." }, { "marta", "Você sabe de quem é?" }, { "andre", "Sei. Eu ajudei a colar." } } end
          return { { "andre", "Ele deu seta para o lado errado. Três vezes." }, { "marta", "Quem dirige assim?" }, { "andre", "Só uma pessoa. E é meu amigo." } }
        end },
      { tipo = "falar", com = traidor, distancia = 45, texto = "Veja quem desceu do carro",
        falas = function()
          if foi_o_ze() then return {
            { "ze", "...Oi, André.", "parado" },
            { "andre", "Zé. Era você." },
            { "ze", "Minha mãe leu meu nome no jornal, na padaria, em voz alta. Você podia ter me avisado.", "apontar" },
            { "andre", "Eu devia." },
            { "ze", "Amanhã, na Ponte Torta. Aqui não. Aqui tem gente doente.", "torcer" },
          } end
          return {
            { "rafa", "Não é o que parece! É... bom, é exatamente o que parece.", "torcer" },
            { "andre", "Rafa. Você voou comigo." },
            { "rafa", "Eu devia nove mil de aposta. O Prado comprou a dívida. Ele liga e eu falo. É isso.", "parado" },
            { "andre", "A gente era amigo de graça." },
            { "rafa", "Amanhã, na Ponte Torta. Eu explico tudo. Aqui não, aqui é hospital.", "apontar" },
          }
        end },
    },
  },
  {
    id = "perdoar", titulo = "Conversa na Ponte", recompensa = 420,
    diario = function()
      local quem = foi_o_ze() and "o Zé" or "o Rafa"
      if decisoes.perdoar == 1 then return "Encarei " .. quem .. " na Ponte Torta e perdoei. Agora ele passa ao Prado só o que a gente quer. E entregou um gravador com tudo o que ouviu." end
      if decisoes.perdoar == 2 then return "Encarei " .. quem .. " na Ponte Torta e mandei embora. Antes de ir, ele deixou um gravador com tudo o que ouviu do Prado." end
      return "Marquei com " .. quem .. " na Ponte Torta. Preciso decidir o que fazer com quem me entregou."
    end,
    ligacao = function() return { de = foi_o_ze() and "Zé" or "Rafa", texto = "Estou na Ponte Torta. Vim sozinho. Se você não vier, eu entendo." } end,
    etapas = {
      { tipo = "falar", com = traidor, lugar = "ponte-torta", da = "gravador", texto = "Vá à Ponte Torta",
        falas = function()
          if foi_o_ze() then return {
            { "ze", "Quando a gente era moleque, você caiu daqui. Eu fui buscar ajuda correndo.", "apontar" },
            { "andre", "Você foi buscar pastel." },
            { "ze", "Eu fui buscar ajuda E pastel.", "torcer" },
            { "ze", "Toma. Gravei todas as conversas com o Prado. Todas. Acho que eu queria que você descobrisse.", "parado" },
          } end
          return {
            { "rafa", "Eu aposto em tudo, André. Apostei que você não vinha.", "parado" },
            { "andre", "Perdeu." },
            { "rafa", "É a primeira vez que eu gosto de perder.", "torcer" },
            { "rafa", "Toma. Gravei todas as conversas com o Prado. Acho que eu queria ser descoberto.", "apontar" },
          }
        end },
      { tipo = "escolha", texto = "O que você faz com quem te entregou?", opcoes = {
        { texto = "1 · Perdoar: ele volta para o grupo e engana o Prado por você", etapas = {
          { tipo = "falar", com = traidor, distancia = 0, aqui = true, texto = "Diga que ele fica",
            falas = function() local q = traidor() return {
              { "andre", "Você vai ligar para ele hoje. E vai contar tudo errado." },
              { q, "Errado como?", "parado" },
              { "andre", "Errado do jeito que você faz tudo. Só que de propósito." },
              { q, "Eu não mereço isso. Mas aceito!", "comemorar" },
            } end } } },
        { texto = "2 · Mandar embora: sem ele, mais carros do Prado vão atrás de você", etapas = {
          { tipo = "falar", com = traidor, distancia = 0, aqui = true, texto = "Diga que acabou",
            falas = function() local q = traidor() return {
              { "andre", "Obrigado pela gravação. Agora vai." },
              { q, "Pra sempre?", "torcer" },
              { "andre", "Por hoje. Amanhã eu não sei." },
              { q, "É justo. Cuida da sua mãe.", "acenar" },
            } end } } },
      } },
    },
  },
  {
    id = "cidade_acordada", titulo = "Cidade Acordada", recompensa = 520,
    diario = function()
      if rasgou_cheque() then return "Levamos as provas ao Paço numa carreata. Caminhão, trator, moto e até táxi. Passou de trinta veículos." end
      return "Levamos as provas ao Paço numa carreata. Os motoristas foram. O pessoal da Rota da Uva não esqueceu o cheque e ficou em casa."
    end,
    ligacao = { de = "Marta, repórter", texto = "Contrato colado, gravação copiada. Agora é entregar no Paço, na frente de todo mundo. Sozinho você não chega. Então não vai sozinho: Parque da Cidade, agora." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao Parque da Cidade" },
      { tipo = "falar", com = "marta", lugar = "parque-cidade", da = "maleta", texto = "Encontre a carreata no Parque da Cidade",
        juntos = function() local j = { "nina" } if perdoou() then j[#j + 1] = traidor() end if rasgou_cheque() then j[#j + 1] = "angelo" end return j end,
        falas = function()
          if rasgou_cheque() then return {
            { "marta", "Provas na maleta. Olha para trás, André.", "apontar" },
            { "andre", "Isso tudo veio por minha causa?" },
            { "lu", "Trinta e dois veículos! E o Ângelo trouxe buzina!", "comemorar" },
            { "nivaldo", "Os primeiros saem com você. O resto fecha a rua atrás. Ninguém passa.", "apontar" },
          } end
          return {
            { "marta", "Provas na maleta. São poucos, mas vieram.", "parado" },
            { "andre", "E a Lu?" },
            { "nivaldo", "O pessoal da uva não esqueceu aquele cheque, André. Mas motorista não esquece quem levou almoço.", "acenar" },
            { "marta", "Então vamos com quem tem.", "apontar" },
          }
        end },
      { tipo = "entrar_carro", texto = "Entre no carro com as provas" },
      { tipo = "escoltar", lugar = "paco", frota = carreata, vel = 9, nome = "a carreata", agressores = function() return perdoou() and 2 or 4 end, texto = "Leve a carreata até o Paço",
        conversa = function()
          local f = { { "nina", "A cidade está acordando! Tem gente na janela batendo panela!" } }
          if perdoou() then f[#f + 1] = { traidor(), "Contei ao Prado que era pela outra avenida. Metade dos carros dele está lá, procurando." }
          else f[#f + 1] = { "nina", "Carro preto na esquina. E outro. Ele sabe o caminho inteiro." } end
          f[#f + 1] = { "andre", "Ninguém para. Quem encostar, eu fecho." }
          return f
        end },
      { tipo = "falar", com = "delegada", lugar = "paco", tira = true, texto = "Entregue as provas no Paço",
        juntos = function() if rasgou_cheque() then return { "nivaldo", "lu", "nina", "cida" } end return { "nivaldo", "nina", "cida" } end,
        falas = {
          { "delegada", "O senhor é o homem mais procurado da cidade.", "parado" },
          { "andre", "Era. Contrato original, gravação e um mapa. Está tudo aí." },
          { "delegada", "...A letra não é a sua. E a voz é a dele.", "apontar" },
          { "marta", "Está ao vivo. Pode dizer isso de novo, mais alto?", "comemorar" },
          { "delegada", "Retirem a denúncia contra o André. E achem o Silas Prado!", "apontar" },
        } },
    },
  },
  {
    id = "pista_livre", titulo = "Pista Livre", recompensa = 500,
    diario = "Fechei o carro do Prado no caminho do aeroporto. Quem dirigia era o assessor. O Prado já estava dentro do avião.",
    ligacao = { de = "Nina", texto = "Carro preto, vidro escuro, saindo com pressa para o aeroporto! É ele, André! Se chegar ao portão, some para sempre!" },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue o carro mais rápido que achar" },
      { tipo = "perseguir", lugar = "aeroporto", veiculo = "suv", nome = "o carro do Prado", vel = function() return perdoou() and 13.5 or 15 end, prazo = 420, texto = "Feche o carro do Prado antes do aeroporto",
        conversa = function()
          if perdoou() then return { { traidor(), "Eu disse a ele que a pista estava em obras. Ele está indo devagar!" }, { "andre", "Você é o melhor mentiroso que eu conheço." }, { traidor(), "Obrigado. Eu acho." } } end
          return { { "nina", "Ele não está nem freando nas lombadas!" }, { "andre", "Nem eu." }, { "nina", "Percebi. O seu para-choque ficou na Vila Arens." } }
        end },
      { tipo = "falar", com = "assessor", distancia = 40, texto = "Tire o Prado do carro",
        falas = {
          { "andre", "Acabou, Prado! Desce!" },
          { "assessor", "Boa tarde. Ele me pediu para dirigir bem devagar e parecer importante.", "acenar" },
          { "andre", "Cadê ele?" },
          { "assessor", "Olha para cima daqui a uns cinco minutos. Posso ir? Ele também não me paga.", "apontar" },
        } },
    },
  },
  {
    id = "acima_das_nuvens", titulo = "Acima da Serra", recompensa = 600,
    diario = function() return "Decolei atrás do avião do Prado, com " .. (copiloto() == "nina" and "a Nina" or "o Rafa") .. " do lado. Ele acabou pousando no terreno da própria obra ilegal, ao lado da prova." end,
    ligacao = { de = "Inês, guarda-parque", texto = "André, tem um avião dando voltas em cima da Serra! Baixo, procurando onde descer. A escola de voo já ligou o seu motor. Não deixa ele ir embora!" },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao aeroporto" },
      { tipo = "falar", com = copiloto, lugar = "aeroporto", embarca = true, texto = "Chegue à porta do aeroporto",
        falas = function()
          if copiloto() == "nina" then return {
            { "nina", "Eu vou com você. Se cair, eu quero ver de perto.", "comemorar" },
            { "andre", "Você já voou?" },
            { "nina", "De moto, várias vezes. Sem querer.", "torcer" },
          } end
          return {
            { "rafa", "Eu vou junto. Não discute.", "apontar" },
            { "andre", "Rafa, você tem pavor de altura." },
            { "rafa", "Tenho mais medo de ele escapar. Mas se eu gritar, continua voando.", "torcer" },
          }
        end },
      { tipo = "voo", presa = true, lugar = "serra-japi", n = 5, distancia = 520, raio = 80, alto = 100, texto = "Vá ao avião do hangar, decole e alcance o Prado sobre a Serra",
        conversa = function()
          local c = copiloto()
          return {
            { "prado", "André! No rádio! Você não desiste? Eu te dou metade!" },
            { "andre", "Metade de quê? Está tudo no meu nome." },
            { c, c == "nina" and "Boa! Essa eu vou contar para os netos dos outros." or "AAAAAH! Boa resposta! AAAAAH!" },
            { "prado", "Eu estou sem combustível... Ninguém abasteceu. Ninguém recebeu para abastecer!" },
          }
        end },
      { tipo = "falar", com = "ines", lugar = "aeroporto", desce = true, juntos = { "delegada" }, texto = "Volte ao aeroporto e fale com a Inês",
        falas = {
          { "ines", "Ele pousou no terreno da obra. Do lado da placa, dos tratores e de duas viaturas.", "comemorar" },
          { "delegada", "Foi a prisão mais fácil da minha carreira. Ele mesmo trouxe a prova.", "apontar" },
          { "andre", "E a Serra?" },
          { "ines", "Embargada. As máquinas saem amanhã. Os quatis agradecem.", "acenar" },
          { "delegada", "Ele pediu para falar com o senhor antes de depor. Disse que é sobre uma chave.", "parado" },
        } },
    },
  },
  {
    id = "dono_da_cidade", titulo = "Dono da Cidade", recompensa = 800,
    diario = function()
      if decisoes.dono_da_cidade == 1 then return "Entreguei a chave aos motoristas e produtores. A Prado Cargas virou cooperativa. Continuo no Retiro, e a mesa do café da minha mãe está cheia." end
      if decisoes.dono_da_cidade == 2 then return "Fiquei com a chave. A empresa é minha e o dinheiro também. A cidade me cumprimenta de longe, e sobrou lugar na mesa do café." end
      return "O Prado quer me entregar a chave de tudo. No papel, a empresa sempre foi minha."
    end,
    ligacao = { de = "Sargento Lívia", texto = "Senhor André, o Silas Prado aceitou depor, mas só depois de falar com o senhor. Estamos no Parque da Uva. Dez minutos, nem um a mais." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para ir ao Parque da Uva" },
      { tipo = "falar", com = "prado", lugar = "parque-uva", da = "chave", juntos = { "delegada" }, texto = "Fale com o Prado pela última vez",
        falas = {
          { "prado", "Pus tudo no seu nome para você afundar. Só esqueci um detalhe: agora é seu de verdade.", "parado" },
          { "andre", "A empresa?" },
          { "prado", "Os caminhões, os galpões, os contratos. Esta é a chave. Você vai fazer igual a mim. Todo mundo faz.", "apontar" },
          { "andre", "Você elogiou o tempero da minha mãe. Foi a única coisa verdadeira que disse." },
          { "prado", "Estava mesmo muito bom.", "acenar" },
        } },
      { tipo = "escolha", texto = "O que você faz com a chave da Prado Cargas?", opcoes = {
        { texto = "1 · Entregar aos motoristas e produtores: vira cooperativa, e tudo fica mais barato para você", etapas = {
          { tipo = "falar", com = "nivaldo", distancia = 45, tira = true, juntos = { "cida", "vitor", "lu", "angelo" }, texto = "Entregue a chave ao pessoal",
            falas = {
              { "andre", "Nivaldo. Pega. É de vocês." },
              { "nivaldo", "De nós quem?", "parado" },
              { "andre", "De quem dirige, de quem planta e de quem ficou três meses sem receber." },
              { "cida", "Primeira decisão da cooperativa: salário em dia. Segunda: almoço!", "comemorar" },
              { "nivaldo", "Aprovado. Por unanimidade e por fome.", "comemorar" },
            } } } },
        { texto = "2 · Ficar com ela: R$ 10.000 agora, a empresa é sua, e a cidade se afasta", etapas = {
          { tipo = "falar", com = "assessor", distancia = 45, tira = true, texto = "Assuma a empresa",
            falas = {
              { "assessor", "Bom dia, chefe! Sua sala fica no último andar. Os motoristas estão lá embaixo, querendo falar.", "acenar" },
              { "andre", "Falar do quê?" },
              { "assessor", "De salário. Quer que eu diga que o senhor saiu?", "parado" },
              { "andre", "...Amanhã eu falo com eles." },
              { "assessor", "O senhor Prado dizia igualzinho.", "apontar" },
            } } } },
      } },
      { tipo = "falar", com = "mae", lugar = "casa", mesa = true, texto = "Vá para casa: a sua mãe pôs a mesa do café",
        juntos = function()
          if decisoes.dono_da_cidade == 2 then return {} end
          local j = { "marta", "nina", "nivaldo" }
          if rasgou_cheque() then j[#j + 1] = "lu" end
          if decisoes.segunda_lista ~= 1 or perdoou() then j[#j + 1] = "ze" end
          if copiloto() == "rafa" then j[#j + 1] = "rafa" end
          return j
        end,
        falas = function()
          if decisoes.dono_da_cidade == 2 then return {
            { "mae", "Pus seis lugares, filho. O café já esfriou duas vezes.", "parado" },
            { "andre", "Cadê todo mundo?" },
            { "mae", "Mandaram um abraço. De longe. Falaram que você deve estar muito ocupado.", "torcer" },
            { "andre", "Eu comprei uma casa maior para a senhora, mãe." },
            { "mae", "Eu gosto desta. Senta. Sobrou bastante pão.", "apontar" },
          } end
          return {
            { "mae", "Até que enfim! O pão está quente, o café está forte e o bolo é de fubá.", "comemorar" },
            { "marta", "A manchete de amanhã: \"A cidade é de todo mundo\". Pode ser?", "apontar" },
            { "nina", "Põe aí que eu ganhei a corrida." },
            { "andre", "Que corrida?" },
            { "mae", "Senta, André. Você passou a história inteira correndo.", "acenar" },
            { "andre", "Mãe... tem lugar?" },
            { "mae", "Nesta mesa? Sempre.", "comemorar" },
          }
        end },
    },
    ao_concluir = function() if decisoes.dono_da_cidade == 2 then jogo.dinheiro(10000) end end,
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
