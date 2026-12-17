# Seções Narrativas — fluxo pela escrita e seções vazias

O [corte compacto](SECOES-NARRATIVAS-SN-01-COMPACTO.md) substitui o controle
Herdar pela herança implícita e move Encerrar/Remover para o menu do cabeçalho.

Este corte atende à revisão do autor depois da primeira apresentação visual.
Mantém a folha e a árvore; contexto é editado no cabeçalho, sem cadastro de
seção, popup contextual ou inspector lateral. Texto livre continua permanente.

## Regras de escrita

Ao aceitar digitação ou colagem em um ponto sem seção ativa, o editor prepara
uma seção sem título e a mesma operação de escrita. Não há etapa de cadastro.
Dentro de um escopo existente, as novas inserções ampliam esse escopo;
apagar seu conteúdo pode deixá-lo vazio e editável. Enter comum cria parágrafo
no mesmo escopo. Nenhuma mudança de nome ou contexto é inferida da prosa.

- Ctrl+Enter insere um parágrafo e inicia outra seção. No interior de uma seção,
  divide seu alcance no cursor: a anterior termina ali e a nova recebe a prosa
  seguinte e os filhos futuros, conservando seus valores efetivos de contexto.
  As declarações locais do superior dividido são copiadas para a nova irmã.
- Ctrl+Alt+Enter inicia uma subseção no novo parágrafo, herdando o contexto.
- Ctrl+Shift+Enter encerra a seção atual e posiciona a escrita fora dela.
  O controle Encerrar do cabeçalho atua na seção daquele cabeçalho. Encerrar
  novamente uma seção fechada não insere outra quebra.
- Mover o cursor para fora muda a jurisdição de inserção; não fecha ou renomeia
  automaticamente os escopos que ficaram para trás. Voltar a um ponto interno
  volta a consultar o contexto daquele ponto.

Nome e campos são entradas no próprio cabeçalho. Enter ou sair do campo guarda
as alterações; Herdar conserva a redação livre anterior, inclusive o valor que
acabou de ser digitado antes de escolher herdar. Sem valor local válido, a
entrada indica o problema e não grava uma declaração vazia.

## Integridade e recuperação

A causa do desaparecimento era o tratamento de uma seção como evidência de um
trecho que deixa de existir: apagar todo o intervalo marcava sua evidência como
órfã. Isso permanece adequado a marcações semânticas comuns. Seções estruturais
precisam sobreviver ao esvaziamento em uma edição aceita do manuscrito.

A exceção se aplica ao tipo de Seções Narrativas, conservando a inspeção por
fingerprints: uma evidência já divergente antes da edição não é legitimada por
uma tecla nova. Seções antigas sem limites resolvidos continuam identificadas
para revisão, com navegação e restauração explícita de seção vazia no cabeçalho.
Retirar um agrupamento é uma ação própria, reversível, que conserva a prosa.

Se várias irmãs vazias colapsarem no mesmo ponto por um apagamento em lote,
seus registros são preservados e fechados naquele ponto; nenhuma é escolhida
arbitrariamente como dona da inserção seguinte. Digitar ali pode iniciar uma
nova seção. A gravidade das marcas GTK é sincronizada com a evidência, inclusive
nesse caso; uma marca inicial à direita e final à esquerda não pode transformar
um escopo vazio fechado em um intervalo que captura texto novo.

## Elementos mistos

O texto se associa por seu alcance. Figuras, tabelas, equações e usos de fórmula
novos recebem associação por identidade de ocorrência, no campo privado
opcional objects da seção. A criação e a associação entram no mesmo candidato
e no mesmo checkpoint da sessão de composição, antes de sua publicação. Undo
ou redo do objeto acompanha a associação. Não há nova tabela SQLite ou migração.

O destino padrão de inserção segue o parágrafo do cursor quando ele está em uma
seção. Uma escolha explícita de destino fora dessa jurisdição não recebe a
associação da seção antiga. Uma seção fechada ou um cursor fora dela não captura
objetos posteriores. A API recusa uma intenção cujo ponto não pertence à seção
informada. Ocorrências não podem pertencer a duas seções independentes.

Ao retirar um agrupamento interno, suas ocorrências passam ao superior e os
filhos conservam contexto. Em uma raiz retirada, os objetos continuam no
manuscrito sem aquele agrupamento. Associação de ocorrências já existentes ao
mover um limite no meio de uma composição não foi convertida em inferência:
o corte garante a inserção nova e preserva associações anteriores. Seções não
são containers gráficos exclusivos; os arranjos continuam os da folha comum.

## Apresentação e limites

Cabeçalhos, trilhos e árvore permanecem. As cores foram suavizadas, o título
reduzido e os trilhos afinados. As ferramentas contextuais aparecem na própria
folha apenas na especialidade Seções Narrativas. Nas demais especialidades,
escrita e objetos continuam sendo os mesmos e usam as mesmas regras.

Cabeçalhos seguem unidades de parágrafo; um limite interno tem o cabeçalho acima
do parágrafo e o trecho contextual mantém seu realce por caractere. Não há
promessa de recolher a prosa pela árvore nem de arrastar a seção inteira pelo
cabeçalho. As integrações estruturadas de tempo, espaço e entidades continuam
opções futuras adicionais ao texto livre.
