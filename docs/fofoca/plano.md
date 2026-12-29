# Fofoca: diagnóstico e plano (Fase 0, 2026-12-24)

Nada foi programado nesta fase. Trecho medido dos mapas: 3,6 × 3,0 km (−46,905 a −46,870; −23,202 a −23,175), com o Centro, o Empório da Resenha e a Ponte Torta.

## 1. O que o jogo (C++) já tem e o que falta

| Pedido | Já existe | Falta |
|---|---|---|
| Boato | falas soltas e balões (`VidaRua`), diálogo com câmera (`Dialogo`, `Elenco`), jogo salvo com decisões | tudo: moradores fixos, memória, boato, caderno, acusação |
| Lugares | 22 no Guia, 108 prédios com porta perto do Empório da Resenha (medição de 12/12), 12 parques | só o térreo de 8 tipos; o Centro e os pontos famosos não abrem; sem oficina, hospital, delegacia, garagem nem casa |
| Gente que entra | o pedestre entra na loja, some lá dentro e sai | os clientes de dentro são outros, criados pela hora; ninguém é acompanhado da rua ao balcão |
| Pedestres | calçada, semáforo, fuga do carro, até 36 | pulo para o lado |
| Atropelamento | cai e levanta em baixa velocidade, fica no chão em alta; curiosos param; polícia | tropeço, arremesso com física, ambulância, testemunha |
| Fala | texto em balão | voz (o som do jogo é todo gerado em código) |
| Serra | relevo real, mas o jogo desenha até 2 km e a névoa fecha antes | o pico fica a 11,7 km do Empório da Resenha: hoje a serra não aparece; sem mata própria, trilha ou bicho |

**Errado hoje:**
- Ponte Torta: o ponto vem de um cadastro de lugares que erra 200 m. O certo é −23,19519, −46,88092 (OpenStreetMap). O texto do Guia diz "de pedra sobre o rio Jundiaí"; é de tijolo, sobre o rio Guapeva.
- Quase nenhum prédio tem altura real (11 de 21.440): a altura é estimada.
- Os letreiros usam nomes de lojas reais, contra a regra "sem marcas".
- Carro inclinado de lado em rua de encosta; piloto não cai da moto; nada testado em celular real.

**Linha de base:** 12,7 quadros/s no celular emulado, sem placa de vídeo (cpp-v50).

## 2. Mapas

![O mesmo quadrado de 800 m](mapas-comparados.png)

| | Hoje: Overture (nov/2026) | OpenStreetMap puro | GeoJundiaí (prefeitura) |
|---|---|---|---|
| Prédios | 21.440 (89% Google Open Buildings, 7% Microsoft, 5% OSM) | 957 | 51.944 pedaços; 40.241 com 15 m² ou mais |
| Com altura | 11 (mais 254 com andares) | 7 (251 com altura ou andares) | nenhum |
| Ruas | 273 km, 2.141 trechos com nome (quase tudo OSM) | 282 km | só código, sem nome |
| Data | nov/2026; prédios do OSM: metade antes de mar/2024 | hoje | não informada |
| Tamanho do trecho | 3,6 MB | 6 MB | 21 MB (texto) |
| Licença | ODbL | ODbL | **não declarada** |
| Crédito | © OpenStreetMap, Overture, Google Open Buildings, Microsoft | © OpenStreetMap | perguntar |

- Dos prédios da prefeitura com 40 m² ou mais, 16% faltam no mapa atual; dos do mapa atual, 8% não estão no da prefeitura.
- "Ruas corretas" não foi conferido em campo: as duas primeiras fontes são praticamente a mesma malha.
- A versão de dezembro da Overture tem 1 prédio a menos: não vale trocar por ela.

