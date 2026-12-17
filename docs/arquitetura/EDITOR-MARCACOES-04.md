# EDITOR-04 — seleção, nomes e conexões entre marcações

Implementação nativa C++20/GTK4/gtkmm, iniciada em 12 e validada em 13 de
dezembro de 2026, sobre a folha compartilhada do EDITOR-03. Não cria outro
editor, corpo textual ou ambiente WebKit.

## Criação e acesso no próprio texto

O clique direito sobre seleção oferece **Novo elemento** em todas as
especialidades. A ação reutiliza `show_text_entity(true)` e a operação
composta já existente, que cria a ficha e vincula o trecho com validação do
contexto e transação. Personagem, acontecimento, lugar, objeto e categorias
pessoais continuam pertencendo ao Planejamento. O editor não cria outro
cadastro com identidade baseada no nome.

**Marcações neste trecho** reúne as marcações que intersectam o cursor ou a
seleção; daí é possível abrir o detalhe, editar campos e gerenciar relações.
Marcações sobrepostas conservam identidades independentes. As ações comuns
não eliminam as ferramentas específicas de cada especialidade.

O formulário de criação tem **Voltar**, que recupera a seleção e reabre a
escolha de tipo. Não cria uma marcação intermediária nem exige cancelar a
operação. Os campos de um tipo não são convertidos em campos de outro: voltar
descarta o preenchimento daquele formulário, preservando a seleção e o texto.
Na edição de uma marcação existente, seu tipo permanece fixo.

## Identidade e nome exibido

Um campo de entidade continua guardando seu UUID tipado, com as validações e
referências já existentes. A escolha de apresentação guarda separadamente:

| Informação | Função |
| --- | --- |
| Campo | Distingue quem fala, interlocutor, alvo, focalizador etc. |
| UUID do elemento | Identidade real que nunca é substituída pelo pseudônimo |
| UUID do nome alternativo | Identifica o nome escolhido da ficha |
| Nome preservado | Mantém a escolha legível se o nome alternativo for retirado |

O nome principal acompanha a ficha. Um nome alternativo existente acompanha
esse cadastro; se ele for removido, a marcação conserva sua forma salva e
informa que ela já não está na ficha. Não ocorre reassociação por coincidência
de texto, fusão de personagens ou reescrita automática da prosa.

O seletor permite escolher o nome principal ou um nome alternativo e adicionar
um pseudônimo ali mesmo. A criação usa `WorldbuildingService::save_alias`,
categoria `nickname`, com as regras existentes de identidade, duplicidade,
normalização e limite por ficha. A interface explica que essa adição é um
cadastro explícito: cancelar a marcação não apaga o pseudônimo. Desfazer uma
marcação também não remove fichas ou nomes cadastrados no Planejamento.

Cada escolha deve pertencer a um UUID efetivamente presente naquele campo.
Duplicações, identificadores inválidos, nomes incompatíveis, JSON excessivo e
pseudônimo existente de outra entidade são recusados. O seletor confere o
Projeto antes de gravar. Nomes removidos não precisam continuar existindo para
que uma marcação antiga possa ser lida ou salva com sua identidade preservada.

## Versões e persistência

As definições de versão 1 permanecem intactas. Os tipos que receberam opções
ou nomes possuem versão 2; a escolha de tipo apresenta a versão atual e uma
edição explícita adota essa definição. O campo interno `display-names` é uma
lista de registros JSON validados; ele não aparece como texto técnico no
formulário, no detalhe ou no tooltip.

Essa extensão reutiliza o codec semântico, as tabelas e o arquivo único
existentes. Não altera o número do schema nem executa migração de projetos.
Versões e tipos desconhecidos continuam preservados sem interpretação do
formato de nomes; um teste cobre uma versão futura contendo outro payload.
As escolhas ficam no histórico textual/semântico e na recuperação do
Documento, não no histórico independente da geometria dos objetos.

## Respostas e outras relações

O formulário de Diálogo oferece **Respondendo a** logo no começo. A escolha
lista falas ativas e localizadas do documento atual com pessoa e trecho,
excluindo a própria marcação durante sua edição. A classificação **Resposta**,
**Réplica** ou **Tréplica** continua independente da conexão explícita.

