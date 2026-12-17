# P5-D6 — carregamento nativo preparado do arquivo único

Data: 02/12/2026. Continuidade autorizada de D5 na branch `feature/inde-p5-single-file`. Reconhecimento MIME/associação continuam como rigor dos próximos distribuíveis e instaladores, sem ativação na sessão de teste.

## Pendência tratada

D2 já materializa o `.inde` por trabalhador exclusivo. A entrega, porém, ainda chama `ProjectService::open()` na interface: conferência/inicialização do banco nativo, carga de catálogo e estrutura editorial, validação da árvore, inicialização de repositórios e atualização auxiliar de Recentes.

Este corte leva esse protocolo nativo ao trabalhador nas operações de criar arquivo, abrir/trocar arquivo, continuar numa cópia do estado atual e retomar um estado do histórico. A cópia integral que conserva o projeto ativo não precisa preparar outro domínio.

O progresso passa a informar “Carregando as informações do projeto…”. A recepção e a construção dos widgets continuam na interface; isto não declara que todo o custo de abertura foi retirado do GTK.

## Propriedade e adoção

`ProjectService::prepare_open()` constrói um proprietário nativo local ao trabalhador e reutiliza seu protocolo completo de `open()`. O serviço ligado à janela não é emprestado. O proprietário temporário entrega somente os valores de sua `ProjectSession` e o destino auxiliar de Recentes num `PreparedProjectOpen` opaco, movível e não copiável. Não transporta widgets, conexões SQLite persistentes, referências à janela ou serviços que apontem para a sessão temporária.

`ProjectService::adopt_open()` verifica se a preparação já foi consumida e move esses valores para o mesmo objeto `session_` do receptor. Os membros de serviço conservam suas referências a esse endereço. O movimento da sessão e do destino é conferido como `noexcept` em compilação. O receptor limpa caches de cartografia e contexto de Planejamento em memória. Não abre repositórios nem grava preferências, manifesto ou Recentes nessa adoção.

`validate_file_domain()` confere caminho exato da área privada e UUID do projeto antes de desmontar os espaços de trabalho antigos. Cópias transportáveis podem compartilhar UUID; essa identidade sozinha não basta. Essas verificações são de valores sob a reserva exclusiva da operação, não uma promessa de proteção contra alteração externa arbitrária da área privada.

A interface coleta a tarefa antes de receber os valores. Desmonta os espaços antigos enquanto seus serviços e a reserva do arquivo anterior ainda estão vinculados ao projeto anterior. Depois adota a sessão preparada, troca a reserva do arquivo e reconstrói a apresentação. Uma falha na preparação mantém o vínculo anterior. Destruição de widgets, alocações e renderização na recepção continuam sujeitas aos limites da interface; não se promete transação atômica sobre widgets.

## Restauração validada antes de publicar

`FileSession::restore()` ganha uma sobrecarga com preparação da materialização isolada. A assinatura anterior permanece e delega sem callback. A integração nativa prepara e valida o domínio nessa materialização **antes** de `Store::restore()` publicar uma nova revisão.

Assim, um estado íntegro para o transporte, mas inválido para a árvore editorial nativa, não se torna o estado atual do arquivo. Falha ou cancelamento anterior à publicação conserva a cabeça, o histórico e a área atual; as áreas isoladas seguem preservadas pela política de recuperação. Se a operação falhar depois de preparar os valores, o helper descarta a preparação em memória para não apresentá-la como adotável.

Retomar o mesmo conteúdo mantém o percurso anterior de operação vazia: sela a conclusão sem preparar outro domínio, trocar área ou criar revisão duplicada. A comparação prévia exige que a área atual já tenha sido confirmada.

## Cancelamento e falhas

| Percurso | Fronteira preservada |
| --- | --- |
| Abrir arquivo | A publicação da área/registro de recuperação em `FileSession::open()` já sela a operação; o carregamento nativo posterior não reabre o cancelamento |
| Criar ou continuar em cópia | A publicação do arquivo já é irreversível; falha posterior conserva o destino e informa o erro sem substituir o projeto anterior |
| Retomar estado | A preparação nativa da área isolada acontece antes do COMMIT; cancelamento aceito impede a publicação |
| Operação nativa em andamento | A observação de cancelamento acontece nas fronteiras, sem interromper à força os proprietários SQLite |
| Saída durante a operação | Continua pendente até a tarefa terminar e ser recebida |
| Erro depois do COMMIT/registro de recuperação | Conserva o tratamento existente de sessão incerta/reabertura e de fechamento do vínculo antigo |

Inicializações e metadados da área isolada, assim como Recentes de melhor esforço, podem ter sido gravados antes de uma falha ou cancelamento. O protocolo não desfaz essas escritas auxiliares/privadas. O arquivo externo só avança pela fronteira transacional proprietária. O preparo nativo pode atualizar a área materializada além dos bytes da revisão de origem, como a reabertura anterior já fazia; uma confirmação posterior recolhe esses metadados.

## Compatibilidade e limites

O envelope INDE-P5-1, os perfis integral/blocos, as cotas, identidades e retenção do histórico permanecem. O banco canônico conserva schema 37 e `user_version=0`. As fontes congeladas não são editadas: a API adicional é aplicada à cópia ativa pelo gerador determinístico.

Continuam pendentes captura/cópia GTK, recibos textuais raros, consultas durante reconstrução dos espaços de trabalho, liberação de valores antigos, renderização e preferências fora das tarefas. A reabertura excepcional da mesma sessão incerta e o fluxo legado de pastas mantêm seus percursos anteriores. Gestão das áreas preservadas, dependências externas, granularidade semântica, escala e E3–E7 continuam separados. Não se declara conclusão da Fase 5 nem latência universal de 100 ms.

[Validação](../validacao/VALIDACAO-P5-D6.md). [Roteiro](../roteiros/ARQUIVO-UNICO-P5-D6.md).
