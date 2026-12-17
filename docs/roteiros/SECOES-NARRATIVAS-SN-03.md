# SN-03 — escrita e reordenação pelo teclado

Abra **Abrir-INDE-Seções** na pasta entregue. O programa já está compilado.
Cada abertura dessa entrada cria uma cópia fictícia e um perfil novo em `testes/`.

1. Abra Escrita → **Teclado — seções** → **Seções Narrativas**. Há três níveis
   de seção terminando em “Fundo”, seguidos do parágrafo órfão “Solto.”.
2. Clique no início de “Solto.” e pressione **Backspace**. O parágrafo entra
   na **Base**, sem perder texto ou a quebra de parágrafo. Pressione novamente:
   entra na **Filha**. Mais uma vez: entra na **Profunda**. Confira os trilhos
   e a abrangência dos cabeçalhos. Desfaça as três incorporações para retornar.
3. Posicione o cursor em “Solto.” e use **Alt+↑**. O bloco sobe na ordem de
   leitura, passa para antes de “Fundo” e entra no contexto dessa posição.
   Desfaça, posicione o cursor em “Fundo” e use **Alt+↓**: ele passa para depois
   de “Solto.”, fora das seções. A seção que ficou vazia permanece disponível.
4. Dentro de um parágrafo de uma seção, pressione **Enter** e continue digitando
   imediatamente. O novo parágrafo e o cursor continuam nessa seção. Confira
   também dois Enters seguidos no fim da passagem e a remoção do parágrafo vazio.
5. Troque para Texto e experimente Enter: é a mesma folha, com o mesmo contexto,
   embora os instrumentos de Seções Narrativas estejam ocultos.
6. Salve e encerre. Para retomar a mesma cópia, abra `bin/inde` com o caminho
   `testes/<pasta criada>/Projeto.inde`; a entrada de demonstração cria outra cópia.

Backspace no início da primeira linha de uma seção continua retirando o
agrupamento, como definido no corte compacto. A incorporação progressiva atua
no bloco que está depois dos limites anteriores, sem retirar seu próprio
cabeçalho. Quando não há nível anterior para incorporar, vale a edição normal
de texto. Backspace com seleção e composição IME não são convertidos em
incorporação estrutural.

Alt+↑/↓ move o bloco de leitura que contém o cursor, incluindo folhas alternativas
inseparáveis. O contexto de destino é o do bloco vizinho; campos locais de
passagens que viajam inteiras dentro do bloco permanecem. Movimentos que
fragmentariam marcações protegidas são recusados sem alterar o manuscrito.
Ctrl+↑/↓ permanece disponível para a navegação normal de texto.

Para criar agrupamentos pela escrita, permanecem Ctrl+Enter (irmã),
Ctrl+Alt+Enter (subseção) e Ctrl+Shift+Enter (sair da seção). A edição de contexto
continua nos cabeçalhos, com os campos na mesma linha.
