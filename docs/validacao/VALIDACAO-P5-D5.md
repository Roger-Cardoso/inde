# Validação P5-D5 — contexto e manifesto

Data: 02/12/2026. Branch `feature/inde-p5-single-file`, base integrada anterior `e357e11` mais os cortes locais desktop/D4. Implementação local, sem commit/push e sem execução remota da CI. [Contrato](../arquitetura/ARQUIVO-UNICO-P5-D5.md) e [roteiro](../roteiros/ARQUIVO-UNICO-P5-D5.md).

## Resultados locais

| Conjunto | Resultado |
| --- | --- |
| Aplicativo, bridge, núcleo e testes nativos afetados | Compilação GCC/Release concluída |
| Regressões de arquivo/transporte/sessões/tarefa/objetos/recuperação/Comic e metadados | **11/11 testes CTest aprovados**, 30,62 s |
| Novo teste `inde_project_file_metadata_tests`, incluído nessa rodada | **40 verificações internas aprovadas** |
| Alvo obrigatório `inde_distribution_checks` | **2/2 aprovados**, 4,54 s |
| Regressão nativa anterior de Comic | **39 verificações aprovadas** |
| Sintaxe do gerador e do driver gráfico ampliado | `py_compile` concluído |

As verificações internas do novo teste não são somadas aos 11 testes CTest como testes independentes. A primeira execução antecipada do componente aprovou 37 verificações; a versão final foi ampliada com guarda de execução única e recusa de recibo para outra pasta com o mesmo UUID. A rodada CTest final usa o alvo normal CMake, não o executável antecipado de sondagem.

A compilação inicial foi interrompida pela conexão do ambiente, com objetos intermediários preservados. A retomada incremental concluiu as compilações e o link. Os logs inicial e final ficam separados nas evidências; a interrupção não é apresentada como diagnóstico de falha de C++ nem como compilação inicial bem-sucedida. O rótulo da etapa foi recompilado em seguida com linguagem de interface orientada ao usuário.

## Provas do novo teste nativo

`inde_project_file_metadata_tests` cria projetos e perfis temporários próprios e usa os proprietários reais. A rodada final verifica:

- captura de valores de preferências sem emprestar o mapa do chamador;
- execução do pedido depois de o serviço de origem fechar, sem acessar o serviço ativo;
- igualdade dos metadados JSON/SQLite após confirmação;
- preservação de outros grupos, projetos e chaves desconhecidas das preferências;
- Recentes apontando para o arquivo escolhido, não para a área privada;
- cancelamento antes da escrita dos metadados, sem gravações ou recibo autoral;
- cancelamento depois da confirmação privada e antes da publicação do `.inde`, com adoção posterior do recibo;
- ausência de mutação do serviço em memória pelo trabalhador;
- coleta idempotente do recibo e publicação posterior dos metadados preservados;
- reabertura do `.inde` com JSON/SQLite coerentes;
- schema 37 conferido pelo migrador proprietário, com `user_version=0` do banco nativo conservado;
- falha real por reserva SQLite entre a escrita do manifesto JSON e a sincronização do banco;
- adoção do recibo parcial, preservação do arquivo externo e nova tentativa que completa a sincronização;
- bloqueio de preferências tratado como falha auxiliar, sem impedir a confirmação do conteúdo;
- operação sem atualização de data conservando o manifesto e os bytes do arquivo anterior;
- recusa de repetir o mesmo pedido nativo, mesmo por uma cópia da função;
- recusa de recibos com identidade persistida errada, de outra pasta com o mesmo UUID ou de outro projeto ativo;
- leitura/gravação concorrente de preferências sem perda de valores completos ou chaves desconhecidas;
- arquivo de preferências ilegível conservado byte a byte, com falha auxiliar registrada e operação não fatal.

O teste de concorrência normal não equivale a ThreadSanitizer do módulo. A falha entre JSON e SQLite é uma reserva real seguida do timeout do proprietário; não é um ensaio de perda elétrica nem interrupção de todos os sistemas de arquivos.

## Percurso de interface: implementação e limite da prova

O aplicativo compilado passa a capturar o contexto na interface e executar as gravações pelo trabalhador. Recebe o manifesto confirmado/parcial depois da coleta da thread. A etapa tem progresso próprio, falha de preparação mantém o editor aberto e falhas auxiliares de contexto são informadas sem bloquear o conteúdo.

A revisão também encontrou o cache individual de cursor/rolagem em `poll_project_flush()`. Essa escrita foi retirada da interface: a Escrita captura seus valores e os envia à preparação no trabalhador. O temporizador legado é suspenso nessa preparação, sua liberação é feita pelo mesmo encerramento de preparação e a captura respeita uma rolagem de restauração ainda pendente. O cache mantém o comportamento auxiliar de melhor esforço anterior.

Esses percursos de widgets foram compilados e revisados, mas não foram aprovados por nova interação gráfica local. O bloqueio de display/sockets documentado em D4 permanece. Não se repetiu a tentativa impossível nem se declarou aprovada a suíte gráfica geral de 103 casos.

O driver gráfico de preparação foi ampliado com a fase de metadados, responsividade e cancelamento com teclado/mouse reais. A CI compila o novo alvo nativo e está preparada para executar o driver com display virtual; essa execução remota ainda não ocorreu. A aprovação gráfica do corte permanece pendente.

## Preservação e pendências

As fontes congeladas schema 37 (758 arquivos) e schema 28 (641 arquivos) foram novamente conferidas. O código novo do proprietário é uma adição à cópia ativa e as alterações do leitor/continuidade são patches determinísticos; os arquivos congelados não foram editados. Não há migração de obra real, mudança do envelope/perfil/cotas ou descarte de áreas/histórico. Main conserva sua alteração preexistente em `Preparar-ponte.sh`.

O reconhecimento do `.inde` continua sendo rigor dos próximos distribuíveis/instaladores; nenhuma associação foi ativada na sessão pessoal. O gate de distribuição usa somente prefixos e perfis temporários.

Persistem captura/cópia GTK, adoção/reabertura dos serviços, renderização, preferências fora da preparação, o recibo textual raro e a reabertura excepcional da sessão incerta. A Fase 5, a granularidade semântica, escala, gestão de áreas e E3–E7 continuam abertos. Os limites do corte não são promovidos a maturidade global.

Logs, hashes de fontes e resultado da conferência das bases: [evidencias-p5-d5](evidencias-p5-d5/).
