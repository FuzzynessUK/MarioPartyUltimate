# 04 — Fases e decisões

## Fase 0 — documentação (pronta)
Inventário das opções do Ultimate, fluxo de telas e protocolo de dados. `docs/fase0/fase0.html`.

## Fase 1 — lugar único das opções (pronta)
Todas as opções numa lista só (`mpu_options`, `mpu_option_catalog`), gravação/leitura do arquivo de opções e do
"pacote" de 61 palavras pela lista, perfis de teste (MPU_LAB_*) no lugar de ganchos espalhados. Testes golden com teste
de sabotagem. `docs/fase1/fase1.html` (DDD, camadas, fluxos, especificação 1b/1c).
Pendência: tarefa #12 (partida salva antiga e online 1.0.7 × versão nova).

## Fase 2 — setup da partida dentro do MP3 (em andamento)
`docs/fase2/fase2.html` (decisões, tabela de situação) e `docs/fase2/comparacao-trinity.html` (prints lado a lado).

### Decisões do Anderson (não mude sem perguntar)
| # | Decisão |
|---|---|
| D1 | Botão novo **"Party (in game)"** na tela de título (não substitui o "Party" antigo) |
| D2 | (não numerada separadamente; ver fase2.html) |
| D3 | Caminho A: ponte do setup do MP3 para o store de opções e `start_party()` |
| D4 | Só partida local (não online) por enquanto |
| D5 | Fantasias na tela de personagens: setas L/R, a fantasia do tabuleiro como padrão, e **repetir personagem só com fantasias diferentes** |
| D6 | Seleção de tabuleiros **igual à do Trinity** |
| D7 | Página de opções com **as 6 abas**, navegação também com mouse ("B, aí qualquer coisa eu mudo depois") |
| D8 | Título da página: **"Board Changes"** |
| D9 | **Liberar tudo**: todos os mapas e personagens |
| D10 | Opções do Trinity **+** do Ultimate |
| D11 | (2h) Dois jogos ligados na estrela ALL → **novas escolhas em "Minigames From"**: MP1+MP2, MP1+MP3, MP2+MP3, aparecendo também no launcher |
| D12 | (2h) A lista do EASY é **a própria Custom Minigames** do launcher. Mudar nela liga o Custom; "Apply to Normal Play" vale para o Normal também |
| D13 | (2h) Figura e regras de cada minijogo ao lado da lista: **numa etapa depois** (primeiro lista e botões funcionando) |

Outras decisões:
- Fast-Forward, Rewind e save states: **fase própria, depois da Fase 3**.
- Personagens experimentais: **fase própria, mais tarde**.
- Ordem combinada: D9 → D7 → 2f → 2h.
- Fantasia por mapa igual ao Trinity (pedido em 01/01/2027).

### Situação das etapas
| Etapa | Situação |
|---|---|
| D6 seleção de tabuleiros | **feita e confirmada pelo Anderson** |
| D9 liberar personagens/mapas | **feita** (Daisy e Waluigi liberados) |
| D7/D8 Board Changes | **feita** (6 abas, 3 visíveis, ON/OFF, nomes) |
| 2f fantasias na tela de personagens | **feita**: setas, nome, L/R por jogador (computadores também), fileira do setup vestida, fantasia chega à partida |
| 2f fantasia por mapa | **feita** (Deep Bloober Sea: os quatro de pirata). Padrão "Board's Outfit" |
| 2f repetir personagem | **feita** (01/01/2027): o computador repetido ficava sem nível; `picked_unique` dá o nível dos outros. Falta: a fileira do setup mostra um substituto |
| 2f tabuleiro antes dos personagens | **feito** (01/01/2027): tabela de passos 0x80119434 reordenada no Party (in game); "Board's Outfit" mostra a fantasia do mapa |
| 2f barra do Start ("S") | fica para a fase dos personagens experimentais (no Trinity ela só troca a roupa comprável de todos e liga os personagens novos) |
| 2f visual das setas | falta ajuste |
| 2h escolha de minijogos | **feita e vista no jogo** (`patches/mpu_minigame_toggles.c`, nativos `mpu_mg_*`); roleta com MP2 + MP3 confirmada; falta figura/regras (D13) |
| 2g opções do Trinity que faltam | falta (Event, Speed, Slow, Warp, Plus e Minus Block) |

### Fantasia de cada mapa (como o Trinity, `docs/decisions.md` 79 e 84 dele)
- MP2: cada terra a sua (Western, Pirate, Horror, Space, Mystery); Bowser Land nenhuma.
- MP1: DK's Jungle Adventure e Bowser's Magma Mountain Mystery; Yoshi's Tropical Island Pirate; Wario's Battle Canyon
  Western; Mario's Rainbow Castle Horror; Eternal Star Space; Peach's Birthday Cake e Luigi's Engine Room nenhuma.
- MP3: Deep Bloober Sea Pirate; Spiny Desert Western; Woody Woods Mystery; Creepy Cavern Horror; Chilly Waters e
  Waluigi's Island nenhuma.
