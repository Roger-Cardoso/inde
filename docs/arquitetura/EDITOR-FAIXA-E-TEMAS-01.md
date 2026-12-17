# Editor integrado: faixa de instrumentos e temas — EDITOR-01

11 de dezembro de 2026. Integração autorizada após a aprovação da casca nativa
em `prototipos/editor-word-nativo/`. Checkout `obj01-audit`, branch
`feature/inde-p5-single-file`, base Git `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`.
O checkout já continha o desenvolvimento das etapas anteriores; a entrega
inclui esse estado de trabalho e não corresponde apenas ao commit base.

## Organização funcional

A área de trabalho é escolhida no cabeçalho. As dez especialidades continuam
operando o mesmo documento e a mesma folha mista. A faixa superior reutiliza
os controles de escrita, marcação, análise, vínculos e estrutura; a faixa de
objetos reutiliza seus callbacks de inserção, edição e organização. A faixa
pode ser recolhida sem deixar a altura reservada.

A barra da vista mantém a identidade do documento, acesso à biblioteca,
histórico, navegação, propriedades e inserção transversal de imagem PNG,
tabela, fórmula/cartão e equação. Ações incomuns do histórico de objetos e
recuperação permanecem no menu do documento. Salvar projeto continua sendo
a confirmação do arquivo único, com as proteções anteriores.

A navegação lateral contém documentos reais do projeto e itens da folha nas
especialidades de estrutura/objetos. A árvore narrativa conserva os IDs e o
aninhamento. O painel direito contém propriedades, consultas e formulários
reais; os formulários deixam a folha visível e conservam Aplicar/Cancelar.
Um formulário pendente bloqueia a escrita e comandos incompatíveis. A troca
de especialidade conserva o fluxo existente de aplicar/cancelar o rascunho.

Os menus de clique direito e os atalhos narrativos continuam existentes. Não
há novo cadastro de seção, painel de contexto narrativo separado ou comandos
para reordenar seções. As bases internas da SN-08 permanecem sem exposição
na interface. POV, tempo e lugar continuam no cabeçalho da própria seção.

## Preservação durante revisão e reordenação

O teste com texto maior revelou que a adoção de parágrafos novos podia
inseri-los entre dois objetos de uma linha visual. Isso ocorria quando a
ordem visual do par diferia da ordem autoral. A fundação agora trata esse
par de objetos como uma unidade ao escolher a posição visual de inserção;
a ordem autoral continua independente. A correção é limitada a pares sem
parágrafos, preservando suas identidades, proporções e espaçamento. Não
cria uma nova regra para colocar seções lado a lado.

Um teste do núcleo reproduz a perda antes da correção e verifica substituição
do texto, adoção de estados de desfazer/refazer e reabertura com o mesmo par.
A navegação da folha também reutiliza os botões por identidade, atualizando
rótulos e posições sem reconstruir a lista inteira em cada alteração.

## Cores e dados autorais

A paleta usa cores nomeadas de fundo e texto para faixa, folha, painéis,
campos, seleções, cabeçalhos e indicadores de reordenação. Regras específicas
das tabelas prevalecem sobre as regras genéricas dos botões. As legendas das
células recebem sua própria cor, evitando herança indevida do tema.

Quando uma cor autoral de texto/célula não tem contraste suficiente sobre seu
fundo de exibição, `readable_ink` oferece uma cor legível somente na projeção.
A cor original continua no documento/estado da tabela e é usada pela captura
de formatos, persistência e publicação. A troca de tema não é uma edição, não
cria uma entrada de histórico e não reescreve a aparência autoral.

O código de geração do overlay aplica a integração de forma determinística;
os arquivos congelados da base schema 37 não são modificados. Não há migração
de schema, conversão de projetos ou alteração de formato nesta etapa.

## Verificação

O relatório em `docs/validacao/VALIDACAO-EDITOR-FAIXA-E-TEMAS-01.md` identifica
os comandos executados, resultados, imagens, limites e entrega compilada.
O teste `tests/project_file/test_native_editor_chrome.py` usa a sonda somente
para observar; todas as alterações são feitas por teclado e mouse, sobre um
projeto fictício e com perfil isolado. A verificação de contraste testa
combinações de fundos, tintas e transparência, inclusive preservação de cores
já legíveis. A avaliação humana do uso continua separada dos testes técnicos.
