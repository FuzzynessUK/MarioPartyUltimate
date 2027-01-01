# 06 — Próximo passo: 2h, escolha de minijogos dentro do jogo

Pedido do Anderson: "no trinity tem a escolha de minigames dentro do jogo, pode fazer essas replicações".
Decisões já tomadas: **D11, D12, D13** (ver `04-fases-e-decisoes.md`). Comece **documentando** esta etapa no
`docs/fase2/fase2.html` (arquitetura + fluxo + diagrama), mostre ao Anderson, e só então escreva código.

## O que o Trinity faz (referência)
- Arquivo: `mario-party-trinity-recomp/mp3-patches/minigame_toggles.c` (1344 linhas) + `src/minigame_toggles.cpp`
  (177 linhas, guarda as escolhas) + `src/minigame_toggles.h`. Leia o cabeçalho do `.c`: explica tudo.
- A tela "Choose a Mini-Game option" do MP3 (`func_80113E88_msetup`, trocada por `RECOMP_PATCH`) é uma estrela com
  **ALL** (Normal Play) de um lado e **EASY** do outro.
  - **ALL**: ao lado, um botão por jogo (MP1, MP2, MP3, com os logos) que tira os minijogos daquele jogo.
  - **EASY**: um botão que abre uma lista com todos os minijogos, uma página por jogo (cresce a partir da legenda do
    Tumble). A lista tem **"Apply to Normal Play"**.
  - Cima/Baixo vai da estrela para os botões; A aperta; Esquerda/Direita/B voltam; Start segue com o lado mostrado.
- Dependências que o `.c` usa e que o Ultimate **não** tem com esse nome:
  `combined_minigame_choices`, `combined_logo` (→ use `mpu_logo`, já portado), `combined_room_unlocked`,
  `combined_room_picture`, `combined_room_rules` (figura/regras: **D13 deixa para depois**), `mp2_room_pool`,
  `mp1_pool` (listas de minijogos por tipo; no Ultimate a lista única é `mpu_data::sMpuMinigames`, em
  `patches/ultimate_minigames.h`).

## Como mapear para o Ultimate
| Trinity | Ultimate |
|---|---|
| `games` (bit por jogo) em Normal Play | opção **WHEEL** ("Minigames From", `party_wheel`) |
| lista do Easy (`easy[3][16]`) | lista **CUSTOM_OUT** ("Custom Minigames", `custom_off[i]`) — D12 |
| "Apply to Normal Play" (`normal`) | WHEEL = 4 (Custom) |
| `minigame_allowed` no `roulette.c` | já existe: `in_kind`/`source_of` em `patches/ultimate_menu.c` |

### Passo 1 — D11: escolhas de dois jogos em "Minigames From"
1. `src/src/game/mpu_option_catalog.cpp` linha ~13 (WHEEL): acrescente `{ 5, "MP1 + MP2" }`, `{ 6, "MP1 + MP3" }`,
   `{ 7, "MP2 + MP3" }` (nomes a confirmar com o Anderson; valores novos depois do 4 para **não quebrar** arquivos de
   opções e pacotes antigos — Fase 1).
2. `mpu_options.cpp`: WHEEL ocupa 8 bits (`one(Word::Wheel, 0, 8, WHEEL)`), cabe. Confira `mpu_opts::allows`.
3. `patches/ultimate_menu.c`, `in_kind`, última linha: hoje é
   `return source == 0 || (source == SOURCE_CUSTOM ? custom_on(i) : m->game == source);` → trate 5, 6, 7 como pares
   de jogos. Confira o valor de `SOURCE_CUSTOM` (é 4) e `source_of` (item wheel, duelos).
4. Confira `patches/ultimate_roulette.c` (linha ~440) e qualquer outro lugar que compare `sWheelGame`/`party_wheel`
   com 1..3 (grep `sWheelGame`, `party_wheel`).
5. Launcher: a linha "Minigames From" (ultimate_ui.cpp ~2085) passa a mostrar as novas escolhas pelo catálogo.
6. Página Board Changes in-game: a opção vem do catálogo (deve aparecer sozinha; teste).
7. Online: confira se o pacote (Fase 1, 61 palavras) leva o valor sem limite 0..4.

### Passo 2 — a tela (porte do `minigame_toggles.c`)
- Novo `src/patches/mpu_minigame_toggles.c`, começando do arquivo do Trinity, trocando `combined_` por `mpu_`.
- Nativos novos em C++ (endereços a partir de **0x8F0005B8** no `syms.ld`), por exemplo:
  - `mpu_mg_games()` / `mpu_mg_set_games(bits)`: lê/grava WHEEL convertendo bits ↔ 0..3,5..7 (0b111 = 0 "All").
  - `mpu_mg_count(game)`, `mpu_mg_at(game, i, ...)`: minijogos de um jogo, na ordem do `sMpuMinigames`.
  - `mpu_mg_on(i)` / `mpu_mg_set(i, on)`: lê/grava `custom_off[i]` (D12), e ao mudar põe WHEEL = 4 como a
    `custom::used()` do launcher faz.
  - `mpu_mg_apply_normal()`: WHEEL = 4.
  - nome do minijogo em texto do MP3: reutilize `mpu_mp3_text`.
- Lembre-se: todo texto na tela passa pela tabela `mp3_code` (erro do "+" virar "S").
- Figura e regras (book) do Trinity: **fora** nesta etapa (D13). Deixe o espaço/ganchos comentados.

### Passo 3 — teste no jogo
Party (in game) → ... → "Choose a Mini-Game option": ALL com botões por jogo (desligar MP1 deve fazer "Minigames
From" virar MP2+MP3 na página Board Changes), EASY com a lista; tirar minijogos e ver a roleta respeitar. Conferir no
launcher que a lista Custom mudou igual.

## Dúvidas para perguntar ao Anderson (não decida sozinho)
- Texto exato das escolhas novas ("MP1 + MP2" ou "Mario Party 1 & 2").
- Se ele desligar os **três** jogos em ALL: recusar o último (o Trinity não deixa desligar todos?) — confira no Trinity.
- O lado EASY começa com os fáceis marcados (Trinity) ou com a Custom como está (D12 diz Custom como está).
