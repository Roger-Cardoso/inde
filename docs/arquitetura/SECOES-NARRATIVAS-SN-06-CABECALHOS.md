# SN-06 — pais sem prosa e cabeçalhos com entrada explícita

Uma seção que contém apenas subseções continua sendo um destino estrutural.
O parágrafo anterior não representa todas as posições possíveis da árvore.
Alt+↑ não pode ignorar um pai sem prosa própria para entrar diretamente na
raiz ou na subseção irmã anterior.

O planejamento de movimento passa a reconhecer esse destino na mesma posição
de leitura: sai de um nível, ajusta os limites da filha e conserva a prosa, os
IDs dos parágrafos e a seleção. Abrange a primeira linha do documento e pais
com mais de uma filha. As regras anteriores de movimento físico e saída no fim
do documento permanecem cobertas pela regressão.

Cabeçalhos sem um parágrafo de escrita própria recebem uma entrada de texto
na especialidade Seções Narrativas. A entrada identifica a seção pelo ID, mesmo
quando pai e filha ou duas irmãs compartilham a mesma posição. O primeiro texto
ou Enter estabelece um parágrafo real no documento. Não acrescenta conteúdo
ao apenas aparecer na folha. O parágrafo real passa a todas as especialidades.

`write_narrative_section` prepara o alcance e as gravidades do destino e dos
vizinhos, abre a linha necessária e aplica o texto na transação existente.
Inserir antes de uma filha conserva a identidade de seu parágrafo original.
Cabeçalhos vazios existentes são reutilizados por essa entrada explícita;
não se cria outra seção para receber a digitação. Escrita órfã e encerramento
explícito conservam suas regras: o comando não reabre uma seção só pela posição.

A entrada usa a projeção nativa do mesmo buffer, sem segunda origem de prosa.
Seu cursor local vazio não sobrescreve o cursor canônico depois de um comando
aceito. Isso é necessário para letras digitadas rapidamente manterem a ordem.
Ctrl+Enter, Ctrl+Alt+Enter e Ctrl+Shift+Enter também têm encaminhamento explícito
enquanto o foco está nessa entrada. Após a criação do parágrafo, o foco passa à
projeção comum.

Na entrada ainda vazia, Backspace retira apenas o agrupamento e promove os
filhos, pela operação existente. Delete não alcança o caractere da filha ou
vizinha que está na mesma posição. O campo vazio não propaga navegação ou
exclusão local ao buffer fonte sem uma ação explícita da seção.

Não há migração de schema ou eliminação automática de seções coincidentes.
Limites ambíguos continuam exigindo restauração explícita. A criação repetida
por gesto foi testada, mas a sequência exata da duplicação relatada não foi
reproduzida; os dados disponíveis mostram identidades distintas em momentos
diferentes, e não permitem concluir que houve dois disparos do mesmo evento.
