# Seções Narrativas — cabeçalhos compactos e herança por edição

Revisão solicitada pelo autor após o corte de escrita. Preserva folha comum,
cabeçalhos coloridos, trilhos e árvore. A linha de contexto tem três colunas
iguais, com rótulo e entrada juntos: POV | caixa | Tempo | caixa | Lugar | caixa.
Não há rótulos acima das entradas ou controles Herdar, Encerrar e X aparentes.

## Herança implícita

Os campos são herdados por padrão e permanecem editáveis. Seu valor exibido é
resolvido pela cadeia de pais, sem materializar cópias nos filhos. Só uma edição
do texto estabelece uma declaração local; focar, sair ou pressionar Enter sem
editar conserva a herança. Uma edição que retorna ao mesmo texto recebido ainda
pode criar independência: o gesto efetivamente editou o campo.

Para cada campo, o resolvedor usa a declaração local mais próxima. Uma alteração
no meio da cadeia governa os descendentes que a herdam; outra edição mais abaixo
passa a governar aquela ramificação. Campos diferentes continuam independentes.
Apagar um valor pode declarar um valor local vazio, que também interrompe a
herança. Desfazer a edição restaura o estado anterior, inclusive a herança.

Novas seções irmãs recebem campos herdados do seu pai, em vez de copiar as
independências da irmã anterior. Uma raiz sem declaração superior começa sem
contexto. Não se infere POV, tempo ou lugar da prosa.

O armazenamento continua usando os campos e indicadores locais já existentes.
Texto livre é permanente; não foi substituído por integração com outro módulo.
Valores locais vazios agora são válidos. Builds antigos que os recusavam não
são leitores compatíveis com essa combinação; use o binário deste corte. Isso
não exige mudança de schema SQLite nem regravação de projetos autorais.

## Encerrar e remover

Encerrar o alcance continua disponível por Ctrl+Shift+Enter e pelo menu de
contexto do cabeçalho, em “Encerrar seção”. Não há botão aparente no cabeçalho.

“Remover seção” no mesmo menu retira o agrupamento. Backspace sem seleção no
início da primeira linha de uma seção faz a mesma operação antes de apagar
qualquer caractere. Um Backspace comum no interior do texto continua sendo
edição de texto. A regra é exposta na especialidade Seções Narrativas, onde o
agrupamento está visível. Nas outras especialidades, Backspace mantém o uso
normal de escrita.

Ao remover, prosa e ocorrências gráficas são preservadas. Subsecões diretas são
promovidas ao pai da seção retirada, ou à raiz do documento quando não há pai.
Seus campos não editados passam a herdar do novo superior; suas independências
existentes permanecem. Não se fabrica uma edição local para congelar o contexto
da seção removida. Ocorrências pertencentes ao agrupamento interno passam ao
pai; retirar uma raiz libera suas ocorrências na raiz do documento.

Desfazer restaura o agrupamento e seu contexto. Relações semânticas explícitas
que impediam uma retirada continuam protegidas. Os registros privados arquivados
preservam proveniência e não se tornam cabeçalhos públicos na exportação.

O menu do cabeçalho tem precedência sobre o menu genérico do parágrafo, inclusive
quando o clique ocorre em uma entrada. Nenhuma ação depende do cursor estar na
mesma seção do cabeçalho que foi clicado.
