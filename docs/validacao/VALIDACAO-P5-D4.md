# Validação P5-D4 — Comic na preparação do arquivo único

Data: 02/12/2026. Branch `feature/inde-p5-single-file`, base D3 `e357e11` mais alterações locais de desktop. Implementação local, sem commit/push e sem execução remota da CI. [Contrato](../arquitetura/ARQUIVO-UNICO-P5-D4.md).

## Compilação e verificações executadas

Aplicativo `inde`, bridge, testes de Comic, núcleo P5 e novo teste de widgets compilados com GCC/Release. O novo teste de domínio usa `-Wall -Wextra -Wpedantic -Wconversion -Werror`. O teste de widgets usa as implementações reais de preferências/teclado, sem stubs; a primeira tentativa de link identificou essa dependência e a configuração foi corrigida.

| Conjunto local | Resultado |
| --- | --- |
| CTest de arquivo/transporte/sessões/tarefa/recuperação/objetos e novo Comic | 10/10 aprovados, 20,85 s |
| Alvo obrigatório `inde_distribution_checks` | 2/2 aprovados, 5,55 s |
| Regressão nativa anterior `inde_comic_tests` | 39 verificações aprovadas |
| Teste de widgets/recibos `inde_project_file_comic_ui_tests` | Compilado; execução bloqueada pela indisponibilidade do display |

O teste final de Comic foi ampliado depois da rodada de dez testes para cobrir a primeira criação do banco em um trabalhador; esse teste foi recompilado e reexecutado separadamente. Não se somam reexecuções como novos testes independentes.

Na primeira chamada da regressão histórica Comic foi fornecido o diretório raiz em vez de `recursos`; ela recusou o recurso ausente. A chamada corrigida, com `recursos`, aprovou as 39 verificações. Não houve alteração do teste histórico para contornar a recusa.

## Provas do núcleo

`inde_project_file_comic_tests` usa projetos fictícios novos e serviços reais para verificar:

- criação do primeiro Comic e de seu banco por uma função capturada antes da destruição dos serviços de origem;
- captura sem criação antecipada do banco;
- cancelamento antes de iniciar a transação de Comic, sem alteração do banco privado ou do arquivo externo;
- cancelamento depois do COMMIT privado e antes da publicação do `.inde`, com recibo e revisão privados conservados;
- confirmação seguinte do trabalho privado sem regravar a revisão do Comic;
- recusa de uma revisão concorrente, sem sobrescrever o conteúdo confirmado nem publicar o `.inde`;
- reserva SQLite real que faz a escrita aguardar no trabalhador;
- materialização do `.inde` confirmado e igualdade do livro completo serializado: identidades, recursos, texto, arranjo e metadados.

Essa prova cobre serviço, tarefa e transporte. Ela não comprova por si só que todos os gestos e transições do aplicativo foram exercitados graficamente.

## Teste de widgets e limite do ambiente

O teste adicional instancia os widgets reais de Comic, sem apresentar uma janela, e contém verificações de captura de texto, exclusividade do recibo, recusa de reset/salvamento concorrente, cancelamento antes/depois da transação privada, adoção/no-op e conservação do rascunho em conflito. Inclui um contador de eventos do contexto GTK durante uma reserva SQLite.

A execução local não chegou a essas asserções: GTK retornou `Failed to open display`. O ambiente não possui Xvfb e o display anunciado não está acessível. Uma tentativa com Broadway privado também não iniciou: a criação do socket foi recusada com `Operation not permitted`. Não se alteraram permissões, configurações do sistema ou janelas do usuário para prosseguir.

Portanto, não se declara aprovação desse teste nem nova prova visual/teclado/mouse. CMake usa `xvfb-run` quando disponível; a CI foi configurada para compilar e executar o teste com a dependência virtual já presente no trabalho nativo. Essa execução remota ainda está pendente. A suíte geral gráfica de 103 casos não foi reexecutada neste corte.

## Distribuição e preservação

O reconhecimento de `.inde` é agora um [requisito dos próximos distribuíveis e instaladores](../arquitetura/REQUISITOS-DISTRIBUICAO.md). O alvo de verificação exige metadados, ícones, identificação pelo conteúdo, lançador e recursos em uma instalação temporária, incluindo a diferença entre instalação direta e montagem por `DESTDIR`. Nenhuma associação foi ativada na sessão pessoal.

As fontes schema 37 (758 arquivos) e schema 28 (641 arquivos) foram novamente verificadas. Main conserva sua alteração preexistente em `Preparar-ponte.sh`; as mudanças deste corte ficam em `obj01-audit`. Não há migração de projetos reais, aumento de cotas, descarte de histórico, mudança do formato externo ou declaração de conclusão da Fase 5/E3–E7.

Continuam pendentes preferências/manifesto, captura/adoção e os limites descritos no contrato D4. A validação GTK deste corte também fica explicitamente pendente.

Logs locais em [evidencias-p5-d4](evidencias-p5-d4/): compilação do aplicativo, núcleo final, teste final de Comic, gate de distribuição e tentativa original com display indisponível.
