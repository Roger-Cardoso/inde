# EDITOR-05 — fluidez e continuidade da folha

O editor mantém o mesmo Documento, histórico, identidades e folha compartilhada
entre especialidades. Este corte trata o tempo gasto no caminho de interação e
a posição de leitura; não acrescenta uma segunda autoridade para o conteúdo.

## Posição de leitura

Uma posição visual é um caractere de um parágrafo identificado, acompanhado de
sua coordenada vertical. Não é uma porcentagem da altura do manuscrito. Mudar
cabeçalhos, largura, fonte ou espaçamento altera essa altura sem necessariamente
mudar o lugar que o escritor estava lendo.

`EditorViewportContinuity` captura até três parágrafos visíveis em fluxo. Usa o
primeiro sobrevivente e seu deslocamento Unicode. Se um parágrafo ocupa a tela
inteira, usa um caractere visível dentro dele. Objetos flutuantes não servem de
âncora: movê-los intencionalmente não deve arrastar a página junto.

A restauração acompanha os frames de layout, respeita limites de rolagem e é
limitada a 60 frames. Não conclui por estabilidade enquanto a identidade
ainda não está montada; a ausência definitiva usa o limite e o fallback. Não há espera bloqueante na thread GTK. Uma rolagem manual,
um clique no texto ou uma navegação explícita cancelam a restauração anterior.
Restaurar foco não equivale a revelar o cursor. `reveal_text` pode revelar a
seleção canônica sem retirar foco da busca; `focus_text` continua disponível
para navegação que pede foco na escrita. A revelação acompanha até 60 frames
para incorporar a geometria tardia de TextViews antes fora da tela. A revelação é interrompida se
a seleção mudar, o alvo sumir ou houver entrada manual; nenhuma espera bloqueia
a thread GTK. A busca abre sem animação de altura e uma seleção já existente
não provoca nova navegação. Acompanhamento da digitação,
busca, árvore e gestos de movimentação continuam podendo revelar seu destino.

Quando a folha fica oculta, a última âncora válida é conservada. A preparação
de impressão/HTML tem um ponto de retorno explícito para voltar à escrita.
As preferências de vista passam a incluir uma pequena entrada `sheet`, com
versão, IDs, offsets, coordenadas relativas e a origem da viewport na janela.
Com a origem disponível, a reabertura conserva a coordenada na tela; preferências
anteriores sem esse campo continuam usando sua posição relativa. Conversões
GtkTextView de buffer para janela incluem a rolagem local e as margens. Não
contém prosa.
Ela acompanha a captura de vista, a posição por documento e a barreira do
arquivo único. Não altera o schema de projetos nem o conteúdo autoral.

Se o trecho foi removido/ocultado, usa-se uma âncora vizinha; sem sobreviventes,
aplica-se a posição numérica dentro dos limites possíveis. No início/fim do
documento ou quando a tela fica menor, o limite físico pode impedir manter a
coordenada anterior. Uma busca ou navegação pedida pelo usuário deve mudar a
região exibida; a preservação não transforma esses comandos em ações inertes.

## Trabalho evitado na interface

- Reabrir o mesmo Documento já ativo preserva a sessão quando a comparação
  completa é idêntica; uma mudança continua pelo caminho normal de recarga.
- A folha já vinculada não readota um Documento idêntico quando só se trocam
  instrumentos. A condição exige que os editores necessários já existam;
  não permite pular sua montagem inicial.
- Consultas por identidade e unidades de leitura são indexadas por estado.
  Todos os pontos de substituição do JSON descartam os índices com ponteiros.
- Cabeçalhos consultam um índice dos parágrafos, em vez de procurar cada linha
  novamente na lista inteira.
- Projeções invalidam conteúdo/tags apenas nos intervalos tocados pela edição.
  Marcas GTK continuam deslocando os intervalos; a seleção é atualizada onde
  seu valor local precisa mudar. IME e substituições entre blocos mantêm os
  guardas de entrada já existentes.
- A superfície compartilha propriedades de apresentação imutáveis entre seus
  retângulos, usa um único conjunto de valores padrão e ordena ponteiros no
  desenho. Não clona todos os mapas de estilo a cada frame. Reaplicar o mesmo
  espaçamento não solicita outro layout.
- Cancelar um formulário reutiliza a reconciliação compatível. Uma alteração
  incompatível ou reconstrução pendente conserva o caminho de reconstrução.

## Reutilização de validações no núcleo

A chave de uma projeção é o conjunto completo de bytes do snapshot, o Projeto,
o perfil e o hash da origem. Não se usa só o texto ou o número da revisão.
O Documento original também é reaproveitado por bytes exatos. A adoção pode
reutilizar as projeções anterior e posterior já verificadas na mesma operação.

As leituras SQLite têm dois caches de representações validadas, um para o
salvo e outro para o trabalho. A reutilização exige bytes idênticos, mesma
versão e o mesmo conjunto de blobs, cujos bytes são lidos e rechecados por SHA.
Snapshots maiores que 4 MiB não entram nesses dois caches. Os blobs são
imutáveis e compartilhados; não se copiam imagens a cada hit.

Em cada acesso continuam as verificações de application_id/user_version,
journal, tamanho, SHA do snapshot, arquivo de origem congelada, contagem e
bytes dos blobs, referência à base e geração. Conteúdo ou dependência diferente
volta ao validador integral. As importações externas sem cache continuam no
caminho integral.

O candidato de checkpoint recebe validação integral antes da escrita. Sua
representação verificada pode alimentar o cache usado no readback; os bytes e
as dependências efetivamente lidos precisam corresponder. SQL transacional,
CAS, synchronous=FULL, comparação da leitura de volta, tratamento de resultado
incerto, recuperação e orçamento de histórico permanecem ativos. A otimização
não elimina a barreira de gravação nem aceita dados pela aparência do nome.

## Medição

O benchmark isolado executa um aquecimento e nove amostras por operação em
250 e 1.000 parágrafos. O benchmark geral exercita buscas e estatísticas em
1 MiB de texto, revisão linguística, Comic e ordenação editorial de 10.000 nós.

O driver gráfico observa o aplicativo, mas todas as alterações vêm de teclado
e mouse X11. Seu modo opcional de observação rápida evita percorrer subárvores ocultas e filhos de
unidades fora da tela; o buffer autoritativo é lido antes desse corte; a renderização real e o Documento completo continuam
ativos. Ele registra e confere que esse corte de observação ocorreu. Tempos
que incluem despacho, polling e estabilização do teste não são apresentados
como latência pura do editor nem comparados a uma instrumentação diferente.

Os resultados, falhas encontradas, limites e hashes ficam no relatório de
validação deste corte. Não há alegação de velocidade constante para qualquer
manuscrito nem de virtualização dos widgets de todos os parágrafos.