| Relevo | Hoje (AWS Terrarium) | Copernicus GLO-30 |
|---|---|---|
| Pico da serra (oficial: 1.290,6 m) | 1.318 m | 1.303 m |
| Diferença entre os dois | | −3,6 m em média; 90% entre −12 e +4 m |
| Copa das árvores | não verificado | incluída |
| Licença | aberta, crédito às fontes | gratuita, crédito DLR/Airbus/Copernicus |

**Conclusão:** manter o mapa atual. O da prefeitura é o mais completo, mas só entra com autorização por escrito, e aí combinado: contorno da prefeitura, altura e tipo do atual. Copernicus só na serra (Fase 3), com a copa descontada e o pico ajustado a 1.290,6 m. O mapa atual já fica guardado pela versão fixa `2026-11-18.0`; antes de trocar, salvar uma cópia dos arquivos.

## 3. Ineditismo

Não encontrei outro igual, mas há um bem parecido: **Gossip: a village whodunit** (projeto de estudante no GitHub). Boatos distorcidos ao serem recontados quando os moradores se encontram, um culpado que mente e incrimina outro, quadro para comparar versões. Lido só por resumo de busca, não jogado.
Diferente do nosso, pelo que o resumo mostra: lá se procura um ladrão, não o autor da mentira; não aparece distorção fixa por pessoa, boato-isca nem cidade aberta.

Três mudanças para nos afastar dele:
1. **A distorção é uma assinatura.** Cada morador tem uma regra fixa e reversível. O jogador desfaz a conta de trás para a frente, em vez de só achar contradição.
2. **A corrida contra a fofoca.** O boato viaja no corpo das pessoas, a pé e de ônibus. Dá para vê-lo no mapa de quem o jogador já conhece e chegar antes dele de carro ou moto.
3. **Contra-boato.** O jogador planta uma frase calculada para, depois das distorções, chegar certa ao ouvinte. É o que inocenta alguém no final.

## 4. Como a lógica fecha

- Boato = quem, o quê, quanto, onde. Cada morador aplica uma regra fixa a um desses campos.
- Trocar lugar, culpar o vizinho e dobrar número têm volta. Esconder nome não tem: conta como "falta informação".
- O jogo guarda cada encontro (quem contou, para quem, hora, lugar). O caderno só mostra o que o jogador ouviu.
- Um resolvedor recebe só o que é possível ouvir e testa todos os suspeitos. Se sobrar mais de um, o caso é refeito antes de começar. O teste de 100 partidas usa esse resolvedor.
- Morador do caso não some: atropelado, vai ao hospital, continua podendo ser ouvido lá e volta.

## 5. Fases

| Fase | Entrega | Pronto quando |
|---|---|---|
| 1 | Bairro do Empório da Resenha: lanchonete, mercado e posto com nomes fictícios; moradores com rotina, seguidos da rua ao balcão; atropelamento em 3 níveis, ambulância e testemunha; voz e legenda; Ponte Torta corrigida | 10 min de entra e sai sem travar; 3 velocidades testadas; quadros/s antes e depois |
| 2 | Caso de 10 a 15 min: 6 moradores, caderno, isca, acusação, 2 finais | 100 partidas com solução única; 2 finais jogados com imagens |
| 3 | Serra: silhueta real no horizonte, área protegida com guarda, mata por altitude, trilha, neblina | fotos lado a lado; quadros/s |
| 4 | Mapa da prefeitura, se autorizado; Centro, Polytheama, terminal, Jardim Botânico e o resto dos lugares | os mesmos testes |

**Risco principal:** celular fraco. Os moradores do caso existem como dados na cidade inteira; corpo e animação só perto do jogador.

**Voz:** gerar antes e salvar no jogo, com o Kokoro (licença Apache 2.0 segundo sites de terceiros; confirmar na página oficial). Tem 3 vozes brasileiras; a variedade vem de tom e ritmo. Estimativa: 400 frases ≈ 4 MB. As vozes brasileiras do Piper ficam de fora: há dúvida sobre uso comercial do modelo de origem. A voz do aparelho muda de celular para celular e fica como reserva.

