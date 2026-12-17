# EDITOR-03 — organizações editoriais, apresentação e preparação de saída

Corte de 12 de dezembro de 2026, sobre `feature/inde-p5-single-file`.
As abas de conteúdo ao estilo Google Docs foram descartadas. Permanecem as
especialidades do INDE e sua folha compartilhada, com narrativa e reordenação.
A implementação continua em C++20/GTK4/gtkmm; o navegador é uma opção de
conferência do HTML produzido, sem WebKit dentro do editor.

## Autoridades e compatibilidade

- `project::Document` continua dono do texto, identidades dos parágrafos,
  alternativas, referências e semântica. Aparência não cria um segundo corpo.
- O workspace composto continua dono da apresentação e de seu histórico e
  recuperação. A extensão EDITOR-03 usa `INDE-OBJ01-COMPOSITE-P2D2-7` somente
  depois de uma edição explícita de aparência/guias/perfis. Estados anteriores
  continuam legíveis; criar uma vista não converte automaticamente o formato.
- O arquivo único `.inde` transporta o mesmo banco e os workspaces compostos.
  Não foi reintroduzido salvamento normal por diretório.
- A organização editorial referencia documentos. Cada estrutura pode colocar
  o mesmo documento em uma unidade, com ordem própria; remover essa colocação
  não remove a escrita. O vínculo editorial antigo permanece como origem e
  fallback quando não existe decisão explícita para aquela estrutura.
- As novas tabelas de colocações e histórico são criadas na primeira escrita
  explícita nessa capacidade. Não há alteração global do número do schema
  nem migração executada sobre projetos autorais nesta entrega.
- Um executável anterior que não conhece a composição 7 não deve ser usado
  para editar um projeto que já adotou essa capacidade. Preserve uma cópia
  antes de experimentar uma edição anterior.

## Organização do Manuscrito

A árvore usa unidades editoriais, seus pais e as colocações dos documentos.
Documentos sem colocação na estrutura escolhida ficam em um grupo explícito.
A consulta pagina os resumos; não fica limitada aos primeiros cem documentos.
O seletor escolhe a vista desta sessão e não ativa outra estrutura.
A principal é a escolha inicial por Obra. Estruturas secundárias podem ser
abertas e editadas sem ativação, inclusive ao aplicar modelos de unidades.

O gerenciador permite criar/duplicar organizações, definir principal, criar
unidades, colocar/retirar documentos, ordenar colocações e desfazer/refazer
estas operações. Duplicação referencia os mesmos documentos e confere o
caminho hierárquico das unidades; não associa pelo primeiro título parecido.
Consultas de Documentos, árvore estrutural, produção e seleção de Site usam
as colocações. A projeção de produção restaura os metadados canônicos antes
de conferir snapshots compostos, sem reescrever a origem para satisfazer o
exportador.

As escritas usam transação, FKs e revisão esperada. A revisão inclui a
organização observada, os vínculos de origem e a posição das unidades, para
recusar decisões antigas mesmo após mudanças feitas por outro caminho.
O histórico de colocações é próprio; não foi declarado um novo histórico
global que englobe texto, apresentação e organização.

## Apresentação dos objetos e dos parágrafos

`editor_design` valida propriedades tipadas, limites numéricos, cores,
identidades, ciclos de estilos, recortes e medidas de página. O comando
`edit_design` passa pelo histórico, pela gravação e pela recuperação já
existentes no workspace composto. Estilos admitem herança e ajustes locais;
a interface cria, aplica, atualiza, desvincula e exclui estilos conservando a
aparência dos objetos vinculados.

Parágrafos têm espaço antes/depois, entrelinha real na projeção GTK, recuos
esquerdo/direito, primeira linha, alinhamento e intervalo de tabulação. A
entrelinha usa uma tag privada da projeção; não altera o corpo do Documento.
Enter herda tipografia e estilo do parágrafo anterior, sem copiar posição
flutuante, grupo ou retângulo. Identidades aposentadas conservam a aparência
necessária para retornar com o histórico textual.

A superfície nativa mede e posiciona os mesmos widgets da escrita. Há fluxo,
posição livre, referência ao ponto na sequência, medidas, camada, rotação,
espelhamento, bloqueio de arraste, proporção, grupo, alinhamento e distribuição.
Ctrl+arrastar move; Ctrl+Shift+arrastar redimensiona. As coordenadas do evento
vêm da superfície da janela, para que a prévia não altere a referência do
próprio arraste. Escape cancela a prévia sem gravar. O uso de Ctrl evita o
conflito comum entre Alt+arrastar e o gerenciador de janelas Linux.

A relação com texto pode reservar acima/abaixo, envolver o retângulo por
blocos, ficar à frente ou atrás. O envolvimento atual não recorta cada linha
de um mesmo parágrafo. Linhas de dois objetos continuam usando o arranjo
existente; é necessário voltar à coluna única antes de tornar um membro
flutuante. A validação também recusa essa combinação no núcleo.

Guias e régua usam coordenadas da folha autoral, em pixels. Clique na régua
acrescenta uma guia; o formulário permite editar/remover guias, controlar sua
visibilidade e configurar o encaixe. Rotação, recorte, espelhamento, borda,
preenchimento, sombra, brilho, opacidade e reflexo de figura conservam o
recurso original. Cores de exibição acompanham o tema sem gravar outra cor
autoral nem substituir os widgets a cada troca.

## Preparação de impressão e HTML

A escrita não se tornou WYSIWYG global. A preparação lê o estado atual por
`Session::output_snapshot()` e não salva nem executa comandos mutáveis de
fórmula. O perfil de papel tem dimensões/margens em milímetros na interface,
cabeçalho, rodapé, numeração e regras de parágrafo. Pango/Cairo compõem páginas
registradas; a prévia e o PDF reproduzem essas mesmas páginas.

O perfil inicial de papel é de leitura linear: posições livres e rotação da
folha são adaptadas à sequência, com aviso. O conteúdo das linhas lado a lado
é empilhado nesse perfil. Tabelas mantêm células, cores, bordas, medidas e
cabeçalho repetido ao quebrar de página; uma linha que não cabe é recusada,
sem cortar texto. Nem todo acabamento da folha tem tradução para esse perfil.
Isso não declara paridade com o mecanismo de paginação do Word.

O HTML conserva a grade lateral, objetos, equações, resultados, tabelas e
apresentações traduzíveis. Tem largura de leitura, fonte e cores próprias.
A vista nativa serve para conferir conteúdo e sequência; o comando de
conferência abre o HTML local no navegador para ver a aparência exata.
As posições livres da folha não são impostas como coordenadas fixas sobre uma
leitura responsiva. DOCX/EPUB e a produção antiga continuam com seus limites
próprios; não foram apresentados como tradutores completos da composição nova.

## Limites de validação

O relatório do corte separa testes técnicos, evidência de interface e aceite
humano. Aprovação automatizada não constitui aceite do autor, publicação,
instalação em outro computador ou equivalência integral com o Word.
