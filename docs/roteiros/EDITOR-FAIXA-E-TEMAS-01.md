# Experimentar o editor integrado — EDITOR-01

Esta é uma compilação nativa do INDE, em C++20/GTK4/gtkmm. A folha e seus
comandos estão ligados ao editor real. Não é a casca estática anterior.

Abra `Abrir-INDE-Seções` para uma cópia nova do projeto fictício e um perfil
isolado. O caminho dessa cópia aparece na saída do lançador e fica em
`testes/`. Para abrir um arquivo próprio, a entrada normal é `bin/inde`.
O pacote usa as bibliotecas GTK4/gtkmm disponíveis no sistema Linux.

1. Abra **Teclado — seções** ou **Conversa na cozinha — visual** na biblioteca.
2. Alterne as dez especialidades. Texto, imagens, tabelas e equações devem
   continuar na mesma folha; mudam os instrumentos e realces.
3. Em Texto, experimente fonte, tamanho, alinhamento, estilos, busca e
   substituição. O menu Mais estilos mantém controles menos frequentes.
4. Recolha a faixa pelo botão no canto direito. Recolha a Navegação ou
   Propriedades e confira o espaço devolvido à folha. Ctrl+Shift+F ativa Foco.
5. Em qualquer especialidade, use Inserir para tabela, imagem PNG,
   fórmula/cartão ou equação. O formulário abre à direita. Aplicar registra;
   Cancelar conserva o estado anterior. Imagens precisam de descrição
   alternativa ou marcação de decorativa.
6. Clique direito em um objeto para suas ações. Em Estrutura, use as alças
   para reordenar e colocar itens lado a lado; os atalhos Alt+↑/↓ de blocos
   continuam disponíveis.
7. Nas Seções Narrativas, edite título e contexto no cabeçalho. Ctrl+Enter
   abre uma seção; Ctrl+Alt+Enter abre uma subseção. A base futura de
   reordenação de seções continua sem controles ou atalhos nesta entrega.
8. Troque Claro/Escuro no menu de aparência. Confira campos, cabeçalhos,
   tabelas, matemática, seleções e menus de clique direito.
9. Use Ctrl+S, encerre com Ctrl+Q e reabra a cópia de teste para verificar
   conteúdo, objetos e organização. O menu do documento contém histórico
   avançado dos objetos e opções de recuperação já existentes.

Desfazer/Refazer usa o histórico da escrita quando o foco está no texto e o
histórico dos objetos quando um objeto está selecionado. Os comandos
específicos de objetos continuam no menu do documento para consulta explícita.
Os dois motores não foram substituídos por um novo histórico global.

A aceitação de aparência e fluidez depende da sua experiência. O relatório
identifica o que foi testado automaticamente e os limites dessa evidência.
