# SN-03 — parágrafo, incorporação e movimento pelo teclado

Continua o editor nativo sobre o mesmo Documento, sem alterar o schema do projeto.
Os cabeçalhos compactos e a herança por edição permanecem. A mensagem descritiva
acima de Ferramentas foi retirada da especialidade Seções Narrativas.

## Enter

Enter simples cria um parágrafo no alcance atual e posiciona a digitação nele.
O alcance é determinado pela posição e pelo parágrafo em que o autor está
escrevendo. No fim de um parágrafo pertencente a uma seção, a declaração de fim
fechado não obriga o parágrafo seguinte a nascer fora: o gesto explícito de
escrever nesse parágrafo abre a afinidade de inserção do alcance e seus pais.
Fora de uma seção, permanece a criação automática pela escrita.

A operação usa a transação normal do Documento. A folha é reconciliada antes de
restaurar foco e cursor. A restauração fica vinculada ao documento, época e
revisão, para não aplicar o cursor de uma operação antiga a uma edição posterior.
Isso vale também em Texto, onde os instrumentos contextuais estão ocultos.
Composição IME continua com o GTK; Shift+Enter não é capturado por esse comando.

## Backspace no início de um bloco

Sem seleção e na especialidade Seções Narrativas, o bloco órfão imediatamente
depois de uma seção é incorporado à seção base anterior. O texto e a quebra
entre os parágrafos permanecem. A incorporação estende limites e afinidades,
sem criar cabeçalhos, copiar declarações locais ou trocar identidades.

Cada nova pressão pode incorporar ao próximo nível da cadeia que termina
imediatamente antes: base, filha, neta. Os pais acompanham a extensão; as outras
ramificações permanecem. Aceita tanto limite antes da quebra separadora como
limite incluindo essa quebra. Se não houver outro nível elegível, vale a edição
normal de texto. Não se pula conteúdo ou uma seção irmã.

O gesto previamente definido no início da primeira linha de uma seção mantém
prioridade: retirar o agrupamento e promover os filhos, preservando prosa. Um
bloco com seu próprio cabeçalho não é tratado como órfão por esse mecanismo.
Com seleção, Backspace continua apagando a seleção; dentro de um parágrafo,
continua apagando texto. Limites pendentes não são reparados implicitamente.

## Alt+↑ e Alt+↓

Movem o bloco de leitura que contém o cursor em relação ao vizinho imediato.
O grupo inseparável de folhas alternativas continua sendo um bloco. Ctrl+setas
conserva sua navegação usual. Uma seleção atravessando vários blocos é recusada.
No primeiro/último bloco, mover além do documento não altera nada.

A operação é uma permutação por identidade sobre o motor de leitura existente.
Não simula recortar/colar. Preserva parágrafos, formatação, referências e o
deslocamento do cursor dentro do bloco. Na fronteira, o bloco sai de seus
contêineres anteriores e entra no contexto do vizinho de destino. Os valores
herdados passam a vir desse destino; o comando não inventa declarações locais
para congelar o contexto anterior. Essa é a semântica explícita deste gesto.

Passagens menores que o bloco, inteiramente contidas nele, viajam com ele, conservando campos
locais e identidades; quando necessário, seu pai passa a ser o contêiner de
destino. Uma seção que perde seu último bloco permanece como contêiner vazio.
Seu marcador é mantido dentro do pai, sem estender o pai sobre texto alheio.
Os limites são recalculados a partir dos IDs existentes, com validação final.

Os controles gráficos de objetos e a ordem de outros módulos não são movidos
por esse atalho textual. Os registros e atributos de apresentação de imagens
e tabelas não são reescritos pelo comando.
Não é um comando para arrastar toda a composição. Reordenações que partiriam
uma referência textual protegida ou um contexto parcial que não viaja inteiro
são recusadas, sem alteração parcial do manuscrito. Faixas independentes
cruzadas continuam fora deste contrato.

## Histórico, armazenamento e observação

Enter, incorporação e movimento passam pelo histórico existente. Salvar e
recuperar continuam usando o arquivo único `.inde`. Não se abre nem migra projeto
autoral durante os testes. O observador de usabilidade ganhou somente uma
consulta de contexto, limites e identidades; não executa as mutações dos testes.
Os percursos usam mouse e teclado reais e verificam a ordem visual da folha.
