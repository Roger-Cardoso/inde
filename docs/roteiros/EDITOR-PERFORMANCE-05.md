# Experimente o EDITOR-05

Abra **Abrir-INDE-Editor** na pasta entregue. Cada abertura usa uma cópia
fictícia e um perfil novo em `testes/`. Entre em **Manuscrito de performance**.

1. Clique num parágrafo perto do começo; depois role para o meio sem mover o
   cursor. Escolha uma linha como referência e alterne **Leitura limpa**.
   A linha deve permanecer no mesmo lugar possível da tela, sem voltar ao cursor.
2. Troque pelas dez especialidades. Abra e feche **Propriedades**, **Navegação**,
   a faixa de ferramentas e **Foco**. Compare também os temas claro e escuro.
3. Abra **Impressão…**, explore a preparação e use **Voltar à escrita**. Repita
   com **Exportação HTML…**. A folha autoral deve voltar ao ponto de leitura.
4. Escreva normalmente, crie parágrafos com Enter, apague vazios e experimente
   Desfazer/Refazer. Reordene um bloco com Alt+↑/↓; a navegação intencional deve
   continuar funcionando e o conteúdo deve manter suas identidades.
5. Abra as propriedades de parágrafo, réguas, tabela, fórmula e equação; cancele.
   O formulário deve devolver o foco à escrita sem reconstruir toda a folha
   quando o estado continua compatível.
6. Use **Localizar** para pesquisar um termo longe do ponto atual. Continue
   digitando no campo: o resultado deve aparecer na folha e o foco deve
   permanecer na busca. Feche a busca e confira a linha de referência.
7. Entre em **Notas de performance** e volte ao manuscrito. Salve, encerre e
   reabra sua cópia usando `bin/inde testes/<pasta>/Projeto.inde`.
   A posição é uma preferência desse perfil; abrir o lançador novamente cria
   outra cópia e outro perfil.

Quando buscar um termo, clicar numa seção da árvore ou rolar manualmente,
a tela deve obedecer ao destino escolhido. Preservar a leitura não deve
impedir a navegação. Se o próprio trecho for excluído/ocultado ou não houver
espaço de rolagem suficiente no limite do documento, o editor usa o vizinho
sobrevivente ou a posição disponível.
