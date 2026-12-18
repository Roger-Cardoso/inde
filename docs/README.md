# Documentação do INDE

- [Guias](guias/) para instalar, abrir e diagnosticar o aplicativo.
- [Roteiros](roteiros/) para experimentar GTK, Comic, catálogo, importação e publicação.
- [Arquitetura](arquitetura/) com contratos, decisões de integração e otimização.
- [Validação](validacao/) com os resultados registrados e o escopo de cada entrega.

## Distribuição e portabilidade

- [Direção futura: mesmo executável no Windows e Linux, interface no navegador e backup opcional](arquitetura/DIRECAO-PORTATIL-WEB-E-BACKUP.md). Registro da discussão e plano por etapas; transição ainda não implementada.
- [Reparos e validação de segurança e compatibilidade Linux — 17/12/2026](validacao/SEGURANCA-E-COMPATIBILIDADE-LINUX-2026-12-17.md). Trabalho sobre a distribuição nativa atual.
- [Como escolher e testar o candidato Linux](guias/TESTAR-CANDIDATO-LINUX.md), com perfil fictício e sem instalação global.

## Editor integrado

- [EDITOR-06: abas consolidadas e Arquivo sem duplicatas](arquitetura/EDITOR-CONSOLIDACAO-06.md), [validação](validacao/VALIDACAO-EDITOR-CONSOLIDACAO-06.md).

- [INL-01: comandos in-line no popup da folha](arquitetura/COMANDOS-INLINE-POPUP-01.md), [validação](validacao/VALIDACAO-COMANDOS-INLINE-POPUP-01.md).

- [PREV-03: vocabulário offline e vínculos navegáveis](arquitetura/PREVISOES-VOCABULARIO-VINCULOS-03.md), [validação](validacao/VALIDACAO-PREVISOES-VOCABULARIO-VINCULOS-03.md).

- [EDITOR-02: seções e reordenação em todas as especialidades](arquitetura/EDITOR-VISTAS-COMPARTILHADAS-02.md), [roteiro](roteiros/EDITOR-VISTAS-COMPARTILHADAS-02.md) e [validação](validacao/VALIDACAO-EDITOR-VISTAS-COMPARTILHADAS-02.md).
- [Faixa de instrumentos e temas — EDITOR-01](arquitetura/EDITOR-FAIXA-E-TEMAS-01.md), [roteiro](roteiros/EDITOR-FAIXA-E-TEMAS-01.md), [validação](validacao/VALIDACAO-EDITOR-FAIXA-E-TEMAS-01.md).

## Fase 5 antecipada — arquivo de projeto

