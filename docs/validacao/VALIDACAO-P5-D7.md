# Validação P5-D7 — recibo textual de recuperação

Data: 02/12/2026. Branch `feature/inde-p5-single-file`, base `e357e11` mais cortes locais desktop/D4–D6. Sem commit/push e sem execução remota da CI. [Contrato](../arquitetura/ARQUIVO-UNICO-P5-D7.md). [Roteiro](../roteiros/ARQUIVO-UNICO-P5-D7.md).

## Resultados locais

| Conjunto | Resultado |
| --- | --- |
| Aplicativo, bridge e testes afetados | Compilação GCC 15.2 / Release concluída |
| Regressões nativas de arquivo, transporte, sessão, tarefa, objetos, recuperação, Comic, metadados e abertura | **13/13 testes CTest aprovados**, 47,00 s |
| Novo alvo `inde_project_file_recovery_tests`, incluído nessa rodada | **48 verificações internas aprovadas** |
| Alvo obrigatório `inde_distribution_checks` | **2/2 testes aprovados**, 4,90 s |
| Fontes congeladas schema 37 / schema 28 | **758 / 641 arquivos conferidos**, respectivamente |
| Gerador de integração | `py_compile` aprovado |
| Espaços em branco | `git diff --check` aprovado |

As 48 verificações internas não são somadas novamente como testes CTest independentes. A sondagem antecipada aprovou 48; a rodada final recompilou e executou o alvo normal do CMake com as mesmas 48 verificações. Seu stdout está no log detalhado do CTest.

A primeira compilação detectou uma inclusão incorreta de `document.hpp`. Ela foi corrigida para o cabeçalho proprietário `writing.hpp`; a compilação retomada e a compilação final concluíram os alvos e o link do aplicativo. Os três logs são conservados separadamente, sem apresentar a primeira tentativa como aprovada. A verificação de distribuição foi executada depois da compilação final, em prefixos/perfis temporários.

## Cobertura do novo teste

`inde_project_file_recovery_tests` usa Projetos/perfis temporários, os proprietários reais de Escrita/recuperação, tarefa, sessões e transporte em blocos. Verifica:

- execução após fechar o serviço e substituir o Documento do chamador, conservando os valores capturados;
- confirmação nativa da revisão/conteúdo e leitura sem escrita no banco principal;
- recepção em memória com a área temporariamente renomeada e journal conservado;
- coleta repetida sem efeito e execução duplicada recusada, inclusive por cópia da função;
- recusa de resultado para outra pasta com mesmo UUID, outro Projeto, Documento, sessão, época ou revisões;
- texto igual com formatação diferente e divergência somente de timestamp recusados;
- Documento removido, banco ausente e UUID nativo errado conservando o journal;
- banco ausente sem recriar um banco vazio;
- cancelamento antes da etapa sem confirmação;
- cancelamento depois da confirmação privada conservando o `.inde` anterior e permitindo receber o progresso privado;
- nova tentativa publicando o recibo e reabertura confirmando seu estado;
- reserva SQLite real no journal, timeout do proprietário, falha auxiliar e nova tentativa;
- falha auxiliar sem avançar a revisão durável, com aviso;
- rascunho de recuperação mais recente conservado;
- contexto resolvido recusado sem reabertura/substituição;
- ausência do journal conservando o no-op sem criar um arquivo desnecessário;
- pedidos sem sessão ou sem revisão mais recente recusados.

As verificações internas não são contadas novamente como testes CTest independentes. Concorrência normal não equivale a ThreadSanitizer. As reservas SQLite não são ensaios de perda elétrica nem prova de atomicidade entre bancos.

## Interface e limites da prova

`poll_project_flush()` deixa de reler o Documento e confirmar o journal na interface. A captura ocorre depois de os escritores terminarem. O pedido não empresta o serviço ativo ou widgets. A tarefa ganha um estágio próprio; `finish_project_flush()` recebe o resultado após o término, inclusive em cancelamento posterior à confirmação privada.

Não há nova aprovação gráfica local: a indisponibilidade de display/Xvfb documentada em D6 permanece como limite. O roteiro continua disponível para avaliação humana e os drivers anteriores permanecem na CI; sua preparação não é apresentada como execução remota ou prova da nova etapa. A interação de desfazer até a base e sua responsividade gráfica continuam pendentes.

## Preservação e trabalho restante

Schema principal 37 e formatos de projeto/recuperação permanecem. As alterações de Escrita são aplicadas pelo gerador à cópia ativa; fontes congeladas e obras reais não são editadas. A alteração preexistente de Main em `Preparar-ponte.sh` permanece preservada. Nenhuma associação `.inde` é ativada na sessão pessoal; o rigor dos próximos distribuíveis/instaladores é conservado.

Captura/cópia GTK, reconstrução e consultas de apresentação, liberação de valores antigos, renderização, reabertura excepcional e fluxos legados mantêm suas pendências. Fase 5, escala, gestão das áreas e E3–E7 permanecem abertos.

Evidências finais: [evidencias-p5-d7](evidencias-p5-d7/).
