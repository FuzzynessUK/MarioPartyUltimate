# 08 — Histórico da conversa com o Anderson

As mensagens dele em ordem (resumidas quando longas, literais entre aspas), com o que resultou. Serve para entender
o porquê das decisões. As respostas técnicas do agente anterior estão resumidas nos outros arquivos.

## Início e Fase 0/1
- Pediu para clonar o Ultimate e o Trinity, avaliar e montar um plano de fusão (Ultimate base + menu dentro do MP3 do
  Trinity). → Plano em fases.
- Fase 0 (documentação) e Fase 1 (lugar único das opções) aprovadas e feitas.
- "Estou longe do PC, entao aprove tudo o que precisar a priori." / "Faça todas a fase 1 completa…" /
  "A fase 1 tá completa?" / "Se a fase 1 está completa, vamos tentar agora a fase 2".

## Fase 2 — decisões iniciais
- D1–D4: as recomendadas (botão "Party (in game)", caminho A, só local).
- D5: "A tela de personagens segue as roupas que são sugeridas no Trinity, mas pode dar a opção do usuário escolher a
  roupa que quiser, e de repetir o personagem, na propria tela" — "As duas coisas" — "Só com roupas diferentes".
- "Faça todos da fase 2 para já começar a fase 3 logo logo." / "Veja tudo que consegue ser feito. Se precisar de
  decições, eu faço elas, mas faça o maximo que não precisa de mim" / "Quanto tempo vai demorar aproximadamente?"
- "Não dá pra tirar proveito o que já tem no mario party trintiy?" → passou-se a portar o código do Trinity.
- "Tem como o build.jogo.cmd rodar mais rápido ou não?" → build rápido só do jogo.
- "Uma coisa que é importante é ver como é o estilo do trinity, pois a interface e o estilo dele já estão todos bem
  definidos, e acredito que isso dá pra reaproveitar se tentar criar um jogo e tirar prints de lá também"
  → `docs/fase2/comparacao-trinity.html` com prints lado a lado.
- "Você entrou no tutorial, não é aí que tem as regras" (correção de navegação no Trinity).
- "Repare o botão S nesse print" → a barra do Start (pendente).
- "Deixe o mais proximo do trinity, pois o trinity está mais resolvido, mas com as opções do trinity + ultimate. Tente
  deixar o mais completo com mais opções possivel. D6: Trinity D7: B, aí qualquer coisa eu mudo depois D8: Board Changes
  D9: Liberar tudo, todos os mapas e personagens"

## Testes e pedidos seguintes
- "Quero ver o teste, pode compilar e abrir para eu testar?"
- (4 prints) "Jogo Ingame está sem save, também não tem os personagens experimentais, e não tem a opção de escolher a
  fantasia / Escolha de mapas está OK / Na escolha easy do trinity tem como você escolher os minigames individualmente
  e também tem como você escolher os pacotes do mario party 1, 2 e 3. / Aqui falta as opções de Itens e as outras opções"
- "Também falta algumas funções especificas do Trinity, como um botão de FastForward."
  → Fast-Forward numa fase própria depois da Fase 3; personagens experimentais mais tarde; ordem D9 → D7 → 2f → 2h.
- "Pode fazer as proximas etapas" / "Pare agora, vamos continuar jaja, preciso usar o PC agora" / "Pode continuar
  agora" / "Um instante" / "Pode continuar".
- "Pq está dando erros constantes? E pq os personagens com as roupas não aparecem? Fica crashando direto..."
  → causa isolada: só a repetição de personagem travava. Repetição desligada; fantasias ligadas aos modelos da fileira.

## 01/01/2027
- "No trinity, cada mapa já é associado com uma fantasia. Faça o mesmo para o Ultimate. Alem disso, no trinity tem a
  escolha de minigames dentro do jogo, pode fazer essas replicações"
  → fantasia por mapa feita e testada; padrão "Board's Outfit". 2h: decisões D11 (novas escolhas de dois jogos),
  D12 (lista do EASY = Custom Minigames), D13 (figura e regras depois).
- "Apenas deixe tudo salvo e vamos continuar mais tarde" → arquivos salvos, linha "Retomar aqui" no fase2.html.
- "O que ainda falta a ser feito?" → lista em `07-pendencias.md`.
- "Tem como deixar tudo salvo para o antigravity fazer essa etapa? tem que contextualizar ele de tudo, então tem que
  deixar todos os MDs das nossas conversas anotado para ele ler" → esta pasta `docs/handoff/` e o `AGENTS.md`.