- [SN-08: posições independentes e reordenação interna de seções](arquitetura/SECOES-NARRATIVAS-SN-08-POSICOES.md), [validação](validacao/VALIDACAO-SECOES-SN-08-POSICOES.md).
- [SN-07: vazio próprio ao mover o último bloco da seção](arquitetura/SECOES-NARRATIVAS-SN-07-RESERVA-VAZIA.md), [roteiro](roteiros/SECOES-NARRATIVAS-SN-07.md), [validação](validacao/VALIDACAO-SECOES-SN-07-RESERVA-VAZIA.md).
- [SN-06: pais sem prosa e escrita nos cabeçalhos vazios](arquitetura/SECOES-NARRATIVAS-SN-06-CABECALHOS.md), [roteiro](roteiros/SECOES-NARRATIVAS-SN-06.md), [validação](validacao/VALIDACAO-SECOES-SN-06-CABECALHOS.md).
- [SN-05: Alt+↓ permite deixar a seção no fim do documento](arquitetura/SECOES-NARRATIVAS-SN-05-LIMITE-FINAL.md), [roteiro](roteiros/SECOES-NARRATIVAS-SN-05.md), [validação](validacao/VALIDACAO-SECOES-SN-05-LIMITE-FINAL.md).
- [SN-04: movimento após remover subseções, foco e árvore direta](arquitetura/SECOES-NARRATIVAS-SN-04-CORRECOES.md), [roteiro](roteiros/SECOES-NARRATIVAS-SN-04.md), [validação](validacao/VALIDACAO-SECOES-SN-04-CORRECOES.md).
- [Cabeçalhos compactos e herança por edição](arquitetura/SECOES-NARRATIVAS-SN-01-COMPACTO.md), [validação](validacao/VALIDACAO-SECOES-SN-01-COMPACTO.md).
- [Fluxo de Seções Narrativas pela escrita](arquitetura/SECOES-NARRATIVAS-SN-01-ESCRITA.md), [validação](validacao/VALIDACAO-SECOES-SN-01-ESCRITA.md).
- [Correção visual da SN-01: cabeçalhos, árvore e contexto na folha](arquitetura/SECOES-NARRATIVAS-SN-01-VISUAL.md).
- [Seções Narrativas SN-01: contexto livre permanente na folha nativa](arquitetura/SECOES-NARRATIVAS-SN-01.md), [roteiro](roteiros/SECOES-NARRATIVAS-SN-01.md), [validação](validacao/VALIDACAO-SECOES-SN-01.md).
- [P5-D9: arquivo único como único salvamento, importação preservada e áreas de recuperação](arquitetura/ARQUIVO-UNICO-P5-D9.md), [roteiro](roteiros/ARQUIVO-UNICO-P5-D9.md), [validação](validacao/VALIDACAO-P5-D9.md).
- [P5-D8: consolidação gráfica do arquivo único e Comic](arquitetura/ARQUIVO-UNICO-P5-D8.md), [roteiro](roteiros/ARQUIVO-UNICO-P5-D8.md), [validação](validacao/VALIDACAO-P5-D8.md).
- [Bateria final de 50 testes gráficos do arquivo único — 10/12/2026](validacao/evidencias-p5-d9/gtk-entrega/resultado.md). [Registro anterior](validacao/testes-graficos-inde-50/resultado.md).
- [P5-D7: recibo textual de recuperação no trabalhador](arquitetura/ARQUIVO-UNICO-P5-D7.md), [roteiro](roteiros/ARQUIVO-UNICO-P5-D7.md), [validação](validacao/VALIDACAO-P5-D7.md).
- [P5-D6: carregamento nativo preparado e restauração validada antes da publicação](arquitetura/ARQUIVO-UNICO-P5-D6.md), [roteiro](roteiros/ARQUIVO-UNICO-P5-D6.md), [validação](validacao/VALIDACAO-P5-D6.md).
- [P5-D5: contexto e manifesto no trabalhador](arquitetura/ARQUIVO-UNICO-P5-D5.md), [roteiro](roteiros/ARQUIVO-UNICO-P5-D5.md), [validação](validacao/VALIDACAO-P5-D5.md).
- [P5-D4: preparação de Comic no trabalhador do arquivo](arquitetura/ARQUIVO-UNICO-P5-D4.md), [roteiro](roteiros/ARQUIVO-UNICO-P5-D4.md), [validação e pendência GTK](validacao/VALIDACAO-P5-D4.md).
- [Rigor para próximos distribuíveis e instaladores](arquitetura/REQUISITOS-DISTRIBUICAO.md); sem ativação na cópia de teste.
- [Integração .inde com o desktop Linux](arquitetura/ARQUIVO-UNICO-P5-DESKTOP.md), [ativação e instalação](guias/ARQUIVOS-INDE-NO-LINUX.md), [validação](validacao/VALIDACAO-P5-DESKTOP.md).
- [P5-D3: preparação nativa, escritores e objetos](arquitetura/ARQUIVO-UNICO-P5-D3.md), [demonstração](roteiros/ARQUIVO-UNICO-P5-D3.md), [validação](validacao/VALIDACAO-P5-D3.md).
- [P5-D2: lote combinado de abertura, criação, cópias e histórico](arquitetura/ARQUIVO-UNICO-P5-D2.md), [demonstração](roteiros/ARQUIVO-UNICO-P5-D2.md), [validação](validacao/VALIDACAO-P5-D2.md).
- [P5-D1: confirmação em segundo plano, cancelamento e saída](arquitetura/ARQUIVO-UNICO-P5-D1.md), [demonstração](roteiros/ARQUIVO-UNICO-P5-D1.md), [validação](validacao/VALIDACAO-P5-D1.md).

D1 sucede o aceite informado do teste C. Os manifestos A–D3 representam as revisões históricas identificadas em suas validações; não são manifestos dos arquivos modificados pelo corte de desktop.

- [P5-C: confirmação e histórico por blocos](arquitetura/ARQUIVO-UNICO-P5-C.md), [demonstração e comparação](roteiros/ARQUIVO-UNICO-P5-C.md), [validação](validacao/VALIDACAO-P5-C.md).

P5-C conserva os arquivos anteriores no perfil original; novos arquivos nativos usam blocos. Os manifestos A e B abaixo correspondem às revisões históricas identificadas nos respectivos relatórios.

- [P5-B: abertura, confirmação e recuperação no editor nativo](arquitetura/ARQUIVO-UNICO-P5-B.md).
- [Experimentar a integração nativa](roteiros/ARQUIVO-UNICO-P5-B.md) e [validação P5-B](validacao/VALIDACAO-P5-B.md).

O corte B acrescenta o uso opt-in do arquivo único no aplicativo, conservando os projetos em pasta. P5-A abaixo descreve a fundação anterior; seu manifesto de fontes corresponde àquela revisão, não aos arquivos modificados por P5-B.

