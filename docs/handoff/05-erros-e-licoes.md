# 05 — Erros já resolvidos (não repita)

| Sintoma | Causa | Correção |
|---|---|---|
| Aba mostrava "Which Boo" | buffer de texto compartilhado; a janela do MP3 guarda o **ponteiro** do texto, não uma cópia | cada janela com seu buffer (`tab_buf`) |
| "+" aparecia como ícone "S" | na fonte do MP3, 0x2B é o ícone do botão Start | tabela `mp3_code()` em `mpu_option_pages.cpp` ('+' 0x3C, '-' 0x3D, '"' 0x5B, '\'' 0x5C, '(' 0x5D, ')' 0x5E, '/' 0x5F, ':' 0x7B, '%' 0x7C, '&' 0x7E, ',' 0x82, '.' 0x85, '_' 0x86, '!' 0xC2, '?' 0xC3). **Sempre** passe texto por `mpu_mp3_text` |
| Seta de "continua" sobre a frase de baixo | texto maior que a janela | `does_fit` corta com "..." |
| Nome da opção por baixo do botão ON/OFF | nome longo | nome curto (`short_name`, what==3) ou corte |
| Abas "MP1/MP2/MP3 Boards" cortadas | janela de tamanho fixo | janela de cada aba com o tamanho do nome (`text_centred`) |
| Gancho do `us.toml` sem efeito | `RecompiledFuncs` não foi regerado | rodar `recompile-jogo.cmd` |
| Computador mostrava a fantasia do jogador 1 | s5 conta por processo (computadores recomeçam de 0) | `player_base` por `mpu_skin_count` |
| Cursor pulava personagens | tiles marcados como ocupados | `tiles_taken()` reescreve o `taken` a cada quadro |
| Fileira errada (Mario, Luigi, Peach, Peach) | `D_8011AA34` vinha das marcas | escrever `D_8011AA34` direto |
| **Trava depois do handicap com personagem repetido** | Achado em 01/01/2027 com o `.pdb` (`~/tools/pdbsym.py` na VM lê os símbolos públicos; `~/tools/dmpram.py` lê a RAM do `.dmp`): `func_8010BEF8_msetup` (0x8010C504..0x8010C5C4) desenha a etiqueta de nível de cada computador com o arquivo `0x80119A7C[AA38[i]]`; `0x8011AA38[4]` (nível de cada jogador) estava `FF FF FF FF`, então o índice 0xFF dá um arquivo nulo e `func_80055810_main` lê nulo+3. O nível é gravado pela tela de nível (`func_80112F5C_msetup`, 0x801131D4 / 0x8011323C) e zerado para 0xFF no fim da tela de personagens (0x80112080 etc.). **Falta descobrir** o que o zera de novo (ou impede a gravação) quando há repetição: uma build com log do AA38 a cada tela resolve | **resolvido** (01/01/2027): um rastreio mostrou o AA38 do computador repetido em 0xFF desde o fim da tela de personagens; `picked_unique` (mpu_skins.c) dá a ele o nível dos outros |
| `permission denied` ao linkar | o `.exe` ainda aberto | fechar o jogo e recompilar |
| Fundo laranja antes da seleção de tabuleiros | — | **aberto** |

Lição geral: antes de corrigir "às cegas", leia a função do MP3 no decomp (o Trinity tem os decomps em
`lib/mario-party-3-recomp/lib/marioparty3`). Duas correções às cegas no travamento da repetição falharam.
