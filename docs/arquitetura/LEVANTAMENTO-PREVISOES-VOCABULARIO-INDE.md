# Levantamento — entidades, sistema de tempo e dicionário pessoal nas previsões

> Atualização de 16/12/2026: dicionário, nomes/apelidos e termos temporais foram integrados em [PREV-03](PREVISOES-VOCABULARIO-VINCULOS-03.md). O texto abaixo conserva o levantamento anterior e suas propostas; consulte PREV-03 para o escopo efetivamente implementado e os limites restantes.

Inspeção do código ativo em 16/12/2026. Este documento descreve o estado encontrado e uma proposta de integração. **As três fontes abaixo ainda não foram conectadas ao popup de previsão automática.** PREV-02 melhora o português geral; este levantamento não implica implementação desses provedores.

## Conclusão

Os dados necessários já existem. A primeira integração lexical pode funcionar sem esperar um dicionário linguístico completo e sem alterar o schema do `.inde`. O trabalho principal é fornecer snapshots de vocabulário ao motor, conservar identidade/proveniência, delimitar projeto e obra, atualizar o índice quando os cadastros mudarem e inserir nomes compostos corretamente.

Reconhecer um nome para oferecê-lo como texto é uma operação diferente de resolver a identidade narrativa ou criar uma associação semântica. O primeiro corte proposto insere apenas texto, na mesma transação usada por PREV-02. Associação à entidade ou data exigirá uma ação própria, com prévia e escolha explícita, reutilizando o fluxo semântico existente.

## Inventário verificado

| Fonte | Modelos e API existentes | O que aproveitar | O que falta para o popup |
| --- | --- | --- | --- |
| Entidades | `NarrativeEntity{id, entity_type_id, name}`; `ProjectService::narrative().entities(EntityQuery)` e `entity_count()` | Nome canônico, tipo, UUID e escopo da obra/documento | Adaptador lexical paginado, aliases em lote, índice por prefixo e atualização por revisão |
| Nomes relacionados às entidades | `EntityAlias{id, entity_id, name, kind, note, updated_at, token}`; `WorldbuildingService::aliases(entity_id)` | Apelidos, nomes alternativos e grafia escolhida | Preservar UUID de entidade e alias, tratar homônimos e evitar consultas N+1 por tecla |
| Sistemas temporais | `FictionalCalendar{name, months[].name, weekdays[], clock[]}`; `worldbuilding().calendars()` e `calendar(id)` | Nome do calendário, meses, dias da semana; unidades no singular/plural e símbolos | Snapshot lexical com ID/revisão do calendário e política para calendário ativo |
| Eixos, marcos e referências | `FictionalTimeAxis::name`; `FictionalTimePoint::label`; `TemporalReference::label`; `planning().time_axes()`, `time_points(axis, query)`, `worldbuilding().temporal_references(axis)` | Nomes de eixos, marcos e rótulos de datas cadastradas | Delimitar eixo e obra, paginar marcos, conservar origem e invalidar rótulos alterados |
| Dicionário personalizado | `LexicalDictionary{id,name,language,category,enabled,words}`; `ProofreadingService::dictionaries()` e `vocabulary_snapshot()` | Palavras dos dicionários pessoais habilitados | Injeção de snapshot no editor/motor, preservação de grafia e sinal de alteração |

### Onde estão as definições

As interfaces efetivamente compiladas foram conferidas em:

- `build-nativo/inde-source/include/inde/project/narrative.hpp`, `worldbuilding.hpp`, `planning.hpp`, `dictionary.hpp` e `writing.hpp`.
- `build-nativo/inde-source/include/inde/application/narrative_service.hpp`, `worldbuilding_service.hpp`, `planning_service.hpp`, `proofreading_service.hpp`.
- `build-nativo/inde-source/include/inde/persistence/narrative_store.hpp` e `planning_store.hpp`, que definem filtros, limites e paginação.
- `build-nativo/inde-source/src/application/worldbuilding_service.cpp`, `proofreading_service.cpp` e `src/persistence/dictionary_store.cpp`.
- `cpp/base_additions/include/inde/project/semantic_editor.hpp`, que conserva escolhas de apresentação sem substituir UUIDs.

Essas interfaces geradas refletem as fontes congeladas e os patches do projeto. Uma implementação deve alterar os respectivos geradores/adições em `cpp`, nunca editar apenas `build-nativo/inde-source` ou um overlay que será refeito pelo gerador.

