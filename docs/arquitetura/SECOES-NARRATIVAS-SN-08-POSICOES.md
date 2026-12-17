# SN-08 — posições independentes e reordenação interna de seções

## Decisão de produto

A seção tem identidade e posição mesmo quando não possui parágrafos. Apagar
uma linha vazia pela especialidade Texto não remove um agrupamento narrativo
oculto. A reordenação de blocos pode voltar a esse destino sem reconstruí-lo
por nome ou fabricar texto para localizá-lo.

A reserva da SN-07 continua sendo criada pelas operações de saída já
aprovadas. Este corte permite retirar essa linha e continuar usando a seção;
não remove automaticamente linhas existentes. Seu objetivo é eliminar a
dependência estrutural da reserva, preservando o fluxo de edição aprovado.

## Modelo e endereçamento

`narrative_structure.hpp` expõe uma projeção de posições de seções e blocos.
Cada posição contém tipo, ID, pai, profundidade, coordenadas derivadas e índice
entre irmãos. Comandos recebem **IDs**, nunca índices de uma lista visual.
O destino contém o ID do pai e o ID do filho antes do qual inserir; filho
vazio significa fim dos filhos desse pai. Pai vazio significa raiz documental.

Uma seção vazia usa sua própria âncora resolvida de comprimento zero e
gravidade fechada. Essa âncora não declara pertencimento do texto vizinho.
A ordem entre cabeçalhos coincidentes vem da sequência persistida de anotações,
sem ordenar UUIDs ou escolher por nomes. A posição vazia pode ser movida sem
acrescentar caracteres ou identidades de parágrafo. Não há novo schema SQL,
novo formato `.inde` nem migração de projetos existentes.

Ao excluir uma linha que deixa uma seção sem parágrafo, o motor semântico
conserva a anotação, fecha sua gravidade quando a posição já não corresponde
a uma linha vazia e mantém o vizinho fora da seção. O movimento de blocos
consulta a estrutura quando existe um destino fechado vazio; entra no pai e
depois na filha, um nível por gesto. O caminho comum não constrói essa árvore
quando não há candidato vazio.

## Operações internas preparadas

- `move_narrative_section`: move uma seção com sua subárvore para uma posição
  entre irmãos ou outro pai, incluindo promoção à raiz.
- `move_block_to_narrative_position`: transfere um bloco por identidade para
  uma posição da estrutura.
- `enter_adjacent_empty_narrative_section`: encontra um destino sem linha
  física para o movimento de blocos já existente.

Os comandos produzem rascunhos completos. Não escrevem bancos, não aceitam
geometria e não oferecem lado a lado. Não foram registrados em controles,
menus de contexto, catálogo de comandos ou atalhos. A futura interface deverá
usar o mesmo fluxo de transação, undo/redo, recovery, CAS e salvamento existente.

## Conservação e recusas

Blocos e seções compartilham `permute_reading_blocks`, o mesmo núcleo de
relocalização de conteúdo. Ele exige permutação completa de IDs únicos;
conserva os payloads imutáveis, folhas alternativas, estilos, referências e
seleção por identidade do parágrafo e deslocamento Unicode. A seção movida
leva suas descendentes; somente seu pai direto é trocado. Campos livres e
declarações locais permanecem, e a herança passa a seguir a nova ascendência.

São recusados ciclos, pai ou referência ausentes, referência de outro pai,
profundidade acima de 64 e movimentos que fragmentariam referências ou
alternativas. Destinos equivalentes retornam o estado original.

Esta primeira base exige seções em limites de blocos completos. Passagens
parciais continuam válidas para escrita, mas não são destinos dessa árvore.
Uma seção com objetos anexados em si ou nas descendentes é recusada: mover
também o proprietário de disposição da folha mista exige uma transação futura
entre os dois motores. Objetos não são desanexados nem simulados como movidos.
Essa restrição é deliberada enquanto a operação de seção não está na interface.

## Critérios para exposição futura

Antes de habilitar a reordenação de seções na interface, integrar o proprietário
dos objetos e das disposições mistas, definir o gesto e seus indicadores e
validar a experiência de seleção da seção inteira. A camada interna deste
corte não escolhe esses controles nem cria exceções de hierarquia para caber
em um arranjo visual.
