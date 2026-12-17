# P5-D7 — recibo textual de recuperação no trabalhador

Data: 02/12/2026. Continuidade autorizada de D6 na branch `feature/inde-p5-single-file`. O reconhecimento de `.inde` permanece requisito dos próximos distribuíveis/instaladores, sem ativação na cópia de teste.

## Pendência tratada

Desfazer/refazer até o Documento já persistido pode dispensar outra escrita principal, mas ainda exigir a confirmação de uma revisão mais recente no journal de recuperação. D3–D6 ainda fazem a releitura completa do Documento e `DocumentRecoveryStore::acknowledge()` na interface, dentro de `poll_project_flush()`.

D7 leva esse I/O ao trabalhador. Depois de os escritores terminarem e a sessão textual estar limpa, a interface captura o pedido por valor. O trabalhador confere e confirma o recibo privado antes de preparar Comic, objetos e transporte. O progresso informa “Conferindo a recuperação do texto…”.

O fluxo legado `WritingWorkspace::flush_changes()` para pastas e outros chamadores mantém seu caminho anterior. Este corte não elimina todo acesso síncrono do aplicativo.

## Captura e propriedade

`prepare_project_recovery()` exige a preparação textual terminada e sem texto pendente. Só produz trabalho com Projeto, Documento, sessão de recuperação e revisão editada superior à revisão durável. Captura Projeto, Documento salvo esperado, sessão, época e revisões por valor, sem emprestar widgets ou serviços da janela.

`prepare_recovery_receipt()` devolve função e recibo separados. Cópias da função compartilham uma guarda atômica de execução única. A interface só lê o recibo depois da coleta da tarefa.

O trabalhador verifica a existência do banco principal, abre uma transação de leitura e confere o UUID nativo. Carrega o Documento completo com `SqliteWritingRepository::load_in_transaction()` e compara por `same_document_state()` incluindo timestamps. Texto igual com camadas autorais ou timestamps divergentes não basta.

Se os estados coincidem, a escrita pertence a `DocumentRecoveryStore::acknowledge()`. D7 não implementa SQL próprio para atualizar, resolver ou remover registros do journal. A releitura não grava o Documento principal nem migra seu schema. A recuperação posterior de journals interrompidos continua com os proprietários SQLite do preparo de transporte.

## Recepção e validade

`RecoveryBinding` identifica caminho/UUID do Projeto, Documento, sessão, época, revisão editada e revisão durável anterior. `receive_recovery_receipt()` só altera valores em memória quando todos esses campos ainda coincidem. Outra pasta com o mesmo UUID, outro Documento/sessão ou progresso diferente não pode receber o resultado.

| Resultado | Recepção |
| --- | --- |
| Não executado | Ignora sem alterar progresso ou aviso |
| Documento ausente ou estado diferente | Conserva progresso e aviso; não confirma o journal |
| Confirmação nativa concluída | Avança a revisão durável e limpa o aviso anterior |
| Falha auxiliar de leitura/confirmação | Conserva a revisão durável e informa a falha de recuperação |
| Vínculo antigo | Ignora integralmente |

A recepção não abre repositórios nem escreve arquivos. Depois da confirmação, a revisão durável em memória já mudou; receber novamente o mesmo recibo fica sem efeito. `finish_project_flush()` recebe o resultado após o término da tarefa, antes de liberar uma troca de Projeto.

Como no caminho anterior, a falha desse recibo é auxiliar: o texto principal já está persistido. Isso não declara salvos dados ainda em memória. Uma falha independente no preparo de transporte do journal continua podendo impedir a confirmação externa e preservar as áreas para análise.

## Cancelamento e publicação

Cancelar antes da fase não inicia a leitura/confirmação. Durante uma chamada nativa, a observação continua cooperativa nas fronteiras, sem interromper SQLite à força. Se o recibo privado já foi confirmado e a operação externa é cancelada depois, a interface ainda recebe esse progresso. O `.inde` anterior permanece intacto até outra confirmação.

O estágio é classificado como preparação. Uma falha não auxiliar nele não permite encerrar alegando preservação de um buffer não confirmado. Conservam-se as garantias dos proprietários, sem promessa nova de transação entre bancos, perda elétrica ou desfazer uma confirmação privada já concluída.

## Compatibilidade e limites

Permanecem INDE-P5-1, perfis integral/blocos, identidades, cotas, retenção, schema 37 do banco principal (`user_version=0`) e formato privado de recuperação. Fontes congeladas e obras reais não são editadas; não há migração destrutiva.

Ainda há captura/cópia GTK, inclusive do Documento esperado deste pedido; reconstrução, consultas para apresentação, liberação de valores antigos e renderização. Reabertura excepcional incerta, preferências fora das tarefas e fluxos legados mantêm seus percursos. Gestão de áreas, dependências externas, granularidade semântica, escala, Fase 5 e E3–E7 continuam abertos. Não se declara latência universal de 100 ms.

[Validação](../validacao/VALIDACAO-P5-D7.md). [Roteiro](../roteiros/ARQUIVO-UNICO-P5-D7.md).