## Entidades e nomes alternativos

`EntityQuery` já permite filtrar por obra, documento, tipo, nó editorial e contexto temporal. Seu limite padrão é **100**, com `offset`; uma única consulta não é um inventário completo. As consultas devem ser paginadas e indicar truncamento. `aliases(entity_id)` é por entidade, e o serviço limita cada entidade a 64 aliases. Para acervos grandes, falta uma leitura em lote de nomes canônicos + aliases, com uma conexão/snapshot consistente.

O documento não possui um campo obrigatório `work_id`: pode ser livre e ter vínculo editorial opcional. A integração precisa obter o contexto de obra quando houver associação formal e definir o comportamento para documento livre. Proposta: escopo explícito **Documento/Obra/Projeto**, mostrando a origem; sem associação de obra, usar o projeto com prioridade baixa e opção de restringir.

Um candidato precisa carregar separadamente:

- Texto canônico de inserção, chave normalizada NFC/casefold e origem.
- `project_id`, `entity_id`, `alias_id` opcional, tipo e versão/token do snapshot.
- Indícios formais de relevância: referência no documento ou seção, obra selecionada e presença já registrada. A relevância não deve ser inferida de texto livre de POV/lugar como se fosse vínculo formal.

Homônimos devem manter suas identidades. Para inserção lexical, textos iguais podem compartilhar uma linha com múltiplas origens; uma futura associação precisa apresentar as escolhas separadas. Remover um alias não pode retargetar um nome aceito para outra entidade. A grafia armazenada, incluindo maiúsculas internas, deve ser conservada.

O fluxo existente `writing_workspace_project_inline.cpp` já consulta `@nome` e abre uma prévia para escolher texto ou associação. Ele é uma referência para guardas e semântica, mas não conecta automaticamente nomes ao popup PREV-02 dos parágrafos.

## Vocabulário do sistema de tempo

A fonte deve ser o sistema cadastrado: nomes de calendários, meses e dias próprios, unidades de relógio e rótulos explícitos. `TimeUnit` fornece `singular`, `plural` e `symbol`; símbolos muito curtos devem ter política própria para não ocupar a lista durante qualquer digitação.

`AxisCalendar`, `CalendarAdoption`, `binding(axis)` e `adoptions(axis)` representam vínculos e mudanças de calendário. A prioridade de um mês depende do calendário/eixo formalmente escolhido e, quando disponível, do período. O serviço já trabalha com revisões e snapshots de calendário. Sem contexto temporal formal, o popup deve identificar a origem e oferecer texto sem afirmar que aquele calendário está vigente na cena.

Não foi encontrada uma coleção autônoma `eras` nem um cadastro lexical completo de estações nesse modelo. Um nome de era pode estar no rótulo de eixo, marco ou referência; o qualificador `season` existe em `TemporalReference`, mas não equivale a um catálogo de nomes de estações. A expressão "época" usada em coordenadas computacionais de calendário não deve ser indexada como um nome autoral.

Não se deve gerar e indexar todas as datas possíveis, inferir conversões a partir de palavras ou criar vínculos temporais ao aceitar um nome. Formatos de datas podem ser oferecidos posteriormente por um provedor próprio que use calendário e referência explícitos.

## Dicionário personalizado

O INDE já oferece criação, ativação/desativação, adição e remoção de palavras. A revisão armazena os dicionários em `$XDG_CONFIG_HOME/inde/dictionaries.json` ou `~/.config/inde/dictionaries.json`. **Esse arquivo é diferente do SQLite de aprendizado de previsões**, que conta escolhas aceitas.

`vocabulary_snapshot()` retorna `shared_ptr<const unordered_set<string>>` do vocabulário pessoal efetivo, considerando dicionários habilitados. O serviço reconstrói esse snapshot após alterações e limpa seu cache ortográfico. Isso permite detectar troca do snapshot sem reler o JSON a cada tecla.

Há duas necessidades distintas:

1. Para deixar de classificar uma palavra pessoal como erro, basta consultar o conjunto normalizado efetivo antes do Enchant.
2. Para oferecê-la em completação com a grafia original, é preciso copiar as entradas habilitadas de `dictionaries()` para um snapshot com forma de apresentação e chave normalizada. O conjunto normalizado sozinho perde essa grafia.