- [Arquivo único P5-A: estados, alterações e restauração](arquitetura/ARQUIVO-UNICO-P5-A.md).
- [Demonstração no INDE nativo e comandos de conferência](roteiros/ARQUIVO-UNICO-P5-A.md).
- [Validação e limites do primeiro corte](validacao/VALIDACAO-P5-A.md).

Antecipado por autorização do usuário em 2026-11-26. A fundação A foi seguida pelo corte nativo B acima; as pendências de maturidade e granularidade do armazenamento continuam registradas.

## Núcleo experimental de objetos

- [Objetos e equações no INDE nativo](../tools/obj01-pilot/NATIVO.md), [integração na Escrita](arquitetura/OBJ-01-ESCRITA-INTEGRADA.md) e [validação da integração](validacao/VALIDACAO-OBJ-01-ESCRITA-INTEGRADA.md): entrada pelo documento real, motor compartilhado e limites de integração.

- [Linhas e colunas recuperáveis](../tools/obj01-pilot/ESTRUTURA-TABELAS.md), [contrato](arquitetura/ESTRUTURA-TABELAS-OBJ-01.md) e [validação](validacao/VALIDACAO-OBJ-01-ESTRUTURA-TABELAS.md).
- [Tabelas visuais](../tools/obj01-pilot/TABELAS.md), [contrato](arquitetura/TABELAS-VISUAIS-OBJ-01.md) e [validação](validacao/VALIDACAO-OBJ-01-TABELAS-VISUAIS.md).
- [Compor e remover objetos](../tools/obj01-pilot/COMPOSICAO.md), [contrato](arquitetura/COMPOSICAO-REMOCAO-OBJ-01.md) e [validação](validacao/VALIDACAO-OBJ-01-COMPOSICAO-EDICAO.md).
- [Hub de fórmulas — cinco caminhos](../tools/obj01-pilot/HUB.md), [contrato](arquitetura/HUB-FORMULAS-OBJ-01.md) e [validação](validacao/VALIDACAO-OBJ-01-HUB.md).

- [Texto por cartões preenchíveis](../tools/obj01-pilot/CARTOES.md), [contrato](arquitetura/CARTOES-FORMULAS-OBJ-01.md) e [validação](validacao/VALIDACAO-OBJ-01-CARTOES.md).

A prioridade é governada pela reconciliação abaixo. Após autorização expressa, **P2-A foi implementado como piloto isolado de texto/PNG**, com demonstração local e persistência própria. P2-B acrescentou tabela e histórico vivo em perfil separado. P2-C acrescenta recuperação do trabalho composto ainda não salvo, reordenação de grupos pelo motor textual e instrumentos mínimos. Após aprovação da proposta de Fórmula, P2-D acrescentou cálculo numérico comum ao documento e às células, variáveis e alterações explícitas em cadeia. P2-D2 acrescentou texto editável ao redor dos resultados, condições textuais e comandos de uso único com valor atual na fonte. A edição livre dos parágrafos de origem e a integração com o publicador principal seguem pendentes; a Fase 2 inteira não está concluída.

- [Texto misto e comando consumível — P2-D2](../tools/obj01-pilot/P2D2.md).
- [Contrato do refinamento](arquitetura/FORMULAS-TEXTO-OBJ-01.md) e [validação P2-D2](validacao/VALIDACAO-OBJ-01-P2D2.md).
- [Fórmulas no documento e nas células — P2-D](../tools/obj01-pilot/P2D.md).
- [Contrato de Fórmula](arquitetura/FORMULAS-OBJ-01.md) e [validação P2-D](validacao/VALIDACAO-OBJ-01-P2D.md).
- [Abrir e experimentar P2-C — recuperação e ordem textual](../tools/obj01-pilot/P2C.md).
- [Implementação P2-C](arquitetura/P2C-DOCUMENTO-COMPOSTO-OBJ-01.md) e [validação](validacao/VALIDACAO-OBJ-01-P2C.md).
- [Comentários em outra instalação Linux: candidato e conferência local](guias/SERVICOS-CLOUDFLARE-NO-LINUX.md).
- [Publicação de composição por objetos: contrato e privacidade](arquitetura/PUBLICACAO-COMPOSICAO-OBJETOS.md).
- [Validação e demo de publicação composta](validacao/VALIDACAO-PUBLICACAO-OBJETOS-2026-12-04.md).
- [Validação do gerenciador no pacote extraído](validacao/VALIDACAO-PORTABILIDADE-SERVICOS-2026-12-04.md).
- [Abrir e experimentar P2-B — tabela e desfazer/refazer](../tools/obj01-pilot/P2B.md).
- [Validação de P2-B](validacao/VALIDACAO-OBJ-01-P2B.md).
- [Abrir e experimentar P2-A](../tools/obj01-pilot/README.md).
- [Implementação e limites de P2-A](arquitetura/P2A-DOCUMENTO-COMPOSTO-OBJ-01.md).
- [Validação e demonstração de P2-A](validacao/VALIDACAO-OBJ-01-P2A.md).

