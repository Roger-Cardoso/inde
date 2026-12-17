# Checkpoint — percursos e Projeção narrativa

Entrega focal concluída em 2026-12-05. Checkout `/home/roger/Documents/Projects/GitHub/INDE/obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Preservar todas as alterações anteriores, inclusive as não rastreadas. Sem commit/push/publicação. Rodada global permanece adiada.

## Pedido e resultado

1. Percursos não devem inventar cinco marcos. Agora um marco identificado por participação direta da composição interior, na ordem local de leitura. Zero/um/sete casos verificados; netos não entram no avô. Editor **Ordem dos filhos…** no pai/contexto e **Ordem de leitura…** na composição, com prévia, posição manual, salvar/cancelar e revisão otimista. Usa `contextual_participations.position`; não cria sucessão/dependências nem move blocos. As cinco alturas antigas são apenas perfil geométrico interpolado e estão nomeadas como controles, não marcos.
2. Projeção em página própria no Plano narrativo, botão ao lado do Planejamento visual e atalho contextual encaminhado à mesma página. Gráfico expansível, inspetor de 280 px, composição escolhida, criação de traçado com extremos, inserção de marco/divisor por clique, arrasto de marco/traçado/alças, zoom, desfazer/refazer, dividir/unir, importação/exportação e vínculo opcional. Segundo salvamento corrigido. Proteção de rascunho em trocas de composição/Obra e no fechamento/troca do Projeto. O desenho continua independente da ordem depois de criado; **Traçado dos trechos** faz uma inicialização explícita em projeção vazia.

## Fonte e implementação

HTML original preservado: `/home/roger/Documents/Projects/Cronoline/WEB/Gráfico-Projeção-Narrativa-V24.html`, SHA-256 `00bd6414be106795660e434fc5ad1e5a5ad50ba03948273ae475d8a755d7d6dc`. Leitura e execução dos métodos de modelo via VM JS com DOM/prompts/downloads stubados. Formato original exportado → codec nativo → comparação estrutural aprovada. Não houve avaliação do render HTML no navegador.

- `cpp/integrar_planejamento_visual.py`: hooks sobre a cópia ativa da base; chamado por `otimizar_base.py` com dependência CMake. Não editar `build-nativo/inde-source` diretamente nem a fonte congelada.
- `cpp/base_additions/include/inde/application/contextual_routes.hpp`: derivação dos marcos dos filhos.
- `cpp/contextual_reading_order.cpp`: editor de ordem manual com persistência no serviço existente.
- `cpp/contextual_cronoline.cpp` e `cpp/base_additions/include/inde/ui/narrative_projection_workspace.hpp`: painel e ambiente próprio, estado/seleção/contexto e seletores.
- `cpp/cronoline.*`: codec `.sopa`, recusa concorrente e união com deduplicação só do extremo comum; vínculos conflitantes são recusados e marcos próximos independentes preservados.
- `cpp/main_window_comic.cpp`: guarda compartilhada de mudança do Projeto consulta a projeção pendente; nome antigo da função foi preservado.
- `cpp/visual_planning_smoke.cpp`: observador de desenvolvimento na janela principal, via `--visual-planning-studio PROJETO OBSERVACAO`; desligado no unmap. Não participa da abertura normal.

## Evidência técnica

- Cinco CTest focais aprovados: visual_planning, contextual_visual, contextual_modules, contextual_planning, planning_removal; log final de 15,23 s.
- `tests/test_visual_planning.py`: conversão/reabertura em `.inde` único preserva IDs/posições e bytes do `.sopa`.
- `tests/project_file/check_projection_reference.py` + `.mjs`: métodos originais do V24 e codec interoperável.
- `gtk-10`: roteiro completo em Xvfb 1600x1200, X11/Cairo, perfil isolado, críticas fatais. Salvar duas vezes, editar/desfazer/refazer, drag de ponto/curva/linha, criar/dividir/retirar, seletores pai/modal/foco/export sopa-SVG-PNG/import, rascunho protegido, retorno ao trecho e saída normal. Reabertura do mesmo Projeto sem regenerar passou, com saída normal.
- Tentativas anteriores preservadas. Houve críticas GTK intermediárias e ajustes no roteiro. Foram aplicados bloqueio de callbacks ao desmontar, retenção do seletor até idle com foco explícito e desligamento do observador no unmap. GDB não forneceu pilha conclusiva para ambos os avisos; passe final normal e reabertura sem CRITICAL. Não ampliar a conclusão para a rodada global.
- Gate obrigatório de instalação e conferência do pacote extraído aprovados, HOME/D-Bus privados, 144 hashes, binário instalado real. Isso não é instalação em outra máquina/OS nem aceite humano.

## Artefatos e uso

Candidato vigente desta tarefa: `build-nativo/distribuicao/INDE-linux-x86_64-planejamento-visual-20261205.tar.gz`, SHA-256 `b5a00654e320945ffa7ab8e1f19672bcdeece08a7a9ae46541d7e7bb4e542ff9`. Candidatos anteriores preservados.

Demo: `python3 scripts/demos/abrir-planejamento-percursos.py` cria pasta nova e abre Projeto fictício no aplicativo real. Sete filhos e três netos, projeção já preenchida. Os perfis e a amostra derivada ficam ignorados pelo Git. Não abrir/provar em Projetos autorais sem autorização específica.

Relatório: `docs/validacao/VALIDACAO-PLANEJAMENTO-VISUAL-2026-12-05.md`. Contrato: `docs/arquitetura/PLANEJAMENTO-PERCURSOS-PROJECAO.md`. Evidências e manifesto: `docs/validacao/evidencias-planejamento-visual-2026-12-05/`. Não houve acesso a serviços GitHub/Cloudflare reais nesta tarefa.

Se houver nova rodada, usar comandos gráficos com aprovação pontual fora do sandbox; manter a rodada global adiada até instrução do usuário. Não inferir publicação de fontes, release ou aceite humano deste checkpoint.
