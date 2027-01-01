# 03 — Arquitetura técnica

## Como o recomp funciona aqui
- O MP3 de N64 foi **recompilado** para C (N64Recomp): `src/RecompiledFuncs/` é gerado, não se edita à mão.
- **Patches em C** (`src/patches/*.c`) são compilados para MIPS (clang do LLVM portátil, Makefile com wildcard: um
  `.c` novo entra sozinho) e substituem/acrescentam funções do jogo.
  - `RECOMP_PATCH tipo func_XXXX_overlay(...)` troca uma função inteira do MP3 pela sua.
- **Nativos em C++** (`src/src/game/*.cpp`) rodam no PC. Um patch chama um nativo declarando-o no `src/patches/syms.ld`
  com um endereço 0x8F000xxx. Assinatura do lado C++:
  ```cpp
  extern "C" void mpu_algo(uint8_t* rdram, recomp_context* ctx) {
      int a = (int32_t)ctx->r4;   // argumentos em r4..r7
      ctx->r2 = resultado;        // retorno em r2
  }
  ```
  Do lado do patch, declare o protótipo normal em C (`s32 mpu_algo(s32 a);`).
  **Próximo endereço livre no `syms.ld`: 0x8F000600** (o último usado é `mpu_page_has_list = 0x8F0005FC`).
- **Ganchos** no `src/us.toml` (`[[patches.hook]]` com `func`, `before_vram` e `text`) injetam código C++ no meio de
  uma função recompilada. Só valem depois do `recompile-jogo.cmd`.
- Memória do N64 no C++: macros `MEM_W`, `MEM_B`, `MEM_BU` etc. com endereço `(gpr)(int32_t)0x800Cxxxx`.

## ROM e arquivos dos outros jogos (Ultimate)
- ROM junta: MP2 em 0x2000000, MP1 em 0x4000000.
- Mainfs: MP1 0x31C7E0, MP2 0x41DD30, MP3 0x557E20. Mensagens: MP2 0x01142DD0, MP1 0xFCB860.
- Helpers em `src/src/game/ultimate_roms.cpp`: `mpu_fs_file(fs, dir, file)`, `mpu_board_text`,
  `mpu_board_select_picture`, `mp1_text`, `mp2_text`, `mp1_picture`, `mpu_guest_present(game)`.

## Opções (Fase 1): o lugar único
- `mpu_options.cpp/.h` — o store: cada opção com id (`mpu_opts::WHEEL`, `DUELS`, `CUSTOM_OUT`...), faixa válida,
  `mpu_opts::ref(id)` devolve `std::atomic<int>&`, `mpu_opts::list(id, n)` para listas, `mpu_opts::allows(id, v)`.
  Ex.: `one(Word::Wheel, 0, 8, WHEEL)` aceita 0..8.
- `mpu_option_catalog.cpp/.h` — nome, nome curto, escolhas e descrição de cada opção (usado pelo launcher e pela
  página in-game).
- `mpu_option_file.cpp/.h` — ler/gravar o arquivo de opções; `mpu_test_profiles.cpp/.h` — perfis de teste (MPU_LAB_*).
- `ultimate_ui.cpp` — launcher (RmlUi), telas, e os nativos do setup in-game.
- `ultimate_custom.inl` — a lista "Custom Minigames" do launcher (por tipo: 4 Player, 1 vs 3, 2 vs 2, Battle, Duel,
  Item, 1 Player). `custom_off[i]` = minijogo i fora (índice em `mpu_data::sMpuMinigames`).
- `party_wheel` (WHEEL, "Minigames From"): 0 todos, 1 MP1, 2 MP2, 3 MP3, 4 Custom. Lido em
  `patches/ultimate_menu.c` (`draw_kind`) e `patches/ultimate_roulette.c`.

