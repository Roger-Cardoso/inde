# Validação INL-01 — comandos in-line e popup compartilhado

16/12/2026, America/Bahia. Checkout `obj01-audit`, branch `feature/inde-p5-single-file`. **Implementação e validação locais aprovadas.** Aplicativo compilado em Release; a compilação final dos alvos pertinentes retornou `no work to do`. Sem commit, push, execução remota de CI ou montagem de um novo instalador.

Diagnóstico e funcionamento: [INL-01](../arquitetura/COMANDOS-INLINE-POPUP-01.md).

## Varredura e reprodução da falha

A inspeção acompanhou o caminho do buffer canônico, foco, eventos de teclado, parser, candidatos, catálogo de modelos, busca de entidades, popover e transações de inserção. A causa principal era o foco exigido em `editor_`, oculto pela folha de `ObjectTextProjection`; o popover e seu controlador de teclas continuavam ligados à superfície antiga.

Foi preservado um executável anterior às alterações para uma reprodução em Xvfb. O mesmo gerador de fixture forneceu um documento com cinco modelos válidos. Digitar `@no` em seu parágrafo visível não abriu sugestões de comandos. A [reprodução anterior](evidencias-comandos-inline-popup-01/antes/resultado.json) registra a falha esperada; [captura](evidencias-comandos-inline-popup-01/antes/00-falha-reproduzida.png) e [recibo dos widgets](evidencias-comandos-inline-popup-01/antes/00-falha-reproduzida.json). Esse teste de diagnóstico encerra o processo descartável após registrar a falha; não é uma validação de encerramento normal do executável anterior.

Também foram corrigidos reconhecimento depois de delimitadores de abertura, comparação NFC/casefold dos modelos, seletores de tipo em maiúsculas, reserva excessiva de `@inde`, substituição de gatilho parcial no formulário e perda do rascunho de modelo inválido. Os fluxos de busca, prévia, associação e histórico foram reutilizados.

## Testes do núcleo

O [CTest](evidencias-comandos-inline-popup-01/ctest.log) passou em cinco alvos:

- `inde_inline_popup_tests`: **24 verificações**, com serviços reais e fixtures locais.
- `inde_editor_toolbar_tests`: contratos existentes de comandos, Unicode, codecs e edição.
- `inde_editor_interaction_tests`: consultas e operações explícitas de elementos da história.
- `inde_text_prediction_tests`: comportamento do motor de previsões.
- `inde_text_prediction_vocabulary_tests`: integração e isolamento das fontes de vocabulário/vínculos.

O teste novo cobre prefixos sobrepostos e equivalentes em Unicode, caixa, Unicode decomposto, offsets após emoji e parêntese, e-mail, token vazio/longo, seletor desconhecido, filtro de categoria, alias na busca existente, nome iniciado por `inde`, substituição literal, undo/refazer, inserção sem vínculo e associação explícita. Modelos não atravessam documentos; consultas de entidades não atravessam projetos.

## Comandos na interface real

A [bateria gráfica final](evidencias-comandos-inline-popup-01/gtk-comandos/resultado.json) passou em **34 verificações**, com teclado/mouse reais, perfis XDG isolados e dois arquivos `.inde` sintéticos. O teste rola a folha até os controles quando necessário e escolhe o modo da prévia pelo teclado; não injeta seleções ou respostas no estado do aplicativo.

Cobertura:

- Popup reconhecido no parágrafo, foco conservado e prioridade dos comandos sobre previsões.
- Cursor no meio do gatilho, Esc persistente, escolha por setas/Tab e clique.
- Aceitação em uma operação própria de desfazer/refazer.
- Gatilho após parêntese e em maiúsculas; prefixo mais longo; conteúdo acentuado e modelo multilinha.
- Comandos disponíveis com previsões linguísticas desligadas; filtro `@PERSONAGEM:`.
- Prévia sem mutação, cancelamento sem inserção, inserção de nome e de resumo pelo fluxo existente.
- Seletor desconhecido com diagnóstico; e-mail sem disparo indevido.
- Modelo inválido conservando o rascunho e explicando a falha; correção e salvamento pelo gerenciador real.
- Modelo recém-criado reconhecido imediatamente no popup.
- Escolha explícita de nome com vínculo e abertura da ficha no Planejamento.
- Troca de documento descartando opções antigas; isolamento de modelos e entidades entre documentos/projetos.
- Encerramento normal, texto reaberto exatamente como digitado, uma associação explícita esperada e integridade SQLite/chaves estrangeiras válidas.
- Nenhuma escolha de comando gravada no aprendizado linguístico; ausência de falhas GTK inesperadas.

A leitura independente do banco reaberto confirmou os **seis modelos** do documento e o conteúdo exato `Saudação do usuário.` do modelo criado na interface: [conferência de persistência](evidencias-comandos-inline-popup-01/gtk-comandos/modelos-reabertos.json).

Capturas: [popup no parágrafo](evidencias-comandos-inline-popup-01/gtk-comandos/01-comandos-popup.png), [prévia do projeto](evidencias-comandos-inline-popup-01/gtk-comandos/02-previa-projeto.png), [diagnóstico de seletor](evidencias-comandos-inline-popup-01/gtk-comandos/03-diagnostico.png) e [nome vinculado](evidencias-comandos-inline-popup-01/gtk-comandos/04-nome-vinculado.png).

## Regressão das previsões

A bateria de previsões passou nas **20 verificações anteriores**, incluindo foco, setas, Tab, clique, Esc, seleção, undo/refazer, próxima palavra, expressão portuguesa, preferências, aprendizado/limpeza, salvamento e reabertura íntegra. [Resultado](evidencias-comandos-inline-popup-01/gtk-previsoes/resultado.json).

Os testes mantiveram erros críticos GTK fatais e recusaram qualquer aviso GTK inesperado. O ambiente emitiu o diagnóstico Compose conhecido `Can't handle >16bit keyvals`, já documentado em PREV-02. Os logs de serviços auxiliares do desktop/Xvfb são separados dos processos INDE; não se afirma log global vazio nem validação de todos os IMEs.

## Reprodução e limites

```sh
cmake --build build-nativo --parallel 2 --target inde inde_inline_popup_tests inde_text_prediction_tests inde_text_prediction_vocabulary_tests inde_editor_toolbar_tests inde_editor_interaction_tests
ctest --test-dir build-nativo -R '^(inde_inline_popup_tests|inde_editor_(toolbar|interaction)_tests|inde_text_prediction(_vocabulary)?_tests)$' --output-on-failure
xvfb-run -a -s '-screen 0 1600x1200x24' dbus-run-session -- python3 tests/project_file/test_native_inline_popup.py /tmp/inde-inline-gui-new
xvfb-run -a -s '-screen 0 1600x1200x24' dbus-run-session -- python3 tests/project_file/test_native_text_prediction.py /tmp/inde-prediction-regression-new
```

Os diretórios gráficos devem ser novos. A integração foi incluída no workflow P5, cuja execução remota não ocorreu nesta sessão. Os hashes das evidências estão no [manifesto](evidencias-comandos-inline-popup-01/manifest.json). Nenhum projeto autoral foi usado nos testes. O suporte desta entrega é a folha canônica; permanecem as guardas para composição IME e visibilidades/alternativas filtradas descritas no contrato.
