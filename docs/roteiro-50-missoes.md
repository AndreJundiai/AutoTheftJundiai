# Roteiro das 50 missões

**Situação: aprovado e completo.** As 50 missões estão no jogo.

Mudanças ao programar as missões 39 a 50:

- **39 e 40:** a chuva é da missão: o tempo fecha quando ela começa e volta ao normal no fim. As lonas primeiro são juntadas na rua, onde o vento as espalhou. O jogo não tem pedra de granizo, só chuva forte.
- **40, Descida da Serra:** a perseguição é nas ruas ao pé da Serra, perto do ponto do mapa, e não chega à Anhanguera.
- **41, Terno e Gravata:** os cinco convidados estão na porta do Polytheama (2) e do Solar (3). Conversar com eles libera o terno grafite, a calça social de festa e o cabelo preto de gala.
- **43, O Preço do Bento:** da casa à Ponte Torta há a opção de ir de carro; o encontro é a pé.
- **44, Mercadão Lotado:** os pedaços ficam na calçada em volta do Mercadão, porque o interior dele não tem bancas para mexer.
- **47, Cidade Acordada:** a fila que anda com o André tem de 4 a 10 veículos, conforme as decisões. Os "mais de trinta" ficam na fala: esse número na rua pesaria no celular. Perdoar na 46 reduz de 4 para 2 os carros que atacam.
- **49, Acima da Serra:** o avião pousa num terreno plano e vazio perto do ponto da Serra. As viaturas, os tratores e a placa são só citados na fala da Inês; não aparecem em volta do avião.
- **50, Dono da Cidade:** cooperativa deixa os negócios 40% mais baratos; ficar com a empresa dá R$ 10.000 e os deixa 25% mais caros. Os dois se somam ao efeito da 38. Com a empresa, ninguém acompanha o André no modo livre. O Zé também não, se foi mandado embora na 46.
- **"Libera":** as corridas na serra (40) já funcionam: celular, Trabalhos (`cpp/data/trabalhos.json`).

Mudanças ao programar as missões 26 a 38:

- **30, Racha da Anhanguera:** a corrida vai do Terminal Vila Arens ao Centro de Cultura, ao Paço e ao Míni Shopping, na beira da Anhanguera. O rival, Vítor, para de propósito no último trecho.
- **33, Perdido na Trilha:** "antes de escurecer" é um prazo de 5 minutos. O relógio do jogo não muda.
- **35, Visto de Cima:** a escola de voo empresta o avião. Concluída a missão, ele fica liberado para sempre.
- **36, Pé no Trator:** a fila na rua tem 6 tratores; os outros 6 dos 12 já foram na frente, como diz o seu Ângelo.
- **37, Cadê a Marta?:** o começo é no Polytheama, porque os dados do mapa não têm a posição da Galeria Fernanda Milani (igual à 20).
- **38, Noite da Vindima:** aceitar o cheque dá R$ 1.500 e aumenta em 25% o preço da vinícola e do sítio; rasgar dá 20% de desconto. O efeito na 47 entra com ela.
- **"Libera":** garagem extra, contrato de frete e sítio são negócios comprados no celular (preços em `cpp/data/economia.json`). Com a garagem, o celular traz o carro. Guincho (26) e trilhas (33) já funcionam no aplicativo Trabalhos do celular.

Mudanças ao programar as missões 14 a 25:

- **19, Cinco Curvas:** o trajeto ficou no Centro (Ponte Torta, Catedral, Polytheama, Argos, Mercadão e volta). Com o Paço e o Parque da Uva a corrida passava de 7 km.
- **20, O Nome no Topo:** a segunda parada é o Solar do Barão. Os dados do mapa não têm a posição da Galeria Fernanda Milani.
- **21 e 22:** André dirige um furgão. O jogo ainda não tem caminhão para o jogador dirigir (etapa dos veículos).
- **"Libera":** oficina, roupas, casas e negócios já funcionam (etapa 3; preços em `cpp/data/economia.json` e `visual.json`). Os trabalhos entram na etapa 5.

