# Validação PREV-03 — vocabulário offline e vínculos no texto

16/12/2026, America/Bahia. Checkout `obj01-audit`, branch `feature/inde-p5-single-file`. Implementação e compilação locais. Não houve commit, push, publicação nem montagem de um novo instalador. Os testes usaram projetos e perfis XDG descartáveis.

**Resultado: implementação e validação locais aprovadas.** Quatro alvos CTest, três testes Python e as duas baterias gráficas passaram.

Contrato: [PREV-03](../arquitetura/PREVISOES-VOCABULARIO-VINCULOS-03.md).

## Integração com dicionário, entidades e sistema de tempo

O aplicativo completo, o motor, o diagnóstico e o novo teste de vocabulário foram compilados em Release. O CTest passou nos quatro alvos pertinentes: motor de previsões, vocabulário/vínculos, editor semântico e seções narrativas. O teste novo executou **38 verificações** usando serviços reais, SQLite e calendários do INDE.

Cobertura: grafia original do dicionário, palavra com hífen, habilitação/desabilitação e remoção de palavra, nome canônico, apelido composto, nomes após aspas/parênteses, mais de 100 entidades, mês/dia/unidade/eixo/referência temporal, reconhecimento ortográfico no popup, atualização após renomear e remover alias, recusa de snapshot obsoleto, recusa de banco com UUID divergente e isolamento entre dois projetos.

O aprendizado de sugestões gerais foi conferido por UUID. Candidatos dos cadastros não entram na tabela de escolhas. Consultas sem UUID não gravam aprendizado. Registros antigos globais não são usados, e a limpeza explícita remove dados antigos e dados com escopo. O dicionário pessoal do perfil continua deliberadamente disponível no mesmo perfil: sua abrangência é explicitada na preferência e no contrato, sem copiar termos de projetos para ele.

Os três testes Python do modelo geral também passaram: arquivo distribuído/créditos/hash, deduplicação antes da divisão treino/teste e tokenização Unicode. O modelo geral não foi substituído nesta entrega.

## Links e tooltips na Escrita

A nova bateria gráfica usa teclado e mouse reais em Xvfb e acompanha widgets do aplicativo. Não injeta transações na janela. Cria dois arquivos `.inde` por meio dos serviços/CLI existentes e utiliza um perfil isolado.

As **30 verificações gráficas** cobrem:

- Tooltip do trecho com nome atual, resumo e papel do vínculo.
- Clique simples permanecendo na escrita; Ctrl+clique abrindo a ficha no Planejamento.
- Alt+Enter pelo teclado e retorno ao documento de origem.
- Lista de escolha quando duas entidades estão vinculadas ao mesmo intervalo; abertura da ficha escolhida.
- Identificação e inserção de palavra pessoal, nome de entidade, apelido composto e mês próprio.
- Desfazer aceitação e ausência de duplicação no prefixo composto.
- Inclusão de `LumiZéfiro` pelo gerenciador real de dicionários, com atualização imediata do popup.
- Preferências independentes para as três fontes e desativação de nomes do projeto.
- Segundo projeto sem nomes, apelidos ou meses exclusivos do primeiro.
- Salvamento e reabertura com texto exato, vínculo original preservado e ausência de formatação autoral criada pelo sublinhado derivado.
- Integridade SQLite `ok`, nenhuma violação de chaves estrangeiras e encerramento normal de ambos os processos.

Âncoras ambíguas, anotações arquivadas e nomes sem vínculo não foram transformados em links nos testes do núcleo. Referências explícitas legadas e vínculos sobrepostos também foram conferidos.

## Regressão do popup e do salvamento

A bateria anterior passou em **20 verificações gráficas**: foco, seleção de candidato, Tab e clique, undo/refazer, Esc, recusa no meio de palavra, previsão da próxima palavra e expressão portuguesa, controles, aprendizado/limpeza, desativação, texto salvo e integridade do arquivo reaberto.

A lista verifica mudanças do vocabulário enquanto está visível e se atualiza após alterações/salvamento automático. O temporizador só permanece ativo durante a consulta ou a exibição; não há monitor periódico ocioso por parágrafo.

Os testes deixam erros críticos GTK fatais e recusam qualquer aviso GTK inesperado. O ambiente continua emitindo o diagnóstico conhecido `Can't handle >16bit keyvals` nas regras Compose, já registrado na validação PREV-02. Não se afirma ausência absoluta de avisos do sistema ou validação de todos os motores IME. Os serviços auxiliares do desktop podem registrar encerramento do barramento/X11 após o término do Xvfb; isso é separado dos logs dos processos INDE.

## Evidências

Resultados: [30 verificações da integração](evidencias-previsoes-vocabulario-03/gtk-vocabulario-vinculos/resultado.json), [20 verificações de regressão](evidencias-previsoes-vocabulario-03/gtk-regressao/resultado.json), [CTest](evidencias-previsoes-vocabulario-03/ctest.log) e [manifesto de arquivos/hashes](evidencias-previsoes-vocabulario-03/manifest.json).

Os logs selecionados, recibos dos widgets e capturas ficam em [evidencias-previsoes-vocabulario-03](evidencias-previsoes-vocabulario-03/). A captura do tooltip mostra o texto apresentado pelo GTK; a captura de Planejamento mostra a ficha aberta; a de vínculos múltiplos mostra a escolha de entidade.

## Reprodução

```sh
cmake --build build-nativo --parallel 2 --target inde inde_text_prediction_tests inde_text_prediction_vocabulary_tests inde_text_prediction_probe
ctest --test-dir build-nativo -R '^(inde_text_prediction(_vocabulary)?_tests|inde_editor_semantic_tests|inde_narrative_sections_tests)$' --output-on-failure
python3 -m unittest discover -s tests/project_file -p test_prediction_model.py -v
xvfb-run -a -s '-screen 0 1600x1200x24' dbus-run-session -- python3 tests/project_file/test_native_prediction_vocabulary_links.py /tmp/inde-vocabulary-ui-new
xvfb-run -a -s '-screen 0 1600x1200x24' dbus-run-session -- python3 tests/project_file/test_native_text_prediction.py /tmp/inde-prediction-regression-new
```

Cada diretório de teste gráfico deve ser novo. O workflow P5 foi atualizado para compilar/executar o teste e a bateria nova, mas não foi executado remotamente nesta sessão. Não houve validação de um novo pacote instalado. O escopo lexical é o projeto inteiro; prioridade por obra, cena ou calendário vigente continua fora desta entrega.
