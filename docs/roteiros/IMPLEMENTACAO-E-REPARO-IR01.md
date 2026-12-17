# Teste nativo — Implementação e Reparo (IR-01)

**Revisão r4 — clique da roda para navegar e estrutura das páginas adaptada.** F2 e clique da roda abrem o mesmo menu entre módulos; abas e instrumentos continuam diretamente nas páginas.

A demonstração usa o executável C++/GTK e arquivos `.inde` reais, com dados fictícios. Não é uma simulação. O roteiro não pede abertura de obras pessoais.

Abra `Abrir-INDE-Implementacao-e-Reparo.sh`. A primeira abertura cria uma cópia dos modelos e um perfil isolado. As próximas aberturas retomam essa mesma cópia, inclusive a memória de navegação. `--nova` cria uma execução nova. A pasta utilizada é informada no terminal; os modelos permanecem intactos.

## Escrita e consulta

1. Pressione **F2 → 3 → 1** para abrir a Biblioteca. Abra **A ponte**.
2. Selecione algumas palavras no parágrafo de Lia e role a folha. Observe o trecho de origem.
3. Pressione **F2 → 2 → 2**. Digite **Lia** e pressione **Enter** para abrir a primeira ficha. Consulte nome, resumo e apelido.
4. Pressione **F2 → 0**. Confira o mesmo documento, seleção e posição de leitura.
5. Abra F2 e feche com **Esc**. A seleção deve continuar intacta.
6. Passe o mouse sobre **Lia** no primeiro parágrafo longo: o vínculo explícito informa a entidade. **Ctrl+clique**, ou **Alt+Enter** com o cursor no vínculo, abre a ficha. **F2 → 0** permite retornar.

A opção **0** conserva a origem da consulta e é separada do último estado de cada ambiente. Entrar normalmente em uma área pelo F2 retoma o estado daquela área. Abrir um documento a partir da Biblioteca inicia uma tarefa de escrita.

## Instrumentos e texto

- As abas **Texto, Semântica, Estrutura e Composição** ficam visíveis diretamente no editor, com seus instrumentos sobre a mesma folha. A barra local conserva Arquivo, Biblioteca e demais controles próprios. **F2 → I** continua como acesso alternativo; não é necessário para encontrar esses instrumentos.
- O botão **Arquivo** do próprio editor abre os instrumentos do documento: organização, exportação, recuperação e unidade editorial. O arquivo do projeto fica em **F2 → 7**.
- **Ctrl+F** procura no corpo do texto. **Pesquisar também nos objetos…** consulta células, legendas, descrições, resultados de fórmulas e fontes de equações; a lista leva ao objeto proprietário. A substituição do corpo não altera resultados calculados.
- Escreva em um parágrafo longo, use Enter, desfaça/refaça, altere a largura da janela, salve e reabra. Confira as últimas linhas sem alternar a especialização para forçar atualização.
- A movimentação de seções continua sem botões ou atalhos públicos, conforme a decisão anterior.

## Fórmulas e vocabulário offline

A folha contém o cartão **Pessoa que chega**, associado à identidade de Lia. Em Composição, edite o cartão e troque o elemento ou o apelido. Outras fórmulas podem usar `Papel.Pessoa`. Trocar esse papel não renomeia o personagem nem troca os vínculos semânticos do texto.

No seletor de cartões, **Nome de elemento da história** permite buscar uma entidade do projeto e escolher seu nome principal ou um apelido. Os nomes são resolvidos localmente; um alvo ausente produz diagnóstico, sem recorrer a outro projeto. Nos cartões **Texto por condição**, **Adicionar teste** e **Todas/Alguma** agrupam condições dentro de uma regra. A ordem das regras conserva a prioridade. Fontes avançadas não reconhecidas permanecem na escrita livre.

Para testar previsões, digite um prefixo no final de um parágrafo: `Iso`, `Lia`, `A Guar` ou `Aurim`. As fontes incluem o dicionário pessoal fictício **IsoLúmen**, a personagem, seu apelido e o mês **Aurimês**. Os dados e o modelo de português são locais. As sugestões são assistivas e não garantem uma continuação adequada em toda frase.

## Outros ambientes e persistência

1. **F2 → 2 → 5** abre Mapas. O mundo fictício **Estuário** tem uma ponte. Mude enquadramento/zoom, consulte outra área e retome com **F2 → 0**.
2. **F2 → 2 → 4** reúne Tempo da história, calendários/datas e Cronologia. Os seletores locais de Planejamento e Mapas permanecem disponíveis nas próprias páginas.
3. **F2 → 6 → 1…6** abre as páginas de Publicar. Suas abas locais também ficam visíveis. Navegar não prepara nem envia um site. Formulários com alterações ou operações em curso exigem sua conclusão/cancelamento antes de sair.
4. Salve com **Ctrl+S**, encerre e abra novamente a demonstração. Confira a retomada da mesma cópia e do último ambiente.
5. Execute o lançador com **--outro-projeto**. O segundo projeto usa os mesmos títulos, mas outra identidade e outro texto. Sua seleção e suas entidades não devem vir do primeiro. Abra o lançador sem argumentos para retornar ao primeiro.
6. **F2 → 8** reúne dicionários, aparência, teclado, configurações, preferências, ajuda e informações. **Ctrl+Shift+P** continua abrindo a busca de comandos.

Os estados da interface ficam no perfil de teste, por identidade de projeto; salvamento e recuperação autoral continuam separados. Rascunhos de formulários não são retomados automaticamente como operações depois de encerrar.

## O que observar na avaliação humana

Registre o passo e o resultado esperado/obtido caso haja falha. Priorize: retorno ao trecho, seleção, fluidez dos parágrafos, clareza do menu, facilidade para encontrar instrumentos e comportamento ao fechar com trabalho pendente. A avaliação humana, outros desktops/IME, impressora física e uso prolongado permanecem verificações distintas das regressões automatizadas.

## Clique da roda e tamanho da janela — r4

- Com o cursor e uma seleção no texto, clique na roda do mouse: o menu deve abrir sem colar texto ou deslocar a seleção. Clique novamente para fechar. Girar a roda continua rolando normalmente.
- Faça uma consulta inteira pelo mouse: clique na roda → Planejar → Personagens e mundo. Para retomar o trecho, clique na roda → Retomar. O F2 e seus caminhos por números continuam disponíveis.
- Redimensione a janela. Confira as barras locais na Biblioteca, no editor, no Manuscrito, na Cronologia e no Comic. As barras adaptáveis se reorganizam em linhas e os comandos mantêm sua função. Planejamento e Comic conservam barras compactas; no Comic, as divisórias ajustam a distribuição entre biblioteca, superfície e inspetor.
- Em Publicar, confira as seis abas: a altura do conteúdo deve ser acomodada pela rolagem interna. Os formulários Site e Edição usam duas colunas. A mudança de aba continua protegendo formulários pendentes.
