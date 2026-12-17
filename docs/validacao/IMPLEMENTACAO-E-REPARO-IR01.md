# Implementação e Reparo — IR-01

Corte local iniciado em 16/12/2026 e retomado em 17/12/2026 (Bahia), no checkout `obj01-audit`, branch `feature/inde-p5-single-file`, sobre `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`, com alterações locais preexistentes e novas. Não houve commit, push, publicação ou instalação global.

A revisão atual das páginas e do atalho do mouse é a **r4**, descrita em [Estrutura das páginas e navegação pelo mouse](ESTRUTURA-PAGINAS-E-MOUSE-R4.md). Os registros r2 e r3 abaixo preservam o histórico da entrega.

Este relatório distingue implementação, evidência técnica e avaliação humana. O plano de referência é [Implementação e Reparo](../arquitetura/IMPLEMENTACAO-E-REPARO.md); o teste utilizável está no [roteiro IR-01](../roteiros/IMPLEMENTACAO-E-REPARO-IR01.md).

## Navegação e continuidade

O navegador temporário abre com F2, conserva as oito áreas e sua ordem e aceita números, teclado numérico e mouse. Esc recua um nível; F2 fecha. Números são interpretados pela árvore lógica, sem esperar a animação de ativação de botões. Na revisão r3, a navegação global entre módulos continua recolhida no F2. As abas e os instrumentos locais foram restaurados: Texto, Semântica, Estrutura e Composição ficam visíveis diretamente no editor; Planejamento, Mapas e Publicação conservam sua navegação interna. F2 → I permanece apenas como acesso alternativo.

Publicar passou a ser uma página do ambiente principal; suas seis entradas conservam os serviços e as guardas existentes. Projeto e INDE encaminham para comandos reais, sem executar uma operação remota apenas por abrir o navegador. O primeiro projeto sem obras abre em Obras; a orientação inicial sobre F2 tem marca persistente por projeto.

A memória registra vistas em RAM e nas preferências do perfil, identificadas pelo UUID do projeto. Além de Escrita, Planejamento, Manuscrito, Revisão e Comic, o contexto principal inclui Obras, Cronologia e Cartografia. Publicação registra página, site, edição e posições de rolagem. Fichas do Planejamento acrescentam posição e expansões; a biblioteca de Tempo conserva consultas e rolagem. Formulários de Tempo, mapas e Publicação mantêm guardas de saída; formulários incompletos não se tornam operações retomadas automaticamente após encerrar.

A origem da consulta é separada da memória do destino. Uma nova travessia explícita entre ambientes registra o ponto de saída; a exploração das páginas internas conserva a origem. Abrir um documento pela Biblioteca inicia uma tarefa de escrita. Vínculos autorais aproveitam seu contexto de origem no retorno por F2 → 0. Restaurar uma vista não restaura conteúdo autoral antigo.

O salvamento captura a localização antes de transferir o foco à janela de progresso. A confirmação reaproveita a folha quando sua estrutura não mudou; a restauração de seleção aguarda o mapeamento e a passagem inicial de foco do GTK. Entradas novas cancelam restaurações pendentes pertinentes.

## Reconciliação dos reparos recuperados

