# P5-D4 — preparação de Comic no trabalhador do arquivo único

Data: 02/12/2026. Continuidade em `feature/inde-p5-single-file`, sobre a fundação D3 (`e357e11`) e a integração de desktop local. O usuário pediu a próxima implementação das pendências do `.inde` e definiu a integração de arquivo como requisito dos próximos distribuíveis, sem ativação na sessão de teste.

## Pendência escolhida

D3 ainda chama o salvamento síncrono de Comic na preparação do arquivo único. Validar o livro, conferir recursos, abrir o banco, esperar uma reserva SQLite e confirmar o histórico podem bloquear a interface antes da captura do `.inde`. Este corte retira essas operações dessa etapa GTK. Preferências/manifesto, captura de valores, adoção e renderização continuam separados e não são declarados assíncronos.

## Propriedade da operação

A interface captura os valores dos controles de Comic e uma cópia do livro, usando o catálogo atual para conferir a Obra vinculada. O serviço proprietário entrega uma função que contém somente o Projeto por valor, o livro por valor e a revisão esperada. Ela não captura o serviço de publicação, o ProjectService ativo, widgets ou callbacks da interface.

No trabalhador, a mesma implementação proprietária usada por `Service::save` valida o livro/recursos, confere identidade e versão do banco Comic, inicia a transação, confere a revisão esperada, grava conteúdo/histórico e devolve o livro confirmado. Não há novo esquema ou segundo motor de persistência. A área privada do arquivo permanece a origem dessa escrita; só depois se confirma o arquivo externo.

Um recibo separado recebe o resultado. A interface não o lê enquanto o trabalhador estiver ativo. Depois da publicação release/acquire de conclusão e da coleta da thread por ConfirmationTask, a interface adota a revisão confirmada, atualiza a assinatura de salvo e apresenta os dados. Nenhum resultado é aplicado ao widget pelo trabalhador.

Uma preparação pendente bloqueia troca, reset, salvamento síncrono concorrente e nova preparação do Comic. A edição do projeto permanece pausada pelo coordenador do arquivo único. Os históricos de edição de Comic são conservados; receber o recibo não reinicializa o histórico.

## Cancelamento, falha e retomada

| Fronteira | Comportamento |
| --- | --- |
| Comic sem alterações | Não solicita transação nem produz nova revisão |
| Cancelamento antes de iniciar a gravação de Comic | Rascunho permanece na interface; banco privado e `.inde` anteriores conservados |
| Cancelamento durante a transação privada já iniciada | Não interrompe SQLite à força; a transação termina antes de observar o cancelamento do arquivo |
| Comic privado confirmado, `.inde` cancelado depois | Recibo é adotado; a revisão privada não é gravada de novo na tentativa seguinte; o arquivo externo anterior permanece |
| Conflito de revisão, validação ou falha antes do recibo | Rascunho preservado; a preparação é liberada; não há publicação do `.inde` nem resolução automática do conflito |
| Falha da preparação durante pedido de saída | Mantém o editor aberto; não oferece encerramento que alegue preservar dados possivelmente só em memória |
| Confirmação normal do `.inde` | O transporte inclui o banco Comic confirmado e seu histórico |

O progresso apresenta a fase “Conferindo e confirmando o comic…”. A classificação de falha da preparação inclui Comic e objetos, além da espera inicial. Ao liberar os recibos, um erro na apresentação de Comic não impede a liberação da preparação dos objetos.

A proteção de fechar/trocar um projeto em arquivo único agora admite um Comic alterado que esteja disponível para preparação. A gravação passa pelo coordenador antes de executar a transição. Operações ainda abertas, seletores, pré-edição e tarefas continuam impedindo a passagem. Projetos antigos em pasta conservam seu percurso síncrono e suas proteções anteriores. A reabertura excepcional da mesma sessão incerta continua sendo um percurso separado.

## Limites preservados

O arquivo externo continua INDE-P5-1, nos mesmos perfis e cotas; o banco canônico mantém o schema 37 e Comic mantém seu schema privado 1. Não há migração de obras reais, limpeza de áreas/histórico, alteração em main ou ativação da associação de arquivo na sessão pessoal.

Capturar/copiar o livro ainda custa trabalho na interface, proporcional aos seus recursos. Preferências, manifesto, recibos textuais raros, atualização das fontes de Comic, adoção e renderização continuam com etapas na interface. Não se promete cancelamento instantâneo de uma transação SQLite nem latência universal de 100 ms.

As pendências seguintes do percurso D continuam sendo preferências/manifesto e a adoção/captura nativa, conforme medição e contrato próprio. Granularidade semântica, inventário de dependências externas, escala de acervos e gestão de áreas preservadas continuam abertos; E3–E7 não foram retomados por este corte.

[Validação](../validacao/VALIDACAO-P5-D4.md). [Requisito de distribuição](REQUISITOS-DISTRIBUICAO.md).