## Fase 2: arquivos novos ou mexidos
| Arquivo | O que tem |
|---|---|
| `src/patches/mpu_board_select.c` | seleção de tabuleiros portada do `board_select.c` do Trinity (abas de logo L/R, cores, imagem, dificuldade, frase) |
| `src/patches/mpu_logo_title.c` + `src/src/game/mpu_logos.cpp` | logos dos jogos (porte do `logo_title.c`/`logos.cpp`); nativos `mpu_logo`, `mpu_logo_tab`, `mpu_menu_colour`, `mpu_toggle_picture` |
| `src/patches/backdrops.c` | cor do fundo do menu (`mpu_menu_colour`) quando file == 0x140004 |
| `src/patches/ultimate_unlock.c` | D9: `_CheckFlag` devolve ligado para Daisy 0x2E, Waluigi 0x2F, Backtrack 0x30, Waluigi's Island 0x31 |
| `src/patches/mpu_option_page.c` + `src/src/game/mpu_option_pages.cpp` | página "Board Changes" (6 abas, 3 visíveis, botões ON/OFF, nomes curtos/corte com "...") |
| `src/src/game/mpu_pictures.cpp`, `mpu_setup_box.h` | imagens (tipo `PICTURE_PILL 5`) |
| `src/patches/mpu_skins.c` | 2f: setas e nome da fantasia na tela de personagens, L/R, regra do cursor, `picked_unique` |
| `src/src/game/ultimate_ui.cpp` (fim do arquivo) | nativos `mpu_skin_*`, `board_outfit`, `skins_wear`, `mpu_setup_end` |
| `src/us.toml` (fim) | ganchos: `func_80110954_msetup` 0x80110F98 → `skins_buttons`; `func_80111650_msetup` 0x80112630 → `skins_close` |
| `src/patches/syms.ld` | nativos 0x8F00057C..0x8F0005B4 |

## Tela de personagens do MP3 (overlay msetup, 0x78)
- `func_80111650_msetup` é a tela; `func_80110954_msetup` é o processo de cada cursor.
- Estrutura do cursor (s2): tiles +0, places +8, cursor +0xC. Tile: `taken` em +6 (0 livre, 0x10 sob o cursor, senão a
  marca de quem escolheu). A é recusado se `taken & ~0x10`. O cursor pula tiles ocupados.
- Marcas das escolhas em s7 (halfwords), tiles em s7+8. s5 conta **por processo** (jogadores, depois computadores de 0).
- `D_80119C68_msetup[8]` = personagem de cada tile. `D_8011AA34` = personagem de cada jogador (copiado para o
  `GwPlayer` por `func_8010A35C`). `GwPlayer` em 0x800D1108, 0x38 cada (dificuldade +1, chr +3, stat +4).
- `GwSystem.current_board_index` 0x800CD059, `total_turns` 0x800CD05A. Bônus: `D_8011AA43_msetup`.
- Tela de minijogo (estrela ALL/EASY): `func_80113E88_msetup` (o Trinity troca ela com `RECOMP_PATCH`), textos em
  `D_80119E88_msetup` (partida) / `D_80119E7C_msetup` (duelo).

## Fantasias
- Números do Ultimate (`kCostumes`): 0 Normal, 1 Western, 2 Pirate, 3 Horror, 4 Space, 5 Mystery.
- `dressed(chr)` diz se o personagem tem fantasias; `mpu_wear(chars, costumes)` preenche `mpu_costumes[chr]`, usado por
  `mpu_costume_file` (`ultimate_roms.cpp`) e `mpu_whose.cpp` para trocar os arquivos de modelo.
- `board_outfit(choice)` (ultimate_ui.cpp): a fantasia de cada mapa, igual ao Trinity. Choices: MP2 1..6, MP1 7..14,
  MP3 100..105 (ver `columns()` no ultimate_ui.cpp).
- Na tela: `mpu_skin_outfit` devolve 6 (`kBoardOutfit`) = "Board's Outfit" (o jogador não escolheu; usa a do mapa).