**Serra:** vegetação em três tipos (mata semidecídua, mata de altitude e lajedos), confirmada em fonte da Fundação Serra do Japi. Quati, bugio, sauá e serelepe aparecem em listas locais. O limite de 1.100 m não foi confirmado.

## 6. Fontes

- [Gossip: a village whodunit](https://github.com/5mooregs/GM-LC-CS-with-AI-Final-Project), [Hearsay](https://dev.to/yash_gurav_31d3dc3cc193d1/i-gave-npcs-a-graph-database-now-the-whole-village-knows-i-stole-an-apple-18p0), [deduction_game](https://github.com/kultcher/deduction_game/pull/613), [Dwarf Fortress](https://dwarffortresswiki.org/index.php/DF2014:Rumor), [Shadows of Doubt](https://store.steampowered.com/app/986130/Shadows_of_Doubt/), [Shadow of Mordor](https://www.engadget.com/gaming/shadow-of-mordors-innovative-nemesis-system-is-locked-behind-a-patent-until-2036-195437208.html), [RDR2](https://www.gamespot.com/articles/red-dead-redemption-2s-world-is-full-of-snitches/1100-6462203/), [GTA VI](https://gamingroute.com/gta-6-features-list/), [171](https://canaltech.com.br/games/171-o-gta-brasileiro-e-lancado-para-pc-em-acesso-antecipado-229847/)
- [Camadas do GeoJundiaí](https://jundiai.sp.gov.br/planejamento-e-meio-ambiente/geoinformacao/), [altitude oficial](https://jundiai.sp.gov.br/planejamento-e-meio-ambiente/geoinformacao/informacoes-geograficas/), [biodiversidade da serra](https://serradojapi.jundiai.sp.gov.br/atributos/bio/), [Ponte Torta](https://jundiai.sp.gov.br/noticias/2014/10/23/prefeitura-inicia-projeto-de-recuperacao-da-ponte-torta)
- [Google Open Buildings](https://sites.research.google/open-buildings/), [créditos da Overture](https://docs.overturemaps.org/attribution), [licença do Copernicus](https://documentation.dataspace.copernicus.eu/APIs/SentinelHub/Data/DEM/resources/license/License-COPDEM-30.pdf), [licenças das vozes Piper](https://loudness.ai/research/piper-tts-voices-ranked/), [Kokoro](https://bestllmfor.com/guide/kokoro-tts-voix-locale/)

## 6. Como ficou (Fases 1 e 2)

**Jogar um caso**
1. Siga o cartão "FOFOCA" no canto. No primeiro caso ele ensina um passo de cada vez.
2. Chegue perto de um morador e aperte **E**. Pergunte do boato e da notícia do rádio. A notícia é verdadeira: o que a pessoa mudar nela é a sua mania.
3. No caderno (**N**, ou o botão **NOTAS**), marque a mania de cada um. O caderno desfaz a conta e compara com quem a pessoa aponta: verde bate, vermelho não bate.
4. Na dúvida, conte um segredo falso diferente para cada suspeito e veja qual volta.
5. Acuse. Errar custa 35% da confiança da cidade; em zero, a mentira vence.
6. Acertando, falta limpar o nome: monte a frase que, depois de duas manias, chega certa à banca.

**Como funciona por dentro**
- `game/Fofoca`: só regras, sem desenho. Uma transmissão que deixaria o caso sem solução única é segurada até o próximo encontro.
- `game/Moradores`: a rotina dos seis. Eles existem o tempo todo como dados e só ganham corpo a menos de 78 m do jogador. O boato só passa quando dois ficam 4 s no mesmo lugar.
- `ui/Caderno`: as telas. Só mostra o que o jogador ouviu.
- `data/fofoca/caso.json`: nomes, manias, boatos, falas e valores de ajuste. `tools/voz/gerar.py` grava as falas novas.
- O número de casos jogados fica em `atj-fofoca.txt`. O jogo salvo das missões não mudou.

**Atropelar alguém perto de um morador** também vira boato: ele conta o que viu, trocado pela mania dele.

## 7. Como ficou (Fase 3: Serra do Japi)

- **Relevo:** o mesmo do mapa (Terrarium, elevation-tiles-prod), em dois níveis: o fino em volta do jogador e um de 26 × 26 km, com um ponto a cada ~180 m, para o horizonte (`world/Serra`). Nenhum morro foi inventado.
- **Altitude:** o dado mede a copa das árvores; o pico saía com 1.318 m. `Terrain::semCopa` desconta de zero (850 m) até 27 m (topo) e o ponto mais alto do relevo fino fica em 1.290,6 m, o número da prefeitura. É um ajuste pelo pico, não uma medida da mata: no meio da encosta o erro continua desconhecido. Na malha do horizonte, mais grossa, o pico aparece com 1.275 m.
- **Mata:** polígonos de floresta do Overture (dados do OpenStreetMap e do ESA WorldCover), só acima de 820 m. Mata alta embaixo; acima de ~1.100 m, árvores baixas e tortas e lajedos. O limite de 1.100 m é o do pedido; não achei fonte que o confirme.
- **Córregos** do mapa, neblina das 5h às 10h no alto, som de mata (cigarra, vento, mais pássaros), aviso de área protegida e vigia ao lado da placa.
- **Bichos:** quati, serelepe e bugio, os três presentes nas listas de fauna da serra. Fogem de quem chega perto; não dá para ferir.
- **Comparação com fotos:** olhei quatro fotos do site da prefeitura (vista do alto e copa vista de cima), só como referência. Mudei duas coisas por causa delas: a copa ficou fechada e os morros ao longe, azul-acinzentados. Não achei uma foto tirada do mesmo ponto e ângulo de uma vista do jogo; a comparação lado a lado no mesmo ângulo **não foi feita**.
- **Como ver:** da cidade, olhe para o sudoeste. No Guia, "Serra do Japi" leva até a placa.

## 8. Como ficou (Fase 4: os outros lugares)

**O que entrou**
- **Hospital, delegacia, Teatro Polytheama e Catedral**, por dentro e no prédio de verdade; **oficina** e **loja de roupas** no bairro; a **sua casa** e a **sua garagem**; estufa no Jardim Botânico; Terminal Central no Guia.
- São 17 tipos de lugar. A pessoa entra pela porta, anda até o balcão e usa: atendimento no hospital, conserto na oficina, ensaio no teatro, dormir em casa até as 7h.
- **Todo balcão virou ponto de fofoca.** Quem atende conta onde viu um morador do caso, com voz e legenda, e ele passa a aparecer no mapa. Vale uma fofoca por visita. Funcionários dos lugares do Guia também contam, na segunda conversa.

**Como funciona por dentro**
- O boato em si continua passando só entre os seis moradores, em cinco lugares a até 380 m do Empório da Resenha. Hospital, delegacia, teatro e catedral informam, mas não são parada de boato: ficam longe demais para um caso de 10 a 15 minutos.
- A balconista não diz quem mentiu nem repete o boato; só diz onde a pessoa está. A solução única do caso não muda.
- Os lugares são escolhidos em tempo de execução, pelo nome e pelo tipo no Overture. Nenhuma coordenada fica no jogo.

**Mapa da prefeitura (GeoJundiaí):** não foi usado. Falta a autorização por escrito; o mapa atual (Overture/OpenStreetMap) continua.

**O que ainda não está bom**
- Cerca de 1 em cada 4 lugares candidatos continua fechado: o piso ficaria mais de 1,6 m acima da rua.
- Trechos de rua perto da emenda entre dois ladrilhos do mapa aparecem repetidos (até 18% num bloco). Não mexi: juntar as pontas altera a rede do trânsito.

