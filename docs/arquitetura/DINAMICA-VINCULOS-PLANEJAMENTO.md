# Dinâmica de atributo — vínculos, planejamento e externos

Corte local `DYN-LINK-01`, 3 de dezembro de 2026. A rodada global permanece adiada.

## Ponte inicial utilizável

O catálogo de **Planejar → Personagens e mundo** e os vínculos da Dinâmica compartilham as identidades das entidades narrativas do Projeto. O detalhe do elemento oferece **Dinâmica deste elemento…**. A entrada abre a aba **Cenário**, lista os cenários diretamente relacionados à identidade selecionada e prepara um cenário novo com o vínculo local correspondente. Para personagens, prepara o papel de personagem; para outras entidades, prepara o papel de entidade da atividade/contexto.

Preparar não grava um cenário. **Salvar cenário** grava o cenário na área de trabalho do Projeto; **Salvar** confirma o arquivo único `.inde`. Ao reabrir, a entrada pelo mesmo elemento reencontra os cenários pelos identificadores persistidos. Renomear uma entidade conserva essa relação. O nome atual do catálogo aparece na seleção; o cenário também grava o nome da entidade no momento do salvamento, para tornar compreensível um vínculo que venha a ficar ausente.

**Mostrar todos os cenários do Projeto** libera a lista completa. A seleção do planejamento funciona como um ponto de partida, sem restringir a ferramenta àquela entidade. O comando geral **Dinâmica de atributo…** continua disponível no menu de ferramentas. Um rascunho deve ser salvo ou descartado antes de trocar de cenário ou de escopo da lista. Se o autor salvar retirando o vínculo com a entidade de entrada, a lista passa para todos os cenários, mantendo o registro salvo acessível.

Este corte conecta a navegação e a continuidade de trabalho. O cenário não escreve resultados como atributos canônicos da entidade e não transforma pontos da curva em declarações, fatos, momentos ou estados temporais do planejamento. A seleção de um personagem tampouco atribui automaticamente um atributo cadastrado: o nome do atributo acompanhado continua livre.

## Referências externas

Cada papel aceita três situações: sem vínculo, vínculo a uma entidade do Projeto ou referência externa explícita. **Personagem externo…** e **Entidade externa…** abrem campos de nome e origem/referência opcional. O autor pode usar personagens e entidades de outro caderno, outro Projeto ou outra fonte, sem cadastrá-los localmente. Também pode misturar um personagem local com uma atividade externa, ou o inverso.

A referência externa pertence ao cenário. Não cria entidades narrativas, não faz busca por nome para inferir equivalências e não exige abrir ou validar a fonte indicada. Nome é obrigatório quando a opção externa está selecionada; a origem pode permanecer vazia. O usuário pode editar e retomar essas informações em um Projeto que não tenha nenhuma entidade cadastrada.

Quando um vínculo local aponta para uma entidade removida, a leitura conserva o identificador e o último nome gravado. A interface mostra a ausência. Salvar ainda com esse vínculo exige que ele exista; o autor pode escolher outro vínculo, retirar o vínculo ou selecionar explicitamente a opção externa e informar seu nome. Não há conversão automática de entidade removida para referência externa.

## Persistência e limites

O schema autoral continua em 37 e a tabela `attribute_growth_scenarios` continua sendo a extensão local. O payload passa à versão 2; o leitor aceita versões 1 e 2. Cenários anteriores sem vínculos continuam legíveis. O formato inclui `character` e `activity_entity` para os IDs locais, os retratos `character_name` e `activity_entity_name`, e `external_character`/`external_activity` com `name` e `source`.

As duas representações são mutuamente exclusivas em cada papel. Os IDs locais são conferidos no Projeto durante a transação; o papel de personagem exige a categoria `character`. Revisões impedem sobrescrever uma versão alterada em outra sessão. A interface também confere identidade e caminho do Projeto antes de salvar. A persistência mantém parâmetros, regimes, meta e hora consultada junto com os vínculos.

São mantidos os limites existentes de 500 cenários, 128 regimes, horizonte de até 200.000 horas e textos UTF-8 de até 1.024 bytes. A interface limita os campos a 250 caracteres e carrega o catálogo em páginas de 200 registros. A versão 2 é um contrato novo de payload; leitores antigos que aceitam somente a versão 1 não interpretam esses campos externos.

## Fronteira econômica

Atividade ou contexto é uma descrição de trabalho do autor, que pode ter uma referência local ou externa. A curva continua simulando a evolução de um atributo. Estoques, recursos, saldos, transações, agentes econômicos e suas regras dependem de um domínio próprio. Este corte não lhes atribui significado implícito.

## Evidência e demonstração

O [relatório pontual](../validacao/VALIDACAO-DINAMICA-VINCULOS-2026-12-03.md) registra ensaios nativos e percurso GTK com catálogo preenchido, confirmação/reabertura de arquivo único e retomada de externos. A [demonstração utilizável](../validacao/evidencias-dinamica-vinculos-2026-12-03/DEMO.md) usa dados fictícios e perfil isolado.
