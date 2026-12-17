# EDITOR-06 — consolidação das abas e do menu Arquivo

Alteração de interface de 16/12/2026 no checkout `obj01-audit`. O editor continua usando a mesma folha, documento, objetos e histórico.

## Barra de ferramentas

A barra do editor passa a ter **Biblioteca, Arquivo, Texto, Semântica, Estrutura e Composição**. Biblioteca e Arquivo são acessos; as quatro especialidades são Texto, Semântica, Estrutura e Composição.

| Acesso anterior | Destino atual |
| --- | --- |
| Seções Narrativas | Aba e instrumentos dedicados retirados da barra; cabeçalhos, campos de contexto, menu do trecho e atalhos permanecem no texto |
| Matemática | Grupo Matemática em Composição |
| Fórmulas | Grupo Fórmulas e cartões em Composição |
| Tabelas | Grupo Tabelas em Composição |
| Linguística | Instrumentos e painel em Semântica |
| Vínculos | Instrumentos e painel em Semântica |

Composição reúne inserção e edição de equações, tabelas, figuras, fórmulas/cartões, biblioteca de fórmulas, variáveis, uso de fórmulas e organização dos objetos. Os grupos mantêm seus callbacks, seleção e formulários. As grelhas usam até três linhas para caber melhor na faixa; textos longos recebem reticências e ajuda pelo ponteiro.

Semântica reúne marcações, realces, comentários, consulta lexical, construções de significado, palavras repetidas, parágrafos longos, trechos marcados, elementos da história, planejamento do texto e referências. O painel lateral acompanha essa reunião. Estrutura conserva as ferramentas de parágrafos, alternativas, leitura e visibilidade.

O seletor antigo oculto e a busca de comandos também passam a oferecer somente as quatro especialidades atuais. Atalhos de criação/encerramento de seções e as ações dos cabeçalhos continuam disponíveis diretamente na folha.

## Arquivo sem opções duplicadas

O botão Arquivo do editor passa a abrigar o popover existente do documento. O botão separado “Organização, salvamento e recuperação” sai da barra. Não foi criado um segundo conjunto de ações.

Permanecem no Arquivo:

- Retomar trabalho e reabrir a versão salva da composição.
- Posição no manuscrito e acesso à unidade editorial associada.
- Organização do documento.
- Exportação do snapshot do documento, com HTML/TXT e relatório.
- Recuperação de escrita.
- Exclusão do documento atual.

Saem desse menu as ações globais de projeto — Novo, Abrir, Salvar, Salvar cópia e Áreas de recuperação — que conservam seus acessos na janela principal. Também saem as duplicatas de salvar/desfazer/refazer, parágrafos, movimentos de leitura, alternativas e lentes já disponíveis nos instrumentos de Texto/Estrutura ou no histórico comum.

Os controles reaproveitados mantêm as guardas, confirmações e operações originais. A abertura de formulários pelo Arquivo é adiada até o menu liberar a captura de entrada, com conferência de documento/projeto e vida do editor; isso evita consumir o primeiro clique do formulário. Widgets auxiliares vinculados a callbacks existentes são mantidos vivos sem aparecer no menu. O piloto isolado de objetos conserva seus próprios controles de salvamento e histórico quando não está incorporado à barra do editor.

## Espaço e preferências

Sessões anteriores são restauradas por equivalência: `narrative → text`, `math/formulas/tables → composition` e `linguistic/bindings → semantic`. O próximo registro da preferência usa o identificador atual. A mudança é de contexto de interface, sem migração dos documentos ou do banco autoral.

A faixa é ocultada por inteiro ao recolher instrumentos ou entrar em Foco. O painel Localizar fica fora do layout quando fechado, evitando a reserva de altura de um revealer sem transição. Abrir Localizar mantém a função e devolve a altura ao fechar. A largura da janela pode exigir rolagem horizontal da faixa, sem esconder definitivamente os instrumentos.

## Fontes e validação

Fontes de manutenção: `cpp/editor_specialty.hpp`, `cpp/writing_editor_chrome.cpp`, `cpp/writing_object_integration.cpp`, `cpp/object_native_ui.cpp`, `cpp/writing_specialty_restore.cpp`, `cpp/writing_narrative_sections.cpp` e `cpp/integrar_editor_visual.py`. Os overlays são regenerados pelo fluxo CMake existente.

As rotas dos testes gráficos foram atualizadas para as quatro abas. A validação da interface, da folha compartilhada e das preferências anteriores está registrada em [VALIDACAO-EDITOR-CONSOLIDACAO-06](../validacao/VALIDACAO-EDITOR-CONSOLIDACAO-06.md).
