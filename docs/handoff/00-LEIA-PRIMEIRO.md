# 00 — Leia primeiro

## Quem é o usuário
**Anderson** (Fortaleza, Brasil), estudante de Ciência da Computação na UNIFOR. Conversa em **português**; responda
em português. Colabora nos projetos Mario Party Ultimate e Mario Party Trinity (recomp).

## Os dois projetos (no PC dele)
| Projeto | Pasta | Papel |
|---|---|---|
| Mario Party Ultimate | `D:\UNIFOR\Clones Github\MarioPartyUltimate` | **a base**, onde se trabalha |
| Mario Party Trinity (recomp) | `D:\UNIFOR\Clones Github\mario-party-trinity-recomp` | **a referência**: interface e telas já resolvidas, para copiar |
| Trinity compilado | `...\mario-party-trinity-recomp\MarioPartyTrinityRecompiled-v0.2.37-windows-x64\MarioPartyTrinityRecompiled.exe` | para ver no jogo como o Trinity faz |

O Ultimate junta os três Mario Party de N64 (MP1, MP2, MP3) rodando sobre o MP3 recompilado. O Trinity faz o mesmo,
mas a configuração da partida acontece **dentro** do MP3 (telas do próprio jogo), com um visual mais acabado.

## O objetivo
Fundir: o Ultimate ganha o "menu dentro do MP3" ao estilo do Trinity. Diretriz do Anderson, palavra por palavra:

> "Deixe o mais proximo do trinity, pois o trinity está mais resolvido, mas com as opções do trinity + ultimate.
> Tente deixar o mais completo com mais opções possivel."

E: "Uma coisa que é importante é ver como é o estilo do trinity, pois a interface e o estilo dele já estão todos bem
definidos, e acredito que isso dá pra reaproveitar".

**Regra prática:** antes de inventar uma tela, procure como o Trinity faz (`mp3-patches/*.c`, `src/*.cpp`,
`docs/*.md` dele) e porte, trocando o prefixo `combined_` por `mpu_`. O código do Trinity é bem comentado e os docs
dele (`docs/decisions.md`, `docs/boards.md`) explicam o porquê de cada escolha.

## Onde estamos (01/01/2027)
- Fase 0 (documentação) e Fase 1 (lugar único das opções): **prontas**.
- Fase 2 (setup da partida dentro do MP3, botão "Party (in game)" na tela de título): **em andamento**.
  - Feito e testado no jogo: seleção de tabuleiros do Trinity (D6), liberar personagens e mapas (D9), página
    "Board Changes" com 6 abas (D7/D8), fantasias na tela de personagens (2f), fantasia por mapa.
  - **Próximo: 2h, escolha de minijogos** — veja `06-proximo-passo-2h.md`.

## Regras que não se quebram
Estão no `AGENTS.md` da raiz e detalhadas em `01-regras-e-preferencias.md`. A mais perigosa: **nunca `git add .`**
(ROMs na raiz).