História original. Todos os personagens são adultos e fictícios. O jogador não usa armas de fogo. Nenhuma missão acontece dentro da igreja nem fere animais.

## Personagens

| Quem | Papel |
|---|---|
| **André** | O jogador. Mora no Retiro e só queria trabalhar em paz. |
| **Dona Rosa** | A mãe. Vira cozinheira de meia cidade e sabe mais do que conta. |
| **Zé** | Amigo de infância. Fica por perto ou se afasta, conforme a missão 13. |
| **Marta** | Repórter. Quer a verdade mesmo quando ela incomoda. |
| **Rafa** | Primo do Zé, piloto e apostador. |
| **Lu da Uva** | Produtora do Caxambu. Pensa três passos à frente. |
| **Seu Dito** | Ex-motorista medroso que vira mecânico. |
| **Silas Prado** (rival, novo) | Dono da Prado Cargas. Educado, generoso em público, e era quem mandava no Cardim. |
| Nina, Nivaldo e Inês (novos) | Piloto de moto · motorista de caminhão · guarda-parque da Serra. |

## Capítulo 1: Volta pra casa

André faz bicos pelo Retiro, cai na rede do Cardim e percebe para quem está trabalhando.

Já no jogo: **1** Compras no Empório da Resenha (compra) · **2** O Recado na Esquina (encontro a pé) · **3** Entrega Sob Pressão (entrega) · **4** Uva na Rua (coleta) · **5** Fecha Ele! (perseguição) · **6** Corrida na Avenida (corrida) · **7** Corrida Honesta (transporte frágil) · **8** Fuga da Blitz (fuga) · **9** O Carro do Chefe (transporte frágil) · **10** Na Cola (seguir).

## Capítulo 2: Correria

Cardim cai, mas a folha arrancada mostra que havia alguém acima dele. André precisa ganhar a vida e descobre o nome: Silas Prado, dono da Prado Cargas.

Já no jogo: **11** Véspera de Festa (coleta) · **12** Acerto de Contas (perseguição) · **13** A Segunda Lista (investigação).

| Nº | Missão | Tipo | Onde | O que acontece | Surpresa | Libera |
|---|---|---|---|---|---|---|
| 14 | **Só Pega no Tranco** | transporte frágil | Mercadão (Mercado Municipal), Estação Jundiaí | Seu Dito quer reabrir a oficina do irmão. André leva até lá um carro velho que não aguenta três batidas. | O porta-malas abre no caminho: está cheio de recibos da Prado Cargas. | oficina |
| 15 | **Marmita Quente** | entrega | Terminal Vila Arens, Hospital da Colina, Paço Municipal | Dona Rosa abre uma cozinha em casa. Três marmitas, três endereços, e a comida esfria. | O último cliente é Silas Prado em pessoa. Ele elogia o tempero e já sabe o nome do André. | trabalho de entregador |
| 16 | **Saída do Estádio** | resgate | Estádio Jayme Cintra | A moto do Rafa sumiu na saída do jogo e uma turma quer cobrar uma aposta. André busca o Rafa e some dali. | O Rafa ganhou a aposta. Quem perdeu é que não quis pagar. | — |
| 17 | **A Moto do Rafa** | perseguição | Complexo Argos | Alguém está desfilando com a moto do Rafa. Encostar e fazer parar, sem estragar a moto. | Quem está em cima dela é a Nina, a melhor piloto da cidade, que comprou a moto sem saber. | moto e Nina como aliada |
| 18 | **Noite no Teatro** | seguir | Teatro Polytheama | Na saída de uma estreia, um assessor do Prado carrega uma pasta. Seguir de longe até o encontro. | Ele entrega a pasta a um fiscal de cargas, que acena para o André como se o conhecesse. | loja de roupas |
| 19 | **Cinco Curvas** | corrida | Ponte Torta, Catedral Nossa Senhora do Desterro, Mercadão (Mercado Municipal), Paço Municipal, Parque da Uva (Parque Comendador Antônio Carbonari) | Nina chama para um racha contra o relógio. Quem vencer escolhe o próximo trabalho. | O carro dos rivais tem adesivo da Prado Cargas: ele patrocina a corrida. | corridas de rua |
| 20 | **O Nome no Topo** | investigação | Pinacoteca Diógenes Duarte Paes, Galeria Fernanda Perracini Milani | Juntar os recibos do porta-malas com a folha arrancada, escondida em duas exposições. | O dinheiro do Cardim vinha do Prado. E uma assinatura é do antigo dono da casa onde o André mora. | casa no Centro à venda |

