# Vistas compartilhadas de seções e reordenação — EDITOR-02

12 de dezembro de 2026, Bahia. Implementação autorizada após a discussão sobre
seções e estrutura como linguagem comum da folha. Checkout `obj01-audit`, branch
`feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`,
com as entregas anteriores já presentes na árvore de trabalho.

## Contrato da folha

As dez especialidades mostram, por padrão e simultaneamente, cabeçalhos,
campos de POV/tempo/lugar, trilhos de pertencimento e alças de reordenação.
É o mesmo documento, buffer, histórico e conjunto de projeções de parágrafos.
Trocar de especialidade não duplica conteúdo nem reconstrói os parágrafos.

A alça fica ao lado do corpo do bloco, abaixo de eventual cabeçalho. Ela move
um bloco/unidade textual ou uma linha visual segundo as regras já existentes;
não é uma alça de seção. Cor e margem são estáveis; hover/foco apenas reforçam
seu destaque. Indicadores antes/depois e esquerda/direita continuam existentes.

Ctrl+Tab percorre texto, título e os três campos em qualquer especialidade.
Ctrl+Enter, Ctrl+Alt+Enter e Ctrl+Shift+Enter mantêm seus comandos existentes.
Criar seção não troca mais a especialidade. Enter continua escrevendo na seção.
Com a estrutura visível, Backspace no começo do bloco mantém as operações
narrativas de incorporação progressiva e retirada da seção, em qualquer aba.

A herança continua sendo o comportamento padrão dos campos. O cabeçalho mostra
o valor efetivo e informa sua origem no tooltip. Editar um campo o torna local,
sem botão de herdar e sem alterar os demais campos. A origem independente de
um descendente continua tendo precedência sobre alterações nos ancestrais.

## Leitura limpa

A escolha na barra de vista oculta cabeçalhos, trilhos, destaques de passagem
e alças. Não remove seções, reservas vazias, parágrafos ou relações. Também não
insere operação no histórico nem altera o arquivo. A escolha vale para o
workspace, inclusive ao trocar de documento/especialidade; uma nova execução
começa com as duas vistas visíveis. Não é uma preferência persistida no projeto.

No modo limpo, Backspace não aciona os comandos específicos de apagar seção ou
incorporar bloco a um contexto invisível. A edição de texto mantém a proteção
existente de posições reservadas. Um comando explícito de criar seção volta
a mostrar a estrutura, sem sair da especialidade atual. Foco e Leitura limpa
são escolhas diferentes: Foco recolhe a casca; Leitura limpa controla as marcas.

## Papel das especialidades

Seções Narrativas conserva sua árvore hierárquica e navegação anterior/próxima.
Estrutura conserva posição de blocos, restauração da apresentação pela leitura,
folhas/alternativas e os menus específicos existentes. As demais especialidades
conservam suas ferramentas. Nenhuma aba depende da exclusividade dos cabeçalhos
ou das alças para continuar útil. Não foram inventados novos painéis de contexto,
nem ferramentas de edição em lote para justificar a permanência de abas.

## Limites de movimentação preservados

Arrasto/Ctrl+setas na alça usam as operações estruturais existentes, que preservam
anotações e recusam destinos que fragmentariam grupos textuais protegidos.
Alt+setas no texto continuam usando o motor narrativo existente para subir/descer
blocos e entrar/sair de seções por níveis. Esta entrega não unifica os dois
motores de movimentação, não muda a política de pertencimento de objetos e não
expõe a base SN-08 de movimentação de seções/subseções. Seções não ficam lado a lado.
O arranjo lateral de blocos e objetos continua sendo uma operação de apresentação.
Com foco na alça de um parágrafo, Desfazer/Refazer da barra usa o histórico
da composição, inclusive quando uma linha visual não modifica a prosa. Ao voltar
a escrever, a seleção do histórico volta ao contexto de texto. Permanecem os
dois históricos existentes, sem alegação de um novo histórico global unificado.

## Atualização e compatibilidade

O índice narrativo usa o cache de documento/época/revisão e uma notificação idle
coalescida, agora independentemente da especialidade. Mover somente o cursor
reutiliza o índice; alternar a exibição reutiliza widgets e assinaturas existentes.
Não há uma segunda cópia do texto nem acesso novo ao banco por movimento do cursor.
A construção do índice e a atualização de cabeçalhos ainda têm custo proporcional
à estrutura; isso não declara resolvida a latência de documentos grandes.

A transição de foco após Enter, criação/saída de seção e escrita em seção vazia
é concluída em uma notificação de prioridade alta, antes da próxima entrada GDK.
Isso evita que digitação imediatamente posterior vá para o viewport anterior;
a reconciliação continua fora da pilha do callback do widget antigo. Documento,
época, revisão e composição IME são conferidos antes da transferência.

A integração do cabeçalho do workspace é gerada deterministicamente por
`cpp/integrar_editor_visual.py`. A base congelada schema 37 permanece intacta.
Não há schema novo, migração, conversão de projetos autorais ou mudança no .inde.
Documentos legados sem parágrafos canônicos mantêm a compatibilidade anterior.

Validação e entrega: `docs/validacao/VALIDACAO-EDITOR-VISTAS-COMPARTILHADAS-02.md`.