| ID | Resultado do corte e alcance |
| --- | --- |
| R01 | Altura da projeção textual acompanhada após alocação, alterações e tags, usando o layout real do GTK. Regressão com parágrafo longo, fonte maior, entrelinha, janela estreita, digitação e remontagem no mesmo arranjo de rolagem da folha. |
| R02 | Confirmação do salvamento evita reconstruir uma folha sem mudança estrutural; layout é solicitado de forma agrupada. As medições do núcleo são separadas da entrada/pintura; não há declaração de latência universal. |
| R03 | Recorte com filha transporta os ancestrais necessários, limita suas âncoras ao fragmento e preserva o contexto autoral; origem integral permanece congelada. |
| R04 | Materialização remapeia referências de pai junto das novas identidades das anotações. Duas regressões verificam composição parcial e integral. |
| R05 | Passagens parciais conservam destaque no intervalo exato, mostram limites no cabeçalho/tooltip e deixam de desenhar a régua de pertencimento como se cobrissem o parágrafo inteiro. |
| R06 | A suspeita histórica não foi promovida a duplicação comprovada. Não foi introduzida fusão ou exclusão por semelhança. As regressões conservam identidades e origem. |
| R07 | Fixture e benchmark de escala selecionam o manuscrito maior, em vez de medir por engano o documento curto de notas. Medem leitura, projeção, sincronização e adoção/retorno. Uso prolongado e a meta geral de 100 ms continuam sem comprovação. |
| R08 | Retorno por F2, fechamento do menu, guardas de formulário e passagem de foco do salvamento conservam o contexto. Busca intencional pode mudar a seleção; o estado posterior à busca passa a ser a localização pertinente. Histórico, clipboard e entrada mantêm os contratos existentes e suas regressões. |
| R09 | Busca própria em células, legendas, descrições, resultados de fórmulas e fontes de equações. Alvos têm proprietário e tipo; não recebem offsets fictícios no corpo. A substituição do texto não altera um resultado calculado. |
| R10 | Novo cartão de nome de elemento: papel por variável, UUID da entidade e UUID opcional do apelido. `NOME` resolve no banco local com guarda de projeto. Mudanças de nome aparecem sem reescrever a fonte; trocar o papel não renomeia a entidade. Alvos ausentes geram diagnóstico. |
| R11 | Cartões permitem grupos Todas/Alguma, com testes adicionais e prioridade entre regras. Modelo v3 tem roundtrip; fontes avançadas não reconhecidas continuam em escrita livre. |
| R12 | Mensagens explicam limites de composição, imagens, células, fonte de fórmula e retenção. Itens retirados continuam contando quando necessários à recuperação; nenhuma coleta destrutiva automática foi acrescentada. |
| R13 | PDF/papel e HTML mantêm a preparação própria e suas regressões. As saídas textuais incompatíveis com objetos continuam recusando a perda silenciosa. DOCX/EPUB não receberam tradução integral da folha neste corte. |
| R14 | Guardas da base de seções com objetos foram preservadas. A movimentação de seções continua sem UI ou atalhos públicos, conforme a decisão expressa anterior; não foi declarada uma movimentação universal de conjuntos ainda não suportados. |
| R15 | Navegação entre módulos concentrada no F2. Na r3, abas, instrumentos e navegação interna voltam a ficar diretamente visíveis nas páginas. Cabeçalhos, vínculos e informações da página continuam no conteúdo. Avaliação de densidade pelo escritor permanece parte do teste humano. |
| R16 | Previsões offline e vocabulários pessoais, de entidades e de tempo foram preservados e revalidados. Isso não amplia o catálogo lexical revisado nem encerra suas lacunas de sentidos e cobertura; esse trabalho de dados continua identificado separadamente. |
| R17 | Validação nativa Linux com dados fictícios, reinícios e perfis separados. Outros desktops/sistemas, IME completo, impressora física e uso autoral prolongado permanecem fora da prova automatizada deste corte. |

## Evidências e limites da validação

As evidências da rodada ficam em `entregas/Implementacao-e-Reparo-IR01/`. Os registros abaixo distinguem a entrega original e a correção r3; tentativas com falha permanecem registradas junto de suas repetições.

- Release: compilação explícita do executável e dos auxiliares com os avisos exigidos pelo projeto.
- Debug com ASan/UBSan/LSan: quatro regressões focais — composição narrativa, entidade/apelido, grupos de condições e busca composta. O primeiro ensaio confinado falhou pela restrição de inspeção de processos do LeakSanitizer; a repetição isolada passou as quatro. Não constitui instrumentação de toda a interface GTK.
- GTK: entrada real em Xvfb, observador somente de leitura e capturas da interface. Dados de teste incluem duas obras com títulos iguais em projetos de UUIDs diferentes, documento longo, entidades, apelido, calendário, fórmula e tabela.
- Demonstração: os modelos são preservados; o lançador cria cópias e perfil isolado e, nas aberturas seguintes, retoma a mesma execução. `--nova` inicia outra e `--outro-projeto` abre o segundo projeto fictício.
- Aceite humano, publicação e instalação em outro computador são verificações distintas e não foram inferidos dos testes automatizados.

## Fechamento técnico original — r2

Entrega IR-01 pronta para avaliação humana em **17/12/2026**. O inventário acima conserva os itens ainda abertos; não declara encerradas todas as expansões e verificações históricas R01–R17.

- Lançador da cópia extraída: `entregas/Implementacao-e-Reparo-IR01/INDE-linux-x86_64-candidato/Abrir-INDE-Implementacao-e-Reparo`.
- ELF: `INDE-linux-x86_64-candidato/bin/inde-especial`, acompanhado dos recursos e das bibliotecas de sistema descritas em `BIBLIOTECAS.json`.
- Arquivo histórico: **INDE-linux-x86_64-IR01-20261217-r2.tar.gz**. A revisão r2 corrigiu o perfil do lançador; a entrega atual é a r3 descrita ao final.
- Manifesto: **8.300 arquivos** conferidos, incluindo conferência por SHA-256 do executável com o binário submetido aos percursos gráficos. A leitura independente do r2 confirmou os conteúdos compactados. Perfis de teste e credenciais não integram o arquivo.
- Abertura pelo lançador extraído, espera da abertura efetiva do projeto, F2 e encerramento limpo foram conferidos em tela virtual. Dicionário e preferências da demonstração ficam no mesmo perfil isolado.

### Resultados registrados

