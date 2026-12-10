# Como contribuir com o ELIRA

O ELIRA é um jogo em C e raylib com três modos: Escape Room, Modo Invasão e IA FIGHT. Você pode contribuir com código, arte, áudio, testes ou documentação. Comece pelo cartão que descreve o que o jogador precisa conseguir fazer. Para conhecer os modos, os controles e as ferramentas de desenvolvimento, consulte o [README](README.md).

## Escolha uma tarefa

1. Consulte o Jira pelo link no README. Escolha uma história da sprint e confira quem já está trabalhando nela. Registre o responsável no cartão.
2. Escreva um critério de aceite que outra pessoa consiga verificar. Para a seleção de arenas, por exemplo: “Ao escolher Posto Vice 2026 e iniciar a luta, o cenário da partida corresponde à prévia selecionada”.
3. Se encontrou um defeito, procure primeiro nas [issues do projeto](https://github.com/Ovat1o/Elira-Jogo/issues). Ao abrir uma issue, inclua o modo de jogo, a versão ou commit, o sistema operacional, os passos para reproduzir, o resultado esperado e o observado. Acrescente uma captura ou um trecho de vídeo quando ajudar a mostrar o problema. Vincule a issue ao cartão da história.

## Prepare o ambiente e a branch

Na primeira compilação, siga as instruções do seu sistema no [README](README.md). Abra o terminal na pasta `Elira-Jogo`, onde ficam o `Makefile`, `src/` e `assets/`. Execute o jogo a partir dessa pasta para que ele encontre os recursos.

Para uma mudança que será integrada à `developer`, crie sua branch a partir da versão atualizada. Exemplo para uma alteração na seleção de arenas:

```bash
git fetch origin
git switch -c feature/selecao-de-arena origin/developer
```

Escolha um nome que descreva sua própria tarefa. Para localizar o código, comece por `src/invasao.c` no Modo Invasão, `src/iafight.c` no IA FIGHT e `src/funcoes.c` nas salas do Escape Room. O roteamento entre telas fica em `src/main.c`. Ao alterar a documentação pelo editor do GitHub, confira a branch selecionada e use a prévia para testar imagens e links.

## Teste a mudança

Depois de preparar o ambiente, estes comandos permitem repetir a compilação e verificar os arquivos do jogo. Feche a janela do jogo antes de executar o próximo comando no mesmo terminal.

| Sistema | Compilar e jogar | Conferir os recursos após compilar |
|---|---|---|
| Windows, no PowerShell | `powershell -ExecutionPolicy Bypass -File .\scripts\run-windows.ps1` | `.\ELIRA.exe --verify-assets` |
| Linux ou macOS | `make run` | `./ELIRA --verify-assets` |

O comando `--verify-assets` confere a presença dos recursos obrigatórios. Para testar o comportamento, entre pelo menu que o jogador usa e execute o critério de aceite do cartão. No exemplo da arena, mostre a prévia escolhida e o início da luta no mesmo trecho. Para uma correção, repita os passos da issue e registre o resultado do reteste.

No PR, identifique a versão ou commit testado, o sistema, os passos e o resultado observado. Inclua o link direto da evidência e, em vídeos longos, o minuto e o segundo. Para demonstrar uma versão publicada, instale o jogo pela [página de releases](https://github.com/Ovat1o/Elira-Jogo/releases) e registre a tag do instalador utilizado.

## Abra um pull request e peça revisão

Faça commits que descrevam a mudança. Confira os arquivos com `git status`, adicione os arquivos da tarefa e envie a branch usando `git push -u origin HEAD`. No GitHub, abra um pull request (PR) da sua branch para a `developer`. Use estas perguntas para escrever a descrição:

- **Qual necessidade foi atendida?** Inclua o cartão do Jira e a issue, se houver.
- **O que mudou para o jogador ou para quem mantém o projeto?** Indique o modo, arquivo ou tela afetada.
- **Como outra pessoa pode conferir?** Informe os passos, o resultado observado e o link da evidência.
- **Quem participou?** Identifique as contribuições de implementação, arte, teste e revisão. Quando houver apoio de IA, descreva a ferramenta e a atividade em que foi usada.

Peça revisão a um integrante diferente do autor. O revisor abre as alterações, confere o critério de aceite e registra no PR a aprovação ou os ajustes solicitados. Na integração de `developer` para `main`, use um PR de entrega e vincule os PRs das funcionalidades. Veja um exemplo do projeto: [seleção de arenas no PR #49](https://github.com/Ovat1o/Elira-Jogo/pull/49) e [integração na main pelo PR #54](https://github.com/Ovat1o/Elira-Jogo/pull/54).

## Registre a autoria e feche o cartão

Quando duas pessoas trabalharem em par, registrem a data, a tarefa, o que cada uma fez e uma decisão que tomaram juntas. Vinculem esse relato ao PR ou teste correspondente. Se ambas forem coautoras de um commit, podem registrar a coautoria com `Co-authored-by`.

No ELIRA, Claude apoiou a construção da base do IA FIGHT em C, e ChatGPT foi utilizado na criação dos sprites da protagonista nos três modos e dos personagens jogáveis do IA FIGHT. Ao contribuir com material produzido com esse apoio, identifique a parte afetada e quem orientou, revisou, adaptou ou integrou o resultado, conforme a participação real. Atualize a declaração de uso de IA do README quando o escopo mudar.

Ao concluir, deixe no cartão o link do PR e, na matriz de rastreabilidade, os links para cartão, issue ou tarefa, commit, código, teste e evidência. Quando a funcionalidade estiver disponível em uma release, acrescente a versão entregue. Quem abrir o cartão deve conseguir chegar ao comportamento demonstrado no jogo.