- [Reconciliação, matriz de situação e fechamento contratual da Fase 1](arquitetura/RECONCILIACAO-OBJ-01.md).
- [Contrato mínimo de conteúdo e autoria composta](arquitetura/CONTRATO-DOCUMENTO-COMPOSTO-OBJ-01.md).
- [Primeiro experimento autoral e aceitação P01–P14](arquitetura/PILOTO-DOCUMENTO-COMPOSTO-OBJ-01.md).
- [Validação da reconciliação](validacao/VALIDACAO-OBJ-01-RECONCILIACAO.md).

- [Fundação OBJ-01 e comandos](arquitetura/INDE-OBJ-01.md).
- [Auditoria aprofundada das bases](arquitetura/INVENTARIO-OBJ-01.md).
- [Ponte somente de leitura do Documento](arquitetura/ADAPTADOR-DOCUMENTO-OBJ-01.md).
- [Validação da ponte de leitura](validacao/VALIDACAO-OBJ-01-LEITURA.md).

- [Ponte somente de leitura da Composição persistida](arquitetura/ADAPTADOR-COMPOSICAO-OBJ-01.md).
- [Validação da ponte da Composição](validacao/VALIDACAO-OBJ-01-COMPOSICAO.md).

- [Planos imutáveis de alterações e intenção explícita](arquitetura/PLANO-ALTERACOES-OBJ-01.md).
- [Validação dos planos](validacao/VALIDACAO-OBJ-01-PLANOS.md).

- [Sessões de aplicação e histórico em memória](arquitetura/SESSOES-OBJ-01.md).
- [Validação das sessões](validacao/VALIDACAO-OBJ-01-SESSOES.md).

- [Protocolo de salvamento e recovery em laboratório](arquitetura/SALVAMENTO-RECOVERY-OBJ-01.md).
- [Validação de save/recovery](validacao/VALIDACAO-OBJ-01-SALVAMENTO.md).

- [Armazenamento durável de checkpoints em laboratório](arquitetura/ARMAZENAMENTO-RECOVERY-OBJ-01.md).
- [Validação do armazenamento](validacao/VALIDACAO-OBJ-01-ARMAZENAMENTO.md).

- [Conexão e publicação GitHub nativas](arquitetura/PUBLICACAO-GITHUB-NATIVA.md), [cadastro da App](guias/CADASTRO-GITHUB-APP-INDE.md) e [validação focal](validacao/VALIDACAO-GITHUB-NATIVO-2026-12-04.md).

- [Ordem de leitura, percursos e Projeção narrativa](arquitetura/PLANEJAMENTO-PERCURSOS-PROJECAO.md), [validação e demo](validacao/VALIDACAO-PLANEJAMENTO-VISUAL-2026-12-05.md).

- [Arrasto dos marcos na face do trecho e simplificação do overlay](validacao/VALIDACAO-MARCOS-NA-FACE-2026-12-05.md).
- [Publicação de novel e comic na mesma Obra](arquitetura/PUBLICACAO-NOVEL-COMIC.md), [diagnóstico dos endereços e validação](validacao/VALIDACAO-SITES-MISTOS-2026-12-05.md) e [matriz dos 50 testes](validacao/MATRIZ-SITES-50-2026-12-05.md).
- [Mapas internos obrigatórios e tradução semântica para o leitor](arquitetura/CARTOGRAFIA-INTERNA-E-LEITURA-SEMANTICA.md) e [validação focal](validacao/VALIDACAO-MAPAS-SEMANTICA-2026-12-05.md).

## EDITOR-03 — composição e organizações

- [Arquitetura e limites](arquitetura/EDITOR-COMPOSICAO-03.md)
- [Roteiro de teste](roteiros/EDITOR-COMPOSICAO-03.md)
- [Validação](validacao/VALIDACAO-EDITOR-COMPOSICAO-03.md)

## EDITOR-04 — marcações, identidades e ajuda contextual

- [Arquitetura e limites](arquitetura/EDITOR-MARCACOES-04.md)
- [Roteiro de teste nativo](roteiros/EDITOR-MARCACOES-04.md)
- [Validação e entrega](validacao/VALIDACAO-EDITOR-MARCACOES-04.md)

## EDITOR-05 — fluidez e continuidade da folha

- [Contratos e otimizações](arquitetura/EDITOR-PERFORMANCE-05.md)
- [Roteiro de teste](roteiros/EDITOR-PERFORMANCE-05.md)
- [Validação e entrega](validacao/VALIDACAO-EDITOR-PERFORMANCE-05.md)
