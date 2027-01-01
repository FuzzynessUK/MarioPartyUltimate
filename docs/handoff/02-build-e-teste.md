# 02 — Build e teste

## Compilar (Windows, no PC do Anderson)
Tudo está no `BUILDING.md` do projeto; os scripts locais deste PC já resolvem os caminhos.

| Script (raiz do repo) | Quando usar | Tempo |
|---|---|---|
| `build-jogo.cmd` | mudou `.cpp`, `.c` de `src/patches/`, `syms.ld` ou `CMakeLists.txt` | ~1–2 min (muito mais se o CMakeLists mudou) |
| `recompile-jogo.cmd` | **mudou o `src/us.toml`** (ganchos `[[patches.hook]]`): regera `src/RecompiledFuncs` com o N64Recomp e depois chama o `build-jogo.cmd` | alguns minutos |
| `build-local.cmd` | build completo do zero (submódulos, ROMs dos motores, MP1, MP2...). Raro | longo |

- O resultado sai em `src\build-fast\MarioPartyUltimate.exe`.
- O registro fica em `build-local.log` (UTF-16). Procure `Pronto:` (deu certo) ou `error` / `FALHOU`.
- O build roda por `D:\UNIFOR\mpu-ultimate`, uma **junção** (mklink /J) para a pasta do repo: o Makefile dos patches
  não aceita o espaço de "Clones Github". Não apague essa junção.
- **Erro `lld-link: failed to write output 'MarioPartyUltimate.exe': permission denied`**: o jogo (ou o Windows)
  ainda segura o `.exe`. Feche o jogo, espere alguns segundos e rode de novo.
- **Ganchos do `us.toml` não têm efeito se você rodar só o `build-jogo.cmd`** — precisa do `recompile-jogo.cmd`.

## Testar no jogo
1. Abra `src\build-fast\MarioPartyUltimate.exe`.
2. Na tela de título do Ultimate, clique **"Party (in game)"** (o botão largo embaixo, D1).
3. O setup do MP3 abre. Sequência típica: número de jogadores → personagens → nível dos computadores → handicap →
   **seleção de tabuleiros** (abas MP3/MP2/MP1 com L/R) → turnos → **"Choose a Mini-Game option"** (estrela ALL/EASY,
   é aqui que entra a 2h) → bônus → **página Board Changes** (6 abas de opções) → "Are these settings OK?" → partida.

### Controles padrão (teclado)
| N64 | Tecla |
|---|---|
| A | Espaço |
| B | Shift esquerdo |
| Start | Enter |
| L / R | E / R |
| Z | Q |
| Analógico | W A S D |
| Direcional | I J K L |
| Botões C | setas |

Na página Board Changes, A **muda** o valor da opção (não confirma); Start (Enter) confirma a página.

## Verificação rápida de sintaxe (sem Windows)
O agente anterior usava um `check.sh` numa VM Linux (g++ `-fsyntax-only` com os includes do projeto). Não existe no
repo. No Windows, o `build-jogo.cmd` é a verificação real.

## Travamentos
Quando o jogo fecha sozinho, ele grava um `crash-AAAA-MM-DD-HHMMSS` (ver a pasta do `.exe`/config). O relatório mostra
o endereço e o overlay. Ex.: o travamento da repetição de personagem foi leitura em ponteiro nulo+3, processo
0x8010bef8, overlay 0x78 (msetup).