| Verificação | Resultado e evidência |
| --- | --- |
| Compilação Release | Executável e auxiliares atualizados; `compilacao-release.log` e `compilacao-menu.log`. |
| Regressões gerais | 100/102 na rodada ampla. Instalação e incremento semântico passaram em repetições isoladas, sem afrouxar seus critérios: `regressoes-release.log`, `instalacao-isolada.log`, `semantica-isolada.log`. A tentativa ampla registrou saída de diagnóstico sem JSON no teste instalado e timeout semântico; não foi atribuída uma causa de produto sem reprodução isolada. |
| Sanitizadores focais | 4/4 em Debug com ASan/UBSan/LSan: `sanitizadores-isolados.log`. |
| Percursos GTK | **28 verificações**, com teclas reais e observação somente de leitura: `gui-11/result.json`, estados e capturas. Incluem números em sequência rápida, seleção, vínculo explícito, fórmulas, busca, mapa, temas, salvamento, reabertura e projetos separados. |
| Integridade | 4 bancos fictícios com `integrity_check=ok` e sem violações de FK: `integridade-modelos.json`. |
| Instalação e distribuição | Testes de desktop e instalação passaram no gate do empacotamento; `pacote.log`. |
| Pacote r2 | Arquivo e manifesto verificados: `verificacao-pacote-r2.json`; resumo consolidado: `ENTREGA.json`. |

Todos esses caminhos de evidência são relativos a `entregas/Implementacao-e-Reparo-IR01/`. Há avisos de integração GTK/teclas e serviços de desktop no ambiente virtual; eles não foram confundidos com um registro sem avisos ou com prova de todos os IMEs.

### Escala: medição sem declaração de meta universal

O benchmark usou o manuscrito de **1.000 parágrafos**, com nove amostras após aquecimento. Nesta rodada, houve concorrência com montagem e verificações; os valores não são uma medição isolada de tecla até pintura.

| Operação do núcleo | Mediana (ms) | Máximo (ms) |
| --- | ---: | ---: |
| `current_document` | 2.41 | 2.99 |
| `view` | 35.88 | 42.66 |
| `unchanged_sync` | 32.90 | 42.37 |
| `adopt_edit_and_return` | 3125.43 | 6651.57 |

A adoção seguida de retorno envolve duas trocas de snapshot e suas conferências; ainda exibiu pausas relevantes. **R07 permanece com trabalho de desempenho e uso prolongado aberto; a meta geral de 100 ms não foi comprovada.** A cobertura do catálogo lexical revisado (R16), a tradução integral da folha para DOCX/EPUB e as verificações externas de R17 também continuam explicitamente delimitadas.

Não houve commit, push, implantação ou instalação global. O teste humano do escritor continua pendente.

SHA-256 do r2: `e04c218c0d89cb1caae8cfa0d636873e815458828c9e834bf789bc99e9b0cbd3`.

## Correção de escopo — r3 (17/12/2026)

A orientação do autor distingue navegação entre módulos de instrumentos e navegação interna. O F2 conserva as oito áreas e o retorno à origem; o ocultamento automático deixa de alcançar controles locais. Foram restaurados:

- Editor: abas Texto, Semântica, Estrutura e Composição, faixa de instrumentos, Arquivo, Biblioteca e barra local. Os modos explícitos de foco e leitura continuam respeitados. As unificações anteriores de abas permanecem.
- Planejamento: seletor de páginas e histórico interno.
- Mapas: seletor das páginas cartográficas.
- Publicação: seis abas internas, conservando as guardas para alterações pendentes.
- Controles locais de painéis: deixam de ser ocultados pela regra global e seguem a visibilidade própria de cada ambiente.

A compilação Release terminou em `compilacao-instrumentos-r3.log`. O percurso nativo com entrada real passou **33 verificações** em `gui-r3b/result.json`: abas e instrumentos visíveis, seletor global recolhido, navegação interna de Planejamento/Mapas/Publicação, retorno à seleção, vínculo, fórmulas, busca, temas, salvamento, reabertura e isolamento entre projetos. A primeira tentativa `gui-r3.log` consultou o tamanho do notebook antes da alocação inicial; a repetição espera sua alocação antes da asserção, sem alterar o produto por esse motivo.

O lançador da cópia extraída foi repetido com perfil e dados fictícios: abertura do projeto, F2 e encerramento com código zero (`conferencia-lancador-r3.log`). As capturas de editor, personagem, Publicação e Mapas estão em `gui-r3b/`. `git diff --check` passou. As regressões gerais e os sanitizadores acima pertencem à entrega original; não foram apresentados como nova execução nesta correção visual.

A entrega atual para transporte é **INDE-linux-x86_64-IR01-20261217-r3.tar.gz**; a cópia extraída e seu lançador mantêm os caminhos acima. Os **8.300 arquivos** declarados no manifesto foram conferidos e a leitura independente do arquivo compactado confirmou seus hashes. Perfis de teste e credenciais estão excluídos. Recibo: `verificacao-pacote-r3.json`; resumo: `ENTREGA.json`.

SHA-256 do r3: `3ce94e182fb997d8630f1847f3b3ace5880ac8d9995dd217419568125de3687e`.

SHA-256 do executável r3: `609b95365e40cdc3b51a9eff3cbba7464fff885e24978e7f74a00301c432506b`. O binário compilado, o da demonstração e o registrado no pacote coincidem.