## Capítulo 3: Estrada

Prado manda na carga que passa por Jundiaí. André entra no transporte, faz concorrência e vira alvo.

| Nº | Missão | Tipo | Onde | O que acontece | Surpresa | Libera |
|---|---|---|---|---|---|---|
| 21 | **Primeiro Frete** | entrega | Estação Jundiaí, Rodovia Anhanguera | Com um caminhão emprestado, André faz o primeiro frete limpo pela Anhanguera. | No meio do caminho o cliente liga e cancela. Prado ofereceu metade do preço. | — |
| 22 | **O Pedágio do Prado** | fuga | Rodovia Anhanguera | Dois carros da Prado Cargas tentam tirar o caminhão da estrada. Despistar os dois até o fim do trajeto. | Um dos motoristas pede desculpa pelo rádio: está com o salário atrasado há três meses. | — |
| 23 | **Comboio** | escolta | Rodovia Anhanguera, Rota da Uva e do Vinho (Caxambu) | A Lu manda a safra em dois caminhões. André vai na frente e bloqueia quem tentar encostar. | O segundo caminhão estava vazio de propósito. Foi ideia da Lu. | vinícola como negócio |
| 24 | **O Vagão Esquecido** | investigação | Complexo Fepasa (Espaço Expressa) | Nos galpões da Fepasa, achar quatro notas fiscais escondidas antes que o vigia feche o portão. | As notas mostram carga que nunca existiu. Prado recebe duas vezes pelo mesmo frete. | — |
| 25 | **Motorista Sem Salário** | resgate | Terminal Central, Rodovia Anhanguera | O motorista do rádio foi largado na rodovia por falar demais. Buscar e levar em segurança. | É o Nivaldo, primo do Zé. Se o Zé se afastou na missão 13, é aqui que ele volta a falar com o André. | — |
| 26 | **Cuidado, Vidro!** | transporte frágil | JundiAQUI Shopping, Centro de Cultura e Esporte | Levar vitrais para a reforma do centro de cultura. Três batidas e acabou. | Um dos vitrais tem no meio o logotipo da Prado Cargas. Alguém batiza até a reforma. | trabalho de guincho |
| 27 | **A Sombra** | seguir | Míni Shopping, Paço Municipal | O fiscal do teatro saiu com uma mala. Descobrir onde ela para. | A mala estava vazia. Era isca, e agora sabem qual é o carro do André. | — |
| 28 | **Carro Marcado** | fuga | ruas em volta do jogador | Todas as viaturas procuram o carro dele por causa de uma denúncia falsa. Trocar de carro sem ser visto e sumir. | Quem ligou para a polícia usou o telefone da cozinha da Dona Rosa. | garagem extra |
| 29 | **Dia de Greve** | entrega | Terminal Vila Arens, Terminal Central, Estação Jundiaí | Os motoristas pararam. André leva água e comida aos três pontos antes do fim da tarde. | Prado aparece, compra lanche para todo mundo e quase vira a greve a favor dele. | — |
| 30 | **Racha da Anhanguera** | corrida | Rodovia Anhanguera | Uma corrida decide quem fica com a rota de carga. Do outro lado, o melhor piloto do Prado. | O piloto do Prado freia na última curva. Ele também não recebe há meses. | contrato fixo de frete |

## Capítulo 4: Serra e vinho

Prado quer as terras das vinícolas para fazer galpões. Lu, os produtores e a Serra entram na briga.

