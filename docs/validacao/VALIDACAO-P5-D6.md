# Validação P5-D6 — carregamento nativo preparado

Data: 02/12/2026. Branch `feature/inde-p5-single-file`, base `e357e11` e cortes locais desktop/D4/D5. Sem commit/push e sem execução remota da CI. [Contrato](../arquitetura/ARQUIVO-UNICO-P5-D6.md). [Roteiro](../roteiros/ARQUIVO-UNICO-P5-D6.md).

## Resultados locais

| Conjunto | Resultado |
| --- | --- |
| Aplicativo, bridge, núcleo e testes afetados | Compilação GCC 15.2 / Release concluída |
| Regressões nativas de arquivo, transporte, sessão, tarefa, objetos, recuperação, Comic, metadados e abertura | **12/12 testes CTest aprovados**, 46,79 s |
| Novo alvo `inde_project_file_open_tests`, incluído na rodada CTest | **50 verificações internas aprovadas** |
| Regressão de metadados, incluída na mesma rodada | **40 verificações internas aprovadas** |
| Alvo obrigatório `inde_distribution_checks` | **2/2 testes aprovados**, 4,57 s |
| Regressão nativa anterior de Comic | **39 verificações aprovadas** |
| Fontes congeladas schema 37 / schema 28 | **758 / 641 arquivos conferidos**, respectivamente |
| Sintaxe do gerador e do driver gráfico ampliado | `py_compile` concluído |
| Revisão de espaços em branco | `git diff --check` aprovado |

As verificações internas dos novos componentes não são somadas novamente aos 12 testes CTest como testes independentes. A sondagem antecipada aprovou 50 verificações; a rodada final acima recompilou e executou o alvo normal do CMake com as mesmas 50 verificações. Seu stdout está preservado no log detalhado do CTest.

A compilação inicial parou após a desconexão do ambiente, com os objetos intermediários preservados. Depois de o usuário restabelecer o acesso, a retomada incremental concluiu os alvos, inclusive o link do aplicativo. O log interrompido e o log final ficam separados: a interrupção de transporte não é apresentada como uma compilação inicial bem-sucedida nem como um erro de C++. A rodada de distribuição foi executada depois da conclusão do aplicativo e do bridge, com prefixos e perfis temporários.

## Cobertura do novo teste nativo

`inde_project_file_open_tests` cria somente projetos, arquivos e perfis temporários. Usa o proprietário nativo, o transporte em blocos e a tarefa reais. Verifica:

- preparação sem alterar o serviço ativo;
- valores utilizáveis depois de o proprietário temporário desaparecer;
- preparação movível, não copiável, com leitura de objeto movido e consumo repetido recusados;
- adoção sem reabrir a área privada, que é renomeada temporariamente antes da recepção;
- limpeza do contexto antigo de Planejamento e ausência de nova gravação de Recentes na adoção;
- catálogo e estrutura preparados conservados;
- serviços de Escrita e catálogo funcionando no receptor após a adoção, inclusive criação de novos dados;
- Recentes apontando para o arquivo externo, inclusive após salvar pelo serviço adotado;
- schema 37 e `user_version=0` do banco canônico conservados;
- ciclo editorial com chaves estrangeiras válidas recusado pela validação nativa;
- falha real por reserva SQLite/timeout preservando o serviço anterior e admitindo nova tentativa;
- recusa do vínculo para outra área com o mesmo UUID e para outro projeto;
- abertura com carregamento nativo depois da fronteira já selada de publicação da área, sem reabrir cancelamento;
- restauração de estado inválido recusada antes de publicar revisão, conservando cabeça, histórico, bytes do arquivo e área atual;
- preservação da área isolada produzida na restauração que falhou;
- cancelamento antes da carga nativa e depois da carga, antes da publicação, sem manter um candidato adotável;
- restauração válida entregando outra área preparada, conservando as revisões posteriores e sem adotar o domínio no serviço ativo pelo trabalhador;
- adoção posterior coerente de catálogo/estrutura/Escrita;
- restauração do mesmo estado sem nova preparação ou revisão duplicada;
- editar, salvar, terminar a sessão e reabrir o `.inde` depois da retomada, conservando o conteúdo.

As verificações internas não são contadas novamente como testes CTest independentes. O teste normal concorrente não equivale a ThreadSanitizer. A reserva SQLite é real e usa o timeout do proprietário; não simula perda elétrica.

## Interface e limite da prova

Criar, abrir/trocar, continuar em cópia do estado atual e retomar um estado recebem o domínio preparado. A interface confere caminho/UUID antes de desmontar os espaços antigos. Estes são desmontados enquanto os serviços antigos ainda estão vinculados; a sessão preparada é adotada depois, no mesmo objeto de serviço. A validação nativa da restauração ocorre antes da publicação no arquivo.

O driver `tests/project_file/test_native_operations.py` foi ampliado com observação da nova fase, continuidade do loop em abrir/criar/copiar/trocar, permanência do cabeçalho anterior durante a preparação, cancelamento da retomada antes da publicação, cancelamento desabilitado depois da publicação e saída pendente durante o carregamento. A CI foi preparada para compilar o alvo nativo e executar esse driver com Xvfb.

**O percurso gráfico local continua pendente.** Na retomada após a desconexão, `xdpyinfo` confirmou que o display `:0` continua inacessível; `xvfb-run` não está disponível. O teste de widgets de Comic foi recompilado, mas não executado nessa condição. Não se abriu uma sessão gráfica de teste nem se atribuiu aprovação ao driver ampliado. A CI remota também não foi executada neste corte. O teste nativo não demonstra, sozinho, ausência de pausas na construção/renderização dos widgets.

## Preservação e trabalho restante

Fontes congeladas schema 37 e schema 28 permanecem conferidas. Não foram alteradas obras reais nem executadas migrações destrutivas. Main conserva a modificação preexistente em `Preparar-ponte.sh`. Nenhuma associação `.inde` foi registrada na sessão pessoal; o requisito para futuros distribuíveis/instaladores é conservado.

Permanecem captura GTK, recibos textuais raros, destruição/reconstrução de espaços e consultas de apresentação, renderização e preferências fora das tarefas. A reabertura excepcional da sessão incerta e as pastas legadas conservam os percursos anteriores. Gestão de áreas preservadas, dependências externas, granularidade semântica, escala, Fase 5 e E3–E7 continuam abertos.

Logs, hashes de fontes e conferência das bases ficam em [evidencias-p5-d6](evidencias-p5-d6/).