Se B responde a A, a relação usa B como origem e A como alvo, com tipo
`inde.semantic.response-to`. Campos, nome escolhido e conexão entram na mesma
operação reversível do editor. O formulário consegue retirar ou trocar a
conexão exibida; outras relações existentes permanecem. Uma conexão já
existente com outro documento ou alvo indisponível continua visível como
preservada e não é apagada ao editar um campo sem relação com ela.

O detalhe continua oferecendo os seletores existentes de relações locais e
entre documentos, referências e retomadas. O seletor rápido do formulário não
substitui esse gerenciamento completo, nem força salvamento de outro documento.

## Novas opções dos tipos de trecho

São 36 opções adicionais, sem retirar as antigas:

| Tipo | Opções novas |
| --- | --- |
| Narração | Cena, elipse, avanço no tempo, digressão |
| Descrição | Som, cheiro, textura, iluminação, atmosfera |
| Diálogo: meio | Língua de sinais, gravação, rádio |
| Diálogo: ato | Concordância, discordância, esclarecimento, negociação, consolo, provocação |
| Diálogo: interação | Evasiva, retomada da conversa, encerramento |
| Pensamento | Dúvida, medo, desejo, suspeita, descoberta |
| Passagem marcada | Revelação, virada, conflito, construção do mundo, pesquisar, conferir continuidade |
| Tempo do trecho | Sonho, visão, simultaneidade, hipótese |

As escolhas singulares abrem uma lista pesquisável dentro do formulário, sem
uma segunda janela flutuante. Há navegação por teclado e paginação para listas
longas; Escape recolhe as opções antes de cancelar o formulário. O conteúdo da
lista determina sua altura mínima para que opções não se sobreponham ao campo
seguinte. Listas de escolhas múltiplas usam duas ou três colunas. São classificações
autorais, sem análise automática de significado ou conversão em fatos da
história, seções, datas, ocorrências ou relações não escolhidas.

Após salvar uma marcação ou criar/vincular uma ficha, o foco retorna à folha
de escrita do mesmo documento. A volta aguarda o fechamento do formulário e
não disputa o foco com outro diálogo aberto. Isso permite continuar escrevendo
e desfazer/refazer sem clicar novamente no parágrafo.

## Ajuda sob o ponteiro

O aviso genérico do cartão foi retirado. Cada projeção de parágrafo calcula a
posição Unicode real sob o ponteiro e consulta o Documento do editor, inclusive
marcações ainda não salvas. O tooltip funciona independentemente do realce
colorido e acompanha pontos diferentes do mesmo parágrafo com uma área de
validade por caractere.

A ajuda pode apresentar:

- marcações sobrepostas, campos preenchidos e pendências;
- nome ou pseudônimo escolhido e identidade da ficha;
- classificação de fala, pensamento, descrição ou passagem;
- respostas enviadas/recebidas, referências e retomadas;
- conexões recebidas de outros documentos já persistidos;
- notas autorais e datas vinculadas disponíveis;
- POV, tempo e lugar do contexto narrativo, com a seção de origem;
- referências explícitas antigas a fichas.

Ela não atribui sentido automaticamente, não salva, não executa fórmulas e não
faz chamadas remotas. Âncoras não localizadas não são apresentadas como certezas
sob o ponteiro. Há limites de quantidade e comprimento e um máximo de 26
linhas visuais; informações completas e ações ficam no detalhe da marcação.
Os controles herdam o tema nativo, sem gravar novas cores na escrita.

## Saída e limites

A tradução HTML reconhece os tipos v2 e valida os novos subtipos. O registro
interno de nomes não é emitido como atributo público nem substitui a identidade
pública da ficha ou a prosa. Versões e campos incompatíveis continuam sendo
recusados sem produzir uma saída parcial. A publicação remota não faz parte
desta entrega.

O tooltip é uma consulta; a edição e a navegação ficam no clique direito e nos
detalhes. O seletor rápido de resposta cobre o documento atual. Para alvos em
outros documentos, usa-se o gerenciamento completo já existente. Tipos pessoais
não recebem campos novos automaticamente; a capacidade de nomes desta versão
é das definições de sistema que a declaram.

Registros antigos v1 continuam legíveis. Uma marcação salva em v2 exige um
binário com essa definição para editar ou traduzir seus novos campos; não se
declara que um executável anterior compreende as novas escolhas. Versões
futuras desconhecidas continuam opacas no núcleo.