| Nº | Missão | Tipo | Onde | O que acontece | Surpresa | Libera |
|---|---|---|---|---|---|---|
| 31 | **Terra à Venda** | investigação | Rota da Uva e do Vinho (Caxambu) | Visitar três vinícolas e descobrir por que todas receberam a mesma proposta no mesmo dia. | A Lu também recebeu. E ainda não contou que pensou em aceitar. | — |
| 32 | **Água da Serra** | coleta | Serra do Japi | A água das parreiras chegou turva. Colher amostras em cinco pontos da trilha. | As amostras estão limpas em cima e sujas embaixo: tem máquina trabalhando escondida. | — |
| 33 | **Perdido na Trilha** | resgate | Serra do Japi | Um topógrafo contratado pelo Prado se perdeu na mata. Achar antes de escurecer e trazer a pé até o carro. | Ele não estava perdido: estava fugindo com o mapa verdadeiro do projeto. | trilhas da Serra |
| 34 | **Barril de Safra Velha** | transporte frágil | Rota da Uva e do Vinho (Caxambu), Mercadão (Mercado Municipal) | Um barril de cem anos precisa descer a serra sem bater para ser avaliado. | O barril vale mais que o terreno. A vinícola da Lu pode dizer não ao Prado. | — |
| 35 | **Visto de Cima** | voo | Aeroporto de Jundiaí, Serra do Japi | Sobrevoar a Serra e passar por quatro pontos para fotografar a obra escondida. | O Rafa tem pavor de altura e só conta depois da decolagem. | avião para passeio |
| 36 | **Pé no Trator** | escolta | Rota da Uva e do Vinho (Caxambu) | Doze produtores descem de trator para protestar. Proteger a fila de quem quer furar. | A imprensa toda está lá, menos a Marta. Ela sumiu. | — |
| 37 | **Cadê a Marta?** | seguir | Galeria Fernanda Perracini Milani, Complexo Argos | O celular dela aparece dentro de um carro em movimento. Seguir sem ser visto. | Ela não foi levada: está infiltrada e fica furiosa com o André por quase estragar tudo. | — |
| 38 | **Noite da Vindima** | escolha | Parque da Uva (Parque Comendador Antônio Carbonari) | Prado oferece dinheiro na frente de todos para o André convencer a Lu. Aceitar o cheque ou rasgar. | A escolha muda quem ajuda na missão 47 e o preço de tudo na Rota da Uva. | sítio à venda |
| 39 | **Chuva Forte** | entrega | Rota da Uva e do Vinho (Caxambu) | Uma tempestade vai acabar com a safra. Levar as lonas a quatro parreirais antes dela. | No último parreiral, quem está segurando a lona é o Nivaldo, com metade dos motoristas do Prado. | — |
| 40 | **Descida da Serra** | perseguição | Serra do Japi, Rodovia Anhanguera | O encarregado da obra foge com os documentos. Fechar o carro dele na descida, com pista molhada. | Os documentos têm data: a inauguração é em uma semana, com o André como convidado. | corridas na serra |

## Capítulo 5: Dono da cidade

Prado perde terreno, alguém de dentro entrega o André e tudo termina no aeroporto.