Hoje o serviço de revisão pertence a `MainWindow`, enquanto `WritingWorkspace` recebe apenas `ProjectService`. Falta uma passagem explícita de snapshot ou provedor somente leitura, com notificação ao mudar o vocabulário. O worker de previsão não deve chamar o serviço mutável da interface nem acessar seu armazenamento.

O cadastro aceita uma palavra de até **80 caracteres**, com hífen ou apóstrofo internos, e atualmente só `pt-BR`. Não armazena classe gramatical, acepção ou flexões. PREV-02 já conserva hífens/apóstrofos na tokenização, mas seu prefixo permanece limitado a **64 caracteres**: essa diferença deve ser resolvida na integração. Flexões e derivações não devem ser inventadas a partir de uma entrada simples.

Aceitar uma previsão não adicionará uma palavra ao dicionário pessoal; adicionar ao dicionário deve torná-la elegível para completar e reconhecê-la na correção, sem exigir que já tenha sido aceita no popup.

## Contrato proposto e atualização

Proposta de snapshot imutável: `VocabularySnapshot{project_id, project_epoch, revision, dictionary_generation, entries}`. Cada entrada contém `normalized`, `display`, `origin`, IDs opcionais e prioridade de escopo. Índices separados permitem desligar entidades, tempo e dicionário pessoal independentemente.

O recibo atual de PREV-02 verifica documento, época, revisão, intervalo e cursor; ele **não detecta sozinho** alterações em um cadastro ou dicionário. O novo recibo precisa incluir a geração do vocabulário, e a aceitação deve validar novamente escopo e disponibilidade.

Os serviços de aliases e calendários conferidos usam `SqliteTransaction::record_project_operation` e tokens de concorrência. Isso fornece evidência útil para invalidação, mas não foi auditada a cobertura de todas as rotas nem encontrada uma notificação única que substitua o trabalho de integração. Não se deve tratar apenas `NarrativeService::change_log()` como garantia de cobertura de todo o worldbuilding.

A preparação deve ocorrer fora do caminho por tecla: paginação/coleta em contexto seguro do projeto, índice imutável no worker e substituição atômica do snapshot. Troca/fechamento do projeto cancela a coleta e invalida resultados. Índices reconstruíveis não precisam alterar o schema autoral.

**Isolamento do aprendizado:** nomes de entidades e termos de calendários não devem alimentar automaticamente o aprendizado global atual de PREV-02, pois poderiam reaparecer em outra obra. É necessário separar frequências por projeto ou impedir aprendizado global desses candidatos. A origem precisa chegar até a aceitação para que essa regra seja aplicada. Desabilitar/remover a fonte deve retirar a contribuição e a identificação dessa origem mesmo se houver contagens antigas; uma palavra comum ainda poderá aparecer por outra fonte legítima.

## Ordem de implementação sugerida

| Corte | Entrega concreta | Dependências | Verificação necessária |
| --- | --- | --- | --- |
| VOC-01 | Dicionários pessoais habilitados em completação e reconhecimento ortográfico | Injeção de snapshot, grafia e notificação; alinhar limites de caracteres | Adicionar, remover, desabilitar, reabrir, hífen/apóstrofo/acentos; palavra sem aceite prévio |
| VOC-02 | Nomes canônicos e aliases no projeto/obra atual | Snapshot paginado/bulk, origem e IDs, política de escopo e aprendizado | Mais de 100 entidades, homônimos, nome composto, renomear/remover, trocar projeto com consulta pendente |
| VOC-03 | Calendários, meses, dias, unidades, eixos e rótulos temporais | Calendário/eixo explícito, revisões e invalidação | Dois calendários com nomes iguais, adoção/revisão, unidade singular/plural, remover referência, calendário sem contexto formal |
| VOC-04 | Prioridade por contexto narrativo formal | Referências/presenças/seções resolvidas e limites de consulta | Diferença entre texto livre e vínculo formal; ausência de contexto não tratada como erro |

Antes de promover cada corte: preservar undo/refazer, metadados e Unicode; impedir resultados antigos após troca de projeto; verificar banco e arquivo salvo; medir abertura e consultas em acervo grande. O primeiro corte pode usar o vetor ordenado já existente. MARISA/trie ou SQLite com índice são opções para volumes maiores, decididas por medição, sem necessidade imediata de novo motor de linguagem.
