# SN-04 — correções de movimento, foco e árvore

Abra **Abrir-INDE-Seções** na pasta entregue. É o editor nativo já compilado.
Cada abertura dessa entrada prepara uma cópia fictícia e um perfil novo em
`testes/`. O modelo `DEMONSTRACAO.inde` permanece intacto.

1. Em Escrita, abra **Subseção parcial — movimento** e a especialidade
   **Seções Narrativas**. Posicione o cursor em “Dois.” e pressione **Alt+↑**.
   O bloco deve subir e assumir o contexto do destino. Desfaça.
2. Clique com o botão direito no cabeçalho **Subseção parcial** e escolha
   **Remover seção**. Os elementos passam para a seção pai. Volte a “Dois.”
   e use **Alt+↑**: o bloco deve continuar podendo se mover. Desfaça apenas
   esse movimento. No fim de “Dois.”, pressione Enter e escreva outro parágrafo.
   Esse novo bloco também deve aceitar Alt+↑ e Alt+↓.
3. Abra **Movimento — subseção removida**. Essa cópia já contém o histórico de
   uma subseção retirada. Experimente mover “Dois.” com Alt+↑.
4. Abra **Teclado — seções**. No fim de “Raiz.”, pressione **Ctrl+Tab** várias
   vezes. O foco deve visitar título da Filha → POV → Tempo → Lugar → texto
   da Filha. **Ctrl+Shift+Tab** faz o caminho inverso. Edite os campos pelo
   teclado; o contexto continua sendo editado no próprio cabeçalho.
5. Abra as ferramentas de Seções Narrativas. **Filha** deve ser filha direta
   de **Base**, e **Profunda**, filha direta de **Filha**. Não existe agrupador
   artificial “Passagens”. Use as setas para recolher e expandir os ramos.
6. Salve, encerre e reabra a mesma cópia com `bin/inde` e o caminho do arquivo
   `testes/<pasta criada>/Projeto.inde`. A entrada de demonstração cria outra
   cópia a cada abertura.

Continuam disponíveis Enter dentro da seção, Backspace progressivo no início
de um bloco após a seção, Ctrl+Enter para seção irmã, Ctrl+Alt+Enter para
subseção e Ctrl+Shift+Enter para sair. Ctrl+↑/↓ conserva a navegação normal.

Uma passagem parcial que seria partida pelo movimento continua protegida.
Referências semânticas explícitas também podem impedir uma operação que
alteraria seu trecho. Retirar um agrupamento preserva seu histórico, mas esse
histórico sozinho não deve prender os parágrafos no lugar.
