# Validação focal — percursos e Projeção narrativa

Data: 2026-12-05. Checkout `obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Alterações anteriores preservadas. Somente Projetos fictícios. Rodada global adiada.

## Problema 1 — ordem de leitura e marcos do pai

O desenho anterior sempre usava cinco marcos, provenientes de um vetor geométrico fixo. O número de filhos e a ordem local não participavam da representação. A correção deriva um marco identificado por participação direta da composição interior do pai. A posição horizontal segue a ordem manual; nenhum neto é contado no percurso do avô. Zero filhos não cria marcos; filho único fica centralizado.

A interface oferece **Ordem dos filhos…** ao selecionar o pai, o equivalente no menu de contexto e **Ordem de leitura…** para a composição atualmente aberta. O editor permite indicar a posição de cada trecho, aplicar à prévia e salvar/cancelar. Usa a ordenação transacional já existente, com revisão e histórico de reversão. Não move blocos nem cria relações de sucessão. Os controles geométricos antigos foram preservados como perfil, claramente separados dos marcos reais.

O teste do modelo e a janela completa confirmaram sete filhos diretos e três netos: o pai teve sete marcos, com IDs e ordem iguais aos dos filhos. Cancelar preservou o banco; salvar alterou a ordem dos IDs no percurso. Também foram conferidos zero/um filho, recusa de revisão obsoleta, ausência de sucessão inventada e preservação da geometria do pai.

## Problema 2 — ambiente próprio e uso da projeção

A Projeção narrativa saiu do overlay e ganhou página própria em **Planejar → Plano narrativo**, com botão ao lado de **Planejamento visual**. O atalho do menu de contexto encaminha à mesma página/composição. Gráfico expansível, inspetor de 280 pixels com rolagem e seleção de composição. A navegação indica a página ativa.

Comparação com o HTML original `Gráfico-Projeção-Narrativa-V24.html`, SHA-256 `00bd6414be106795660e434fc5ad1e5a5ad50ba03948273ae475d8a755d7d6dc`: leitura do código e execução dos métodos de faixa, linha, inserção, divisão, união e exportação em VM JavaScript. Prompts, downloads e DOM foram substituídos por stubs; a aparência do HTML em navegador não foi avaliada nesta rodada. O `.sopa` exportado pelo código original passou pelo leitor e gravador nativos e foi decodificado para comparação estrutural integral, incluindo Unicode, câmera, campos adicionais, alças, símbolos e rótulos.

Refinamentos entregues: dois extremos ao criar traçado, inserir marco/divisor por clique, mover ponto/traçado/alças, nomes legíveis no gráfico, zoom que usa a largura atual, reduzir/panorama, desfazer/refazer desde a primeira edição, divisão reversível e união sem duplicar o extremo comum nem colapsar marcos próximos independentes. Vínculos incompatíveis entre extremos são recusados. **Traçado dos trechos** permite iniciar explicitamente uma projeção vazia a partir da composição.

O segundo salvamento antes falhava porque a referência observada do arquivo não era atualizada. Agora cada salvamento atualiza essa referência sem retirar a recusa de gravação concorrente. O usuário pode salvar, descartar e retomar o trabalho. Trocas de composição/Obra e fechamento/troca do Projeto protegem o rascunho. Vínculos a trechos são opcionais; retorno ao trecho confere se a participação ainda existe.

## Percurso gráfico final

`gtk-10`, janela principal real em Xvfb 1600 × 1200, backend X11, Cairo, perfil XDG isolado e `G_DEBUG=fatal-criticals`:

1. Conferir sete marcos, cancelar a prévia de ordem, aplicar nova ordem e conferir IDs no canvas e no SQLite.
2. Abrir o ambiente próprio; conferir área do gráfico, ampliar/panorama e desfazer a primeira alteração.
3. Editar e salvar duas vezes consecutivas.
4. Desfazer/refazer e arrastar marco diretamente.
5. Inserir marco no corpo de um traçado e divisor por clique.
6. Arrastar alça Bézier e traçado inteiro; conferir que os deslocamentos dos pontos permanecem iguais no arrasto do conjunto.
7. Dividir, desfazer/refazer, criar um traçado com dois extremos, retirar e desfazer.
8. Abrir e cancelar seletor; exportar `.sopa`, SVG e PNG; conferir pai, modalidade, formato e devolução do foco; reimportar e salvar o mesmo conteúdo.
9. Tentar trocar composição e fechar com rascunho; confirmar preservação, descartar e voltar ao trecho vinculado.
10. Encerrar normalmente, sem `CRITICAL` nem aviso de seletor sem pai.

Uma segunda execução reabriu o mesmo Projeto, sem regenerar a amostra. A ordem, os marcos e a projeção salva foram retomados pela interface; o arquivo não foi alterado pela abertura e o encerramento foi normal. Resultado em `gtk-10/resultado-reabertura.json`.

## Tentativas intermediárias e GTK

As tentativas foram preservadas. Houve ajustes no roteiro: abertura inicial na página correta, edição do texto do SpinButton em vez dos botões de incremento, arrasto fora da interseção com divisor e espera da colagem do caminho no seletor. O roteiro também evitou um segundo Enter depois da devolução do foco, que reabria a exportação.

Foram observados `gtk_widget_get_mapped` no encerramento e `gtk_box_remove` no cancelamento do seletor durante tentativas intermediárias. As sessões sob GDB não reproduziram esses diagnósticos de forma consistente e não forneceram uma pilha conclusiva para ambos. Foram corrigidos os ciclos de vida: observador desligado no unmap, callbacks do painel bloqueados antes da desmontagem e seletor mantido vivo até o idle após sua resposta, com foco explícito ao botão de origem. A execução final normal e a reabertura, ambas com críticas fatais, passaram sem esses diagnósticos. O aviso restante de xfwm4 corresponde ao renderizador llvmpipe do display virtual.

## Regressões, formato único e distribuição

- Cinco testes CTest focais aprovados: `inde_visual_planning_tests`, `inde_contextual_visual_tests`, `inde_contextual_modules_tests`, `inde_contextual_planning_tests` e `inde_planning_removal_tests` (15,23 s na execução final).
- Teste de transporte aprovado: converter o Projeto para `.inde` único, materializar/reabrir e comparar posições/IDs da ordem e bytes do `.sopa`.
- Código do HTML original executado e exportação interoperável aprovada pelo runner `check_projection_reference.py`.
- Principal e modelo compilados com os avisos exigidos tratados como erros.
- Candidato Linux: `build-nativo/distribuicao/INDE-linux-x86_64-planejamento-visual-20261205.tar.gz`, 144 arquivos. SHA-256 `b5a00654e320945ffa7ab8e1f19672bcdeece08a7a9ae46541d7e7bb4e542ff9`. Gate obrigatório de desktop/instalação aprovado.

A conferência extraída do candidato passou: 144 hashes internos conferidos, HOME/D-Bus privados, detecção de cofre ausente/presente e recurso incompleto, geração pelo binário instalado, retorno ao editor e reabertura. Os recibos e o manifesto ficam na pasta de evidências. Isso não representa instalação em outra máquina, qualificação de outro sistema operacional, aceite humano ou rodada global. Não houve acesso a GitHub/Cloudflare reais, publicação, commit ou modificação de Projetos autorais.

## Demonstração e continuidade

Execute `python3 scripts/demos/abrir-planejamento-percursos.py`. A amostra abre o INDE no pai “Sete pistas”, com sete filhos e três netos. O botão **Ordem dos filhos…** edita a ordem; **Projeção narrativa** abre a projeção fictícia da composição. Os dados persistem na pasta nova informada pelo launcher. Para gerar outra amostra, execute novamente; não reutilize a pasta existente como destino de geração.

Contrato: `docs/arquitetura/PLANEJAMENTO-PERCURSOS-PROJECAO.md`. Evidências: `evidencias-planejamento-visual-2026-12-05/`, em especial `gtk-10/resultado.json`, `gtk-10/resultado-reabertura.json`, capturas, `referencia-final/resultado.json`, logs e manifesto. Perfis e amostras derivadas ficam ignorados pelo Git.
