# Matriz dos 50 testes — publicação de novels e comics

Rodada focal de 2026-12-05. Dados fictícios; 15 verificações do modelo nativo, 20 de geração/pacote e 15 percursos em Chrome real. O navegador recebeu ações DOM e teclas por CDP. Os 50 itens abaixo são casos distintos; repetições não aumentam a contagem.

| Caso | Verificação | Resultado |
| --- | --- | --- |
| N1 | Texto curto em uma única unidade é preparado | Passou |
| N2 | Comic cadastrado não entra automaticamente no Site | Passou |
| N3 | Mesma Obra seleciona novel e comic e conserva a seleção | Passou |
| N4 | Retrato público omite origem privada e arte não usada | Passou |
| N5 | Revisar comic selecionado invalida a preparação | Passou |
| N6 | Revisar comic fora da seleção conserva a preparação atual | Passou |
| N7 | Comic repetido no catálogo é recusado | Passou |
| N8 | Retirada de comic selecionado pede sua remoção do catálogo | Passou |
| N9 | Seleção com revisão antiga é recusada | Passou |
| N10 | Retirar e restaurar comic preserva identidade e exige seleção explícita | Passou |
| N11 | Reabrir Projeto conserva catálogo misto e revisão | Passou |
| N12 | Salvar como conserva os vínculos e invalida preparação da origem | Passou |
| N13 | Domínio próprio do Pages recusa prefixo de pasta inexistente | Passou |
| N14 | Pages padrão preserva maiúsculas do repositório e recusa caminho diferente | Passou |
| N15 | Catálogo reúne Obra mista e Obra apenas comic sem Documento obrigatório | Passou |
| G01 | Uma Obra, uma unidade e três palavras geram capítulo público | Passou |
| G02 | Base HTML e links preservam /Literature com maiúscula | Passou |
| G03 | Fragmento do capítulo contém o texto curto integral | Passou |
| G04 | Novel e comic da mesma Obra geram um único cartão | Passou |
| G05 | Comic tem leitor, transcrição e recursos próprios | Passou |
| G06 | Obra somente comic dispensa capítulos e download de novel | Passou |
| G07 | Obras distintas convivem no catálogo sem misturar identidades | Passou |
| G08 | Catálogo vazio respeita seleção vazia e preserva biblioteca | Passou |
| G09 | Domínio próprio gera raiz, canonical e CNAME coerentes | Passou |
| G10 | Pages padrão inclui manifesto e destino para revisão de envio | Passou |
| G11 | Domínio próprio com /biblioteca é recusado antes da saída | Passou |
| G12 | Caminho de repositório com caixa errada é recusado | Passou |
| G13 | Hash diferente impede gerar retrato adulterado | Passou |
| G14 | Imagem inexistente no comic é recusada sem pacote parcial | Passou |
| G15 | Comic duplicado é recusado no retrato | Passou |
| G16 | Comic que aponta para outra Obra é recusado | Passou |
| G17 | Edição repetida não sobrescreve arquivos públicos | Passou |
| G18 | ZIP e hashes correspondem à saída sem dados privados | Passou |
| G19 | Retrato após reabertura conserva identidade pública do comic | Passou |
| G20 | Arquivo único .inde transporta seleção mista e comic | Passou |
| B01 | Biblioteca mostra uma Obra com Novel + Comic | Passou |
| B02 | Abrir a Obra mostra os dois caminhos de leitura | Passou |
| B03 | Primeiro capítulo abre texto curto completo | Passou |
| B04 | Concluir capítulo e voltar mostra progresso de 100% | Passou |
| B05 | Recarregar preserva progresso e permite continuar | Passou |
| B06 | Sumário abre, fecha por Escape e devolve foco | Passou |
| B07 | Preferências de leitura aplicam tema e fonte | Passou |
| B08 | Novel funciona em celular sem rolagem horizontal | Passou |
| B09 | Link da Obra abre o leitor de comic com três quadros | Passou |
| B10 | Modo quadro a quadro navega e respeita os extremos | Passou |
| B11 | Modos celular, vertical e página conservam os balões | Passou |
| B12 | Transcrição preserva descrição, texto árabe e sons | Passou |
| B13 | Pausa de animações e legendas dos sons alternam | Passou |
| B14 | Comic retorna à novel, à Obra e à biblioteca | Passou |
| B15 | Obra somente comic abre sem controles de novel e sem erros web | Passou |

O roteiro GTK do gerenciador, os testes de regressão anteriores, o provedor GitHub fictício e a conferência do pacote instalado são complementares e não compõem esta contagem.

A primeira tentativa de navegador revelou três erros no próprio roteiro (comparação de texto transformado por CSS, evento errado na preferência e variável de avaliação repetida). Na segunda, os 15 percursos passaram e o encerramento encontrou uma escrita tardia no perfil temporário. O roteiro foi corrigido; a terceira terminou normalmente. A rodada 02 repetiu os casos com fonte real incorporada e terminou 50/50. Os resultados das tentativas foram conservados.