| Nº | Missão | Tipo | Onde | O que acontece | Surpresa | Libera |
|---|---|---|---|---|---|---|
| 41 | **Terno e Gravata** | investigação | Teatro Polytheama, Museu Solar do Barão | Ir à festa do Prado, conversar com cinco convidados e descobrir quem assina os contratos. | Quem assina é "A. do Retiro". Prado montou tudo em nome do André. | barbearia e terno |
| 42 | **O Homem Mais Procurado** | fuga | Paço Municipal | A denúncia sai com o nome do André e a cidade inteira o reconhece. Escapar de quatro estrelas. | Quem abre o portão para ele se esconder é o Bento, solto e arrependido. | — |
| 43 | **O Preço do Bento** | encontro a pé | casa do André, Ponte Torta | Bento sabe onde estão os originais, mas só fala com a Dona Rosa. | Os dois se conhecem de antes. Foi ela quem ensinou o Bento a ler. | — |
| 44 | **Mercadão Lotado** | coleta | Mercadão (Mercado Municipal) | Seis pedaços de um contrato estão em bancas diferentes. Pegar todos antes que fechem. | Uma das bancas é da Nina. Ela já tinha o pedaço e estava esperando para ver em quem confiar. | — |
| 45 | **Quem Entregou** | seguir | Jardim Botânico de Jundiaí, Hospital da Colina | Alguém do grupo avisa o Prado antes de cada passo. Seguir o carro que sai da reunião. | Se a folha do Zé foi rasgada, é o Rafa, endividado com apostas. Se foi entregue, é o Zé, magoado. | — |
| 46 | **Conversa na Ponte** | escolha | Ponte Torta | Encarar o traidor e decidir: perdoar e usar a confiança que o Prado tem nele, ou mandar embora. | O traidor já tinha gravado tudo. Queria ser descoberto. | — |
| 47 | **Cidade Acordada** | escolta | Parque da Cidade, Paço Municipal | Levar as provas ao Paço numa carreata, com quem o André ajudou no caminho. | O tamanho da carreata depende das escolhas: com a Lu e o Nivaldo, passa de trinta veículos. | — |
| 48 | **Pista Livre** | perseguição | Rodovia Anhanguera, Aeroporto de Jundiaí | Prado corre para o aeroporto. Fechar o carro dele antes do portão. | O carro é dirigido por outro. Prado já está dentro do avião. | — |
| 49 | **Acima da Serra** | voo | Aeroporto de Jundiaí, Serra do Japi | Decolar atrás do avião do Prado e segui-lo por cima da Serra até ele ser obrigado a pousar. | Ele pousa numa pista de terra dentro da própria obra ilegal, ao lado da prova. | — |
| 50 | **Dono da Cidade** | escolha | casa do André, Parque da Uva (Parque Comendador Antônio Carbonari) | Prado oferece a chave de tudo: ficar com a empresa ou entregá-la aos motoristas e produtores. | Dois finais. A mesa de café da Dona Rosa mostra quem ficou do lado do André. | modo livre com o final escolhido |

## Os dois finais

- **A cidade é de todo mundo:** a Prado Cargas vira cooperativa de motoristas e produtores. André continua no Retiro, e a mesa do café fica cheia.
- **A chave é sua:** André assume a empresa e fica rico. A cidade o cumprimenta de longe, e a mesa tem lugares vazios.

As escolhas das missões 10, 13, 38 e 46 mudam quem aparece, algumas falas e a dificuldade das missões 47 a 50.

## O que o jogo precisa aprender

| Peça nova | Para as missões |
|---|---|
| Etapa de **escolta** (proteger um veículo) | 23, 36, 47 |
| Etapa de **voo** com pontos no céu | 35, 49 |
| Corrida contra **adversários**, não só o relógio | 19, 30 |
| Perseguir na **moto** e veículo novo **trator** | 17, 36 |
| Modelos 3D de Prado, Nina, Nivaldo e Inês | 15 em diante |
| Objetos de mão: marmita, garrafa, lona, papel | 15, 29, 32, 39, 44 |

- O que cada missão **libera** (oficina, roupas, casas e negócios) funciona desde a etapa 3; os trabalhos, só na etapa 5.
- Quem já terminou as 13 missões continua da 14, sem perder nada do jogo salvo.
- O `id` de cada missão está reservado em ordem, porque o jogo salvo depende dele: `oficina_do_dito`, `marmita_quente`, `carona_do_estadio`, `moto_do_rafa`, `noite_no_polytheama`, `cinco_curvas`, `folha_do_prado`, `primeiro_frete`, `pedagio_do_prado`, `comboio`, `vagao_esquecido`, `motorista_sem_salario`, `vidro`, `sombra`, `carro_marcado`, `greve`, `racha_da_anhanguera`, `terra_a_venda`, `agua_da_serra`, `tres_dias_na_trilha`, `barril`, `visto_de_cima`, `trator`, `cade_a_marta`, `vindima`, `chuva_de_granizo`, `descida_da_serra`, `convite`, `procurado`, `bento_volta`, `mercadao_lotado`, `quem_entregou`, `perdoar`, `cidade_acordada`, `pista_livre`, `acima_das_nuvens`, `dono_da_cidade`.
