# INL-01 — comandos in-line no popup da folha de texto

Implementação local de 16/12/2026 no checkout `obj01-audit`. Reutiliza a apresentação, os atalhos e a validação de contexto do popup de [previsões](PREVISOES-VOCABULARIO-VINCULOS-03.md), preservando os serviços e os fluxos de comandos existentes.

## Resultado da varredura

| Causa identificada | Efeito anterior | Correção |
| --- | --- | --- |
| `schedule_inline_suggestions` e `refresh_inline_suggestions` exigiam foco em `editor_` | O buffer canônico recebia o texto, mas o foco estava em `ObjectTextProjection`; a consulta era abandonada | Provedor de comandos ligado ao popup de cada parágrafo visível |
| O popover antigo era filho do editor oculto e usava suas coordenadas | A apresentação não acompanhava o cursor da folha atual | Mesmo popover das previsões, ancorado ao cursor visível e ao contêiner de parágrafo |
| O controlador de teclas dos comandos estava apenas no editor antigo | A navegação das sugestões não chegava à folha | Setas, Tab e Esc passam pelo controlador já usado pelas previsões |
| O token era separado somente por espaços e comparado literalmente | `(@nota`, `@NOT` ou a variante Unicode de uma palavra-chave podiam falhar | Reconhecimento após delimitadores de abertura e comparação NFC/casefold dos modelos, conservando texto e grafia do cadastro |
| `project_inline_query` reservava qualquer nome iniciado por `@inde` | Nomes como `@independência` eram excluídos da busca de entidades | Reserva restrita a `@inde` e `@inde:` |
| O formulário de modelos substituía o gatilho somente quando ele já estava completo | Escolher um modelo compatível com um gatilho parcial podia deixar o gatilho junto ao texto inserido | O formulário também usa a lista de candidatos compatíveis |
| Erro de validação no cadastro não retinha o formulário | O rascunho de um modelo inválido era perdido, dificultando corrigir um comando que não funcionava | Mensagem no próprio formulário e conservação dos campos para nova tentativa |

As previsões linguísticas já recusavam gatilhos `@` de propósito; remover essa proteção não resolveria o fluxo dos comandos. A integração consulta primeiro as ações explícitas e só segue para o motor de linguagem quando não há comando reconhecido.

A ausência de modelos em um documento não é uma falha do parser: os modelos são cadastros do próprio documento. O novo popup oferece acesso ao gerenciador e informa ausência de resultados ou seletor desconhecido, em vez de falhar silenciosamente.

## Uso

- Digite um prefixo e parte da palavra-chave de um modelo cadastrado, como `@not` ou `#sau`. O prefixo pode ser personalizado; o exemplo pressupõe esse modelo no documento.
- Para elementos da história, use `@nome`, `@personagem:termo`, `@local:termo`, `@acontecimento:termo`, `@informacao:termo`, `@informação:termo` ou `@entidade:termo`. A busca existente também considera nomes alternativos e resumos.
- **↑/↓** escolhem, **Tab** ou clique ativam a opção, **Esc** dispensa. O foco permanece no parágrafo. Enter mantém a função de inserir um novo parágrafo.
- Um texto pronto substitui o gatilho digitado por seu conteúdo literal, em uma operação de desfazer/refazer. Modelos multilinha usam a transação canônica e atualizam os parágrafos da folha.
- Escolher uma entidade abre a prévia existente. Nela, o usuário decide entre nome, resumo, nome com vínculo ou resumo associado à ficha. Cancelar conserva o comando e o texto.
- **Gerenciar textos prontos…** abre o cadastro existente. Um modelo salvo passa a ser reconhecido no mesmo documento. **Ctrl+Shift+K** continua abrindo o formulário de ações no texto; `@inde` oferece acesso a essa ajuda pelo popup.

Comandos funcionam mesmo com as previsões linguísticas desligadas. A ativação de um comando não alimenta o aprendizado do modelo de linguagem.

## Reutilização e contexto

O adaptador `writing_inline_popup.cpp` chama `inline_candidates`, `inline_project_entities`, `project_inline_query`, `preview_project_inline`, `replace_selection` e `apply_edit_transaction`. Não cria um segundo mecanismo de persistência, execução de scripts, associação de entidades ou histórico.

A consulta é limitada ao trecho anterior ao cursor e aos catálogos atuais. O prefixo mais longo continua tendo precedência, por exemplo `@@` sobre `@`. O `@` no meio de um endereço como `autor@exemplo.com` não dispara a busca de elementos do Projeto. Um cursor no meio do token, uma seleção ativa, composição IME ou um contexto de edição indisponível impede a oferta/aplicação.

Antes de ativar uma opção, o popup confere seu recibo. O adaptador revalida projeto, documento, época, revisão, seleção e texto exato do gatilho. A prévia mantém sua validação dos dados da entidade antes de confirmar. Os callbacks que abrem formulários ou reconstruem o parágrafo rodam após o sinal de clique, com guarda de vida do editor.

Os modelos continuam pertencendo ao documento; entidades e aliases são consultados no projeto aberto. Trocar de documento ou projeto descarta as opções anteriores. Tudo funciona com SQLite e cadastros locais.

## Fontes e limites

- `cpp/inline_popup_query.*`: adaptação do reconhecimento de tokens, reutilizando o parser existente.
- `cpp/text_popup_actions.hpp` e `cpp/text_prediction_popup.*`: ações explícitas no mesmo popup das previsões.
- `cpp/writing_inline_popup.cpp` e `cpp/writing_object_integration.cpp`: ligação aos parágrafos e aos fluxos existentes.
- `cpp/integrar_editor_visual.py` e `cpp/integrar_gtk.py`: transformações e overlays reproduzíveis do parser, formulário e prévia.
- `cpp/inline_popup_tests.cpp` e `tests/project_file/test_native_inline_popup.py`: testes do núcleo e da interface real.

A lista mantém até oito modelos compatíveis e seis entidades por consulta. Refine o termo para encontrar outros elementos. Esta entrega cobre a folha canônica de texto; perfis de visibilidade/alternativas filtradas continuam respeitando a guarda de edição já adotada pelo popup. Não há execução automática ao digitar o gatilho.

Resultados e capturas: [validação INL-01](../validacao/VALIDACAO-COMANDOS-INLINE-POPUP-01.md).
