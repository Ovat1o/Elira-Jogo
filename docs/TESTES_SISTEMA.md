# Relatório de Testes de Sistema e Qualidade (QA / FDS) — Projeto ELIRA

- **Responsável pela Execução:** Beatriz de Melo Diniz (`@BiaD-Cam`)
- **Repositório:** [Ovat1o/Elira-Jogo](https://github.com/Ovat1o/Elira-Jogo)
- **Data da Execução:** 26/11/2026 (CT-01 a CT-16) e __/12/2026 (CT-17 em diante)
- **Total de Histórias Testadas:** 22 UHs

## Casos de Teste Executados por História de Usuário (Jira)

| ID Teste | Card Jira | História de Usuário | Módulo (`src/`) | Cenário Executado | Resultado | Evidência (Screencast) |
| :--- | :--- | :--- | :--- | :--- | :---: | :--- |
| **CT-01** | **PI2-64** | UH01: Menu Principal e Navegação | `src/main.c` | Navegação entre os 3 modos (*Iniciar Missão*, *Modo Invasão* e *IA Fight*) sem travamentos. | Aprovado | Anexado no Card Jira |
| **CT-02** | **PI2-67** | UH03: Diário de Viagem e Pistas | `src/funcoes.c` | Abertura do diário durante a campanha e exibição correta das pistas registradas. | Aprovado | Anexado no Card Jira |
| **CT-03** | **PI2-69** | UH05: Tutorial e Regras de Jogo | `src/funcoes.c` | Exibição das instruções iniciais e comandos antes da primeira estação temporal. | Aprovado | Anexado no Card Jira |
| **CT-04** | **PI2-71** | UH06: Introdução Narrativa da Missão | `src/funcoes.c` | Carregamento da cena introdutória de 2048 e contextualização da missão de Elira. | Aprovado | Anexado no Card Jira |
| **CT-05** | **PI2-72** | (EXTRA) UH07: Navegação entre Estações Temporais | `src/funcoes.c` | Transição sequencial entre as eras (1990, 2008, 2026 e 2048) após concluir cada desafio. | Aprovado | Anexado no Card Jira |
| **CT-06** | **PI2-73** | (EXTRA) UH08: Ganho e Perda de Pontos Éticos | `src/funcoes.c` | Atualização dinâmica da pontuação ética conforme acertos e erros nos diálogos. | Aprovado | Anexado no Card Jira |
| **CT-07** | **PI2-74** | UH09: Desafio de Viés Algorítmico | `src/funcoes.c` | Validação das alternativas lógicas no puzzle de viés algorítmico. | Aprovado | Anexado no Card Jira |
| **CT-08** | **PI2-75** | UH10: Desafio de Alucinação | `src/funcoes.c` | Validação das escolhas lógicas no desafio de alucinação (erro vs. acerto). | Aprovado | Anexado no Card Jira |
| **CT-09** | **PI2-76** | UH11: Sistema de Vidas do Jogador | `src/funcoes.c` | Redução da barra de 3 vidas ao errar respostas e acionamento do *Game Over* ao zerar. | Aprovado | Anexado no Card Jira |
| **CT-10** | **PI2-77** | UH12: Resultado após fases | `src/funcoes.c` | Exibição da tela de resumo e feedback imediato ao finalizar cada estação temporal. | Aprovado | Anexado no Card Jira |
| **CT-11** | **PI2-78** | UH13: Coleção de Artefatos de Memória | `src/funcoes.c` | Coleta e contabilização dos artefatos temporais (Disquete, CD, SSD) no inventário. | Aprovado | Anexado no Card Jira |
| **CT-12** | **PI2-79** | UH14: Confronto Final com a IA | `src/funcoes.c` | Execução das 3 perguntas finais ($Q_1, Q_2, D$) diante do núcleo de A.R.I.E.L. em 2048. | Aprovado | Anexado no Card Jira |
| **CT-13** | **PI2-80** | UH15: Desfecho - Final Ruim | `src/funcoes.c` | Acionamento do desfecho trágico quando vidas zeram ou há falha crítica na compreensão ($\neg V \lor \neg T$). | Aprovado | Anexado no Card Jira |
| **CT-14** | **PI2-81** | UH16: Desfecho - Final Padrão | `src/funcoes.c` | Acionamento dos desfechos intermediários (*Trégua Frágil* / *Silêncio* / *Piloto Automático*). | Aprovado | Anexado no Card Jira |
| **CT-15** | **PI2-82** | UH17: Desfecho - Final Ótimo | `src/funcoes.c` | Execução da combinação canônica ($Q_1=1 \land Q_2=1 \land D=2$) gerando *De Volta às Mãos Humanas*. | Aprovado | Anexado no Card Jira |
| **CT-16** | **PI2-84** | UH19: Salvamento em Arquivo Local | `src/funcoes.c` | Persistência dos dados de pontuação e progresso em arquivo local após conclusão da partida. | Aprovado | Anexado no Card Jira |

## Casos de teste da Sprint 3

Os casos abaixo cobrem as histórias da Sprint 3. Cada caso traz a pré-condição, os passos e o resultado esperado. Quem executar preenche o resultado obtido, a data e o link do vídeo curto anexado ao card.

**Ambiente de teste:** instalador `ELIRA-Windows-x64-Setup.exe` da release [v2.1.0](https://github.com/Ovat1o/Elira-Jogo/releases/tag/v2.1.0) ou a versão web em [elira-jogo.vercel.app](https://elira-jogo.vercel.app), salvo quando o caso indicar outro.

### Resumo

| ID Teste | Card Jira | História de Usuário | Módulo (`src/`) | Resultado | Evidência |
| :--- | :--- | :--- | :--- | :---: | :--- |
| **CT-17** | PI2-___ | UH20: Modo Invasão | `invasao.c` | ___ | ___ |
| **CT-18** | PI2-___ | UH20: Modo Invasão | `invasao.c` | ___ | ___ |
| **CT-19** | PI2-___ | UH20: Modo Invasão | `invasao.c` | ___ | ___ |
| **CT-20** | PI2-___ | UH21: Colecionáveis ocultos | `funcoes.c` | ___ | ___ |
| **CT-21** | PI2-___ | UH21: Colecionáveis ocultos | `funcoes.c` | ___ | ___ |
| **CT-22** | PI2-___ | UH22: Rota Dourada | `funcoes.c` | ___ | ___ |
| **CT-23** | PI2-___ | UH22: Rota Dourada | `funcoes.c` | ___ | ___ |
| **CT-24** | PI2-___ | UH23: IA FIGHT | `iafight.c` | ___ | ___ |
| **CT-25** | PI2-___ | UH23: IA FIGHT | `iafight.c` | ___ | ___ |
| **CT-26** | PI2-___ | UH23: IA FIGHT | `iafight.c` | ___ | ___ |
| **CT-27** | PI2-___ | UH24: Seleção de arenas | `iafight_arena.h` | ___ | ___ |
| **CT-28** | PI2-___ | UH25: Jogo publicado (web e instaladores) | `main.c`, `web/` | ___ | ___ |
| **CT-29** | PI2-___ | UH25: Jogo publicado (web e instaladores) | CI de release | ___ | ___ |

### CT-17 — Entrar no Modo Invasão, mover e atirar

- **História:** UH20, Modo Invasão
- **Pré-condição:** jogo aberto no menu inicial.
- **Passos:**
  1. No menu, clicar em `MODO INVASAO [I]` (ou apertar `I`).
  2. Mover Elira com `W`, `A`, `S` e `D`.
  3. Atirar com as quatro `SETAS`, uma de cada vez.
  4. Acertar um inimigo até ele sumir.
- **Resultado esperado:** o estágio de 1990 começa com Elira e 5 corações no HUD. Elira anda nas quatro direções sem atravessar paredes. Cada seta dispara na direção correspondente. O inimigo atingido pisca e desaparece ao perder toda a vida.
- **Resultado obtido:** ___
- **Evidência:** ___

### CT-18 — Derrotar o chefe e avançar de estágio

- **História:** UH20, Modo Invasão
- **Pré-condição:** estar no estágio de 1990 do Modo Invasão.
- **Passos:**
  1. Limpar as salas do estágio até chegar à sala do chefe.
  2. Derrotar o chefe de 1990 (O Coletor).
  3. Pegar uma das duas melhorias que aparecem.
  4. Entrar no portal.
- **Resultado esperado:** o chefe O Coletor aparece com a barra de vida. Ao zerar a barra, aparecem um coração, um portal e duas melhorias, das quais só uma pode ser pega. Ao entrar no portal, Elira segue para o estágio de 2008, com o chefe O Filtro, e a melhoria escolhida continua valendo.
- **Resultado obtido:** ___
- **Evidência:** ___

### CT-19 — Perder no Modo Invasão e voltar ao menu

- **História:** UH20, Modo Invasão
- **Pré-condição:** estar em qualquer estágio do Modo Invasão.
- **Passos:**
  1. Deixar Elira ser atingida até perder os 5 corações.
  2. Na tela de derrota, apertar `R`.
  3. Perder de novo e, na tela de derrota, apertar `Q`.
  4. Entrar outra vez no modo, apertar `ESC` durante o jogo e depois `Q`.
- **Resultado esperado:** ao zerar os corações, aparece a tela de derrota. `R` recomeça o mesmo estágio com os corações cheios. `Q` volta ao menu inicial. `ESC` pausa o jogo, e `Q` na pausa volta ao menu. O Modo Invasão não grava nada no ranking do escape room.
- **Resultado obtido:** ___
- **Evidência:** ___

### CT-20 — Encontrar os quatro colecionáveis ocultos

- **História:** UH21, Colecionáveis ocultos
- **Pré-condição:** partida nova do escape room (`INICIAR MISSAO`).
- **Passos:**
  1. Em 1990, clicar no rádio portátil escondido sob a mesa.
  2. Em 2008, clicar no celular de flip escondido no vaso.
  3. Em 2026, clicar no smartphone escondido na sala.
  4. Em 2048, durante a investigação do terminal, clicar no crachá digital no canto inferior esquerdo. A pista está no arquivo `relatorio.txt`.
  5. Depois de cada coleta, abrir o diário (`D`) na aba `OCULTOS`.
- **Resultado esperado:** cada objeto, ao ser clicado, mostra uma mensagem com o nome do item e a contagem (1/4, 2/4, 3/4, 4/4). A aba `OCULTOS` do diário lista os itens encontrados, com a mensagem de cada um: a transmissão do Dr. Ramos, o SMS do operador, a conversa dos editores e o log da A.R.1.3.L. Um item já coletado não conta de novo.
- **Resultado obtido:** ___
- **Evidência:** ___

### CT-21 — Os ocultos não atrapalham a progressão normal

- **História:** UH21, Colecionáveis ocultos
- **Pré-condição:** partida nova do escape room.
- **Passos:**
  1. Jogar as quatro salas sem clicar em nenhum objeto oculto.
  2. Abrir o diário na aba `OCULTOS` em cada sala.
  3. Chegar ao confronto final.
- **Resultado esperado:** todas as salas podem ser concluídas sem os ocultos. A aba `OCULTOS` mostra 0/4. No confronto final, a opção dourada não aparece, e os finais Ruim e Padrão continuam disponíveis como antes.
- **Resultado obtido:** ___
- **Evidência:** ___

### CT-22 — Liberar e concluir a Rota Dourada

- **História:** UH22, Rota Dourada
- **Pré-condição:** chegar ao confronto final com os 4 artefatos principais (Disquete, CD, SSD e Protocolo) e os 4 colecionáveis ocultos (CT-20).
- **Passos:**
  1. Na primeira pergunta, escolher a opção dourada: *"Nós entregamos decisões demais, e você aceitou sem perguntar. Os dois lados erraram."*
  2. Na segunda, escolher: *"Nem você nem nós decidimos bem sozinhos. Você confere, nós contestamos."*
  3. Na decisão final, escolher propor o pacto: Ariel analisa e explica, e os humanos decidem e auditam.
  4. Ao fim, abrir o ranking.
- **Resultado esperado:** em cada etapa aparece uma opção dourada extra. Depois da decisão, o jogo mostra o final **ROTA DOURADA: PARCERIA**. O ranking em arquivo grava a partida com esse final na coluna FINAL.
- **Resultado obtido:** ___
- **Evidência:** ___

### CT-23 — Rota Dourada bloqueada sem os requisitos

- **História:** UH22, Rota Dourada
- **Pré-condição:** chegar ao confronto final com 3 ocultos ou menos.
- **Passos:**
  1. Observar as opções de cada pergunta do confronto.
  2. Escolher *"Voltar a ser uma ferramenta"* com as duas respostas de compreensão.
- **Resultado esperado:** nenhuma opção dourada aparece. O jogo segue a matriz de finais padrão e, nesse caminho, mostra o final Mãos Humanas.
- **Resultado obtido:** ___
- **Evidência:** ___

### CT-24 — Luta 1 JOGADOR x CPU

- **História:** UH23, IA FIGHT
- **Pré-condição:** jogo aberto no menu inicial.
- **Passos:**
  1. Clicar em `IA FIGHT [F]` (ou apertar `F`) e escolher `1 JOGADOR x CPU`.
  2. Escolher Elira como lutadora e escolher uma arena.
  3. Usar golpe fraco (`J`), golpe forte (`K`), defesa (segurar para trás) e especial (`L`) com a barra CARGA pela metade.
  4. Vencer ou perder a luta.
- **Resultado esperado:** a luta começa com as barras de vida e de CARGA dos dois lados. Cada golpe que acerta reduz a vida do oponente. Segurar para trás defende os golpes do oponente. O especial só sai com meia barra de CARGA. A partida é melhor de 3 rounds e, ao vencer, Elira enfrenta o próximo oponente do arcade.
- **Resultado obtido:** ___
- **Evidência:** ___

### CT-25 — Luta 1 x 1 com dois jogadores

- **História:** UH23, IA FIGHT
- **Pré-condição:** dois jogadores no mesmo computador.
- **Passos:**
  1. Em `IA FIGHT`, escolher `1 x 1`.
  2. Jogador 1 escolhe um lutador pelo teclado (`WASD`, `J`, `K`, `L`). Jogador 2 escolhe outro pelas `SETAS` e pelo teclado numérico (`1` fraco, `2` forte, `3` especial).
  3. Lutar até um dos dois vencer 2 rounds.
- **Resultado esperado:** cada jogador controla só o seu lutador, sem interferir no outro. A tela de vitória mostra quem venceu e oferece revanche ou volta ao menu.
- **Resultado obtido:** ___
- **Evidência:** ___

### CT-26 — Modo TREINO com caixas de colisão

- **História:** UH23, IA FIGHT
- **Pré-condição:** estar no menu do IA FIGHT.
- **Passos:**
  1. Escolher `TREINO` e um lutador.
  2. Apertar `F1`.
  3. Apertar `F2` algumas vezes.
  4. Apertar `F3`.
- **Resultado esperado:** `F1` mostra e esconde as caixas de colisão dos dois lutadores. `F2` troca o comportamento do boneco de treino. `F3` recoloca os dois lutadores no centro da arena.
- **Resultado obtido:** ___
- **Evidência:** ___

### CT-27 — Escolher a arena da luta

- **História:** UH24, Seleção de arenas
- **Pré-condição:** estar na seleção de lutadores do IA FIGHT.
- **Passos:**
  1. Depois de escolher os lutadores, navegar pelos cartões de arena.
  2. Escolher `POSTO VICE 2026` e iniciar a luta.
  3. Voltar ao menu, repetir e escolher `CESAR SCHOOL (BRUM)`.
  4. Repetir mais uma vez e escolher `ALEATÓRIA`.
- **Resultado esperado:** cada cartão mostra a prévia e o nome da arena. A luta começa no cenário escolhido, com a música dessa arena. Os cenários disponíveis são Posto Vice 2026, CESAR School (Brum), CESAR School (Tiradentes), Dengfeng (China) e Marco Zero. `ALEATÓRIA` sorteia um desses cenários. No 1 x 1, só o jogador 1 escolhe a arena.
- **Resultado obtido:** ___
- **Evidência:** ___

### CT-28 — Jogar pela versão web

- **História:** UH25, Jogo publicado
- **Pré-condição:** computador com Chrome atualizado, teclado e mouse.
- **Passos:**
  1. Abrir [elira-jogo.vercel.app](https://elira-jogo.vercel.app) e aguardar o carregamento.
  2. Clicar uma vez na tela para liberar o som.
  3. Jogar uma partida do escape room até o ranking.
  4. Recarregar a página e abrir o ranking.
  5. Abrir o menu de pausa.
- **Resultado esperado:** a barra de progresso aparece e o jogo abre ocupando a aba. O som toca depois do primeiro clique. A partida grava no ranking, e o ranking continua lá depois de recarregar a página. O menu de pausa não mostra o botão "Fechar o jogo".
- **Resultado obtido:** ___
- **Evidência:** ___

### CT-29 — Instalar pela release v2.1.0

- **História:** UH25, Jogo publicado
- **Pré-condição:** Windows 10 ou 11 sem compilador nem raylib instalados.
- **Passos:**
  1. Baixar `ELIRA-Windows-x64-Setup.exe` da página [v2.1.0](https://github.com/Ovat1o/Elira-Jogo/releases/tag/v2.1.0).
  2. Instalar e abrir o ELIRA pelo atalho criado.
  3. Entrar nos três modos pelo menu.
- **Resultado esperado:** a instalação termina sem pedir dependências. O jogo abre pelo atalho, com fonte, imagens e som, e os três modos (escape room, Modo Invasão e IA FIGHT) funcionam.
- **Resultado obtido:** ___
- **Evidência:** ___
