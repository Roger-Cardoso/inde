# P5-D5 — contexto e manifesto na preparação do arquivo único

Data: 02/12/2026. Continuidade local de P5-D4 na branch `feature/inde-p5-single-file`. O usuário autorizou prosseguir. O reconhecimento do `.inde` permanece requisito dos próximos distribuíveis/instaladores; não se registra esta cópia na sessão pessoal.

## Pendência tratada

D4 ainda chama `remember_context()` e, no Salvar explícito, `ProjectService::save()` dentro da preparação GTK. Esse caminho grava preferências, manifesto JSON, metadados do banco nativo e o cache de Recentes antes de entregar o trabalho ao trabalhador.

Este corte captura o contexto na interface e transfere essas gravações para a tarefa exclusiva. A captura mantém a mesma representação e a mesma validação de contexto. Os chamados posteriores de `remember_context()` que pertencem a uma transição já confirmada não repetem essa escrita; a seleção de um novo projeto em pasta também deixa a captura do projeto em arquivo para a preparação correspondente.

O cache individual de posição do Documento também deixa de ser gravado em `poll_project_flush()`. Seus dados são capturados pela Escrita e gravados, por valor, junto da preparação de recuperação/objetos no trabalhador. O temporizador legado de posição fica suspenso durante essa preparação e volta ao regime anterior ao liberá-la. A captura conserva a rolagem de restauração ainda pendente, em vez de substituir esse valor pelo ajuste visual ainda não aplicado. O cache de posição mantém sua política auxiliar de melhor esforço.

Não se move todo acesso a preferências do aplicativo. A rotina periódica fora das tarefas, as preferências de aparência e as ações manuais de espaços de trabalho conservam seus caminhos anteriores. Adoção, abertura dos serviços e reconstrução da interface também continuam separadas.

## Propriedade e recibos

`ProjectService::prepare_save()` captura o Projeto, o destino de Recentes e seu cache por valor, sem emprestar a sessão ou o serviço ativo ao trabalhador. As cópias do pedido compartilham uma reserva de execução única; repetir exige capturar um pedido novo. A função resultante usa os mesmos proprietários nativos de manifesto e banco; não abre outro ProjectService nem outro catálogo para simular um salvamento.

`ProjectSaveReceipt` identifica o caminho e o manifesto esperado e registra o manifesto cuja escrita JSON retornou sucesso. A confirmação subsequente do SQLite pode falhar. Por isso o recibo não equivale a uma transação atômica entre JSON e SQLite: permite reconhecer uma confirmação privada parcial sem mentir sobre a confirmação do arquivo externo.

Depois da publicação de conclusão da tarefa e da coleta da thread, `ProjectService::finish_save()` adota o manifesto em memória, sem I/O, somente se o caminho/identidade ainda correspondem ao projeto esperado. Recibos para outro projeto ou com outra identidade persistida são recusados. A coleta repetida do mesmo resultado é idempotente. Uma mudança inesperada do manifesto em memória também impede sua substituição.

`prepare_metadata()` recebe o grupo e os valores das preferências por valor e devolve uma função e um recibo separados. O trabalhador só executa funções de persistência com dados próprios; nenhum widget ou callback GTK cruza essa fronteira. A interface só consulta os recibos após a tarefa estar concluída e coletada.

## Preferências e falhas auxiliares

A gravação de contexto continua usando a função proprietária de preferências: reserva não bloqueante, releitura sob reserva, fusão somente das chaves fornecidas, substituição consistente e conferência. Outros grupos, projetos e chaves desconhecidas são conservados. Um arquivo ilegível permanece intacto.

O estado de supressão de avisos desse leitor passa a ser atômico na cópia de compilação. Os parsers/arquivos continuam locais a cada chamada. Isso permite leituras da interface enquanto o trabalhador grava sem compartilhar aquele booleano desprotegido. Não se apresenta o teste concorrente normal como uma execução com ThreadSanitizer.

Como no caminho anterior, uma falha nas preferências auxiliares não impede salvar o conteúdo autoral. O recibo registra a falha e a confirmação bem-sucedida apresenta um aviso de contexto não salvo. Se a captura/validação do contexto falhar na interface, o contexto anterior é conservado, o aviso fica registrado e o salvamento do projeto pode prosseguir.

## Cancelamento e publicação

| Fronteira | Resultado |
| --- | --- |
| Cancelamento antes da fase de metadados | Não inicia suas gravações |
| Preferências já gravadas, cancelamento antes do manifesto | Contexto auxiliar pode permanecer salvo; arquivo de projeto anterior conservado |
| Escrita privada do manifesto já iniciada | Termina/retorna conforme os proprietários nativos antes de observar o cancelamento; não se interrompe SQLite à força |
| JSON confirmado, sincronização SQLite falha | Recibo parcial é adotado em memória; editor permanece aberto; arquivo externo anterior conservado; nova tentativa sincroniza o banco |
| Metadados privados confirmados, cancelamento posterior do `.inde` | Recibo privado é adotado; o cancelamento não desfaz preferências/manifesto já gravados; arquivo externo anterior conservado |
| Falha de preferências, conteúdo confirmado | Salvamento do arquivo pode concluir com aviso auxiliar |
| Operação sem atualização de data | Grava apenas o contexto; não solicita confirmação do manifesto nem força uma nova revisão do projeto |

A fase tem progresso próprio: “Guardando o contexto e as informações do projeto…”. Uma falha autoral nessa etapa é classificada como falha de preparação, inclusive quando há pedido de saída: não se oferece encerrar alegando preservação de dados possivelmente só em memória.

Comic e objetos continuam em suas etapas exclusivas depois dos metadados. A conferência/publicação do `.inde` só começa após esses proprietários retornarem. O limite irreversível de publicação do arquivo permanece o dos cortes anteriores.

## Compatibilidade e alcance

Permanecem INDE-P5-1, perfis integral/blocos, limites, identidades e políticas de retenção. O banco nativo continua no schema 37, identificado pelo migrador e pela tabela `schema_migrations`; seu `PRAGMA user_version` não é convertido para 37. As fontes congeladas são preservadas; as APIs e a correção do leitor são aplicadas à cópia ativa por adições/patches determinísticos.

As garantias do manifesto continuam sendo as dos proprietários nativos existentes. Não há promessa nova de atomicidade JSON/SQLite, proteção contra perda elétrica ou alteração do protocolo de recuperação. A área privada e os estados posteriores não são descartados em erro.

Persistem captura/cópia dos valores GTK, recibos textuais raros, adoção/reabertura dos serviços, renderização e preferências fora da preparação. A reabertura excepcional da mesma sessão incerta também permanece separada. Granularidade semântica, dependências externas, gestão das áreas preservadas, escala e E3–E7 continuam abertos; não se declara conclusão da Fase 5 ou latência universal de 100 ms.

[Validação](../validacao/VALIDACAO-P5-D5.md). [Roteiro](../roteiros/ARQUIVO-UNICO-P5-D5.md).
