# 07 — Pendências, em ordem

1. **2h**: feita. Roleta com "MP2 + MP3" confirmada. Depois: figura e regras (D13).
2. **2f, o que falta na tela de personagens**
   - Repetir personagem: feito. Falta a fileira do setup mostrar o personagem certo (hoje um substituto).
   - Tabuleiro antes dos personagens: feito (`party_steps_order` em mpu_board_select.c; tabela de passos 0x80119434).
   - Barra do Start do Trinity (o "S" que o Anderson apontou num print).
   - Ajuste visual das setas.
   - Fileira do setup com a fantasia do mapa para quem ficou em "Board's Outfit" (o mapa é escolhido depois dos
     personagens: chamar `mpu_wear` quando o tabuleiro for escolhido).
   - Fundo laranja antes da seleção de tabuleiros.
3. **2g**: blocos do MP1 feitos e compilados (ultimate_dice.c), falta ver no jogo. Antes: efeitos das opções do Trinity que o Ultimate não tem: Event, Speed, Slow, Warp, Plus e Minus Block
   (Bowser Bomb já existe via Black Star Space). Cada uma só entra na página quando o efeito funcionar.
4. **#12 (Fase 1)**: partida salva antiga e online 1.0.7 × versão nova.
5. Atualizar `docs/fase2/fase2.html` a cada etapa.
6. Fase 3: ainda não detalhada.
7. Fase própria depois da Fase 3: Fast-Forward, Rewind e save states (o Trinity tem; `src/rewind_state.h` dele).
8. Fase própria mais tarde: personagens experimentais.
9. Commit: só quando o Anderson pedir; adicionar arquivo por arquivo (ver lista de arquivos da Fase 2 em
   `03-arquitetura-tecnica.md`, mais `docs/`). Nunca ROMs/zips.
