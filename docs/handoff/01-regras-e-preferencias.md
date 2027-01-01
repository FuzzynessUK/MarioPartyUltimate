# 01 — Regras e preferências do Anderson

## Git e arquivos
- **Nunca `git add .` / `git add -A`.** A raiz tem `Mario Party*.z64` e `.zip` (ROMs). ROM nenhuma em git, PR ou release.
- **Commit só quando ele pedir.** Branch: `refactor/option-store`. Até agora, nada commitado.
- Arquivos locais que não vão para o git (estão em `.git/info/exclude`): `build-local.cmd`, `build-jogo.cmd`,
  `recompile-jogo.cmd`, `recompile-jogo.log`, `build-local.log`, `src/build-fast/`.

## Como ele quer que você trabalhe
- **Documentação extensa antes de qualquer código**: arquitetura definida, HTMLs e diagramas (fluxos etc.), no nível
  dos HTMLs que já existem em `docs/fase0..2`. Para cada etapa nova, escreva/atualize o `docs/faseN/faseN.html` antes.
- **Não decida por ele.** Separe as decisões dele das suas suposições, e deixe valores não decididos fáceis de mudar
  ("não bati o martelo"). Quando for decisão dele, pergunte com opções claras e uma recomendada.
- **Explique antes de avançar**: ele não quer que algo seja aprovado/feito sem entender o que está acontecendo.
- Feedback **direto**, sem elogio genérico e sem enrolação. Execução concreta em vez de plano abstrato.
- **Não termine respostas com desafios ou perguntas provocativas** — ele já pediu para não fazer.
- Para material de estudo ele prefere visual e passo a passo; para este projeto, relatórios curtos e objetivos.
- Se ele disser "pare", "um instante", "preciso usar o PC": **pare imediatamente** e não mexa mais no PC.
- Avisos de permissão do sistema são dele para aprovar; não tente contorná-los.

## Estilo de código já usado no projeto
- Comentários em inglês, explicando o porquê, como no Trinity (frases completas, referência ao arquivo/decisão de origem).
- Prefixo `mpu_` para tudo o que é novo (o Trinity usa `combined_`).
- Cada número mágico do MP3 com um comentário do que é.
