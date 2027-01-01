# AGENTS.md — leia antes de qualquer coisa

Este repositório é o **Mario Party Ultimate** (recomp de N64 em C/C++) sendo fundido com o visual e as telas do
**Mario Party Trinity**. O trabalho começou com outro agente (Claude) e continua com você. Todo o contexto está em
`docs/handoff/`. **Leia nesta ordem antes de escrever código:**

1. `docs/handoff/00-LEIA-PRIMEIRO.md` — quem é o usuário, o objetivo, as regras que não se quebram
2. `docs/handoff/01-regras-e-preferencias.md` — como o Anderson quer que você trabalhe
3. `docs/handoff/02-build-e-teste.md` — como compilar, regerar e testar no jogo
4. `docs/handoff/03-arquitetura-tecnica.md` — recomp, patches, nativos, ganchos, endereços do MP3
5. `docs/handoff/04-fases-e-decisoes.md` — o que já foi feito (Fases 0, 1, 2) e todas as decisões D1–D13
6. `docs/handoff/05-erros-e-licoes.md` — erros já resolvidos; não repita
7. `docs/handoff/06-proximo-passo-2h.md` — **a tarefa seguinte**, com plano detalhado
8. `docs/handoff/07-pendencias.md` — tudo o que falta, em ordem
9. `docs/handoff/08-historico-da-conversa.md` — as mensagens do usuário, em ordem, para entender o porquê

A documentação visual (HTML com diagramas) está em `docs/fase0/`, `docs/fase1/` e `docs/fase2/`. O
`docs/fase2/fase2.html` tem a tabela de situação mais recente (linha "Retomar aqui").

## Regras que não se quebram
- **Nunca `git add .`** — há ROMs (`*.z64`) e zips na raiz. Nenhuma ROM em git, PR ou release. Adicione arquivo por arquivo.
- **Commit só quando o Anderson pedir.** Branch atual: `refactor/option-store`. Nada foi commitado ainda.
- **Documentação antes do código**: arquitetura, fluxos e diagramas em HTML, antes da primeira linha.
- **Separe as decisões dele das suas suposições.** Pergunte quando for decisão dele; explique antes de avançar.
- Se ele pedir para parar ("um instante", "preciso usar o PC"), pare na hora.
