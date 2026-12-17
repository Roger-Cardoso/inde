# Implementação e Reparo

Pacote de desenvolvimento consolidado em 16/12/2026, horário da Bahia.

**Estado: entrega nativa IR-01 preparada e verificada, pronta para avaliação humana em 17/12/2026.** O resultado por item e as limitações estão em [Validação IR-01](../validacao/IMPLEMENTACAO-E-REPARO-IR01.md). A implementação foi autorizada explicitamente; aceite humano e publicação permanecem etapas distintas.

Este pacote reúne a navegação aprovada conceitualmente, páginas focadas, memória por ambiente, retorno ao contexto de origem e as anotações de reparos recuperadas do chat **“Auditar e corrigir fundação OBJ-01”**, ID `01a1f96e-8e24-7293-a120-d7bb89f4689c`. A recuperação consultou as mensagens das partes de 20/11 e 26/11 em diante e os relatórios locais. Não foram repetidas as reproduções dos defeitos na recuperação.

## 1. Resultado esperado

O autor consegue trabalhar numa página focada, chamar o navegador com **F2**, visitar outro ambiente e continuar de onde parou. Cada ambiente conserva seu próprio estado. Consultas mantêm também um retorno à origem, seja ela um texto, personagem, mapa, estrutura, linha do tempo ou outro conteúdo.

O pacote é único; a execução será dividida internamente por dependência técnica e validação. A divisão não transforma esta preparação documental em implementação nem promove hipóteses históricas a defeitos confirmados.

## 2. Navegação: ordem definida pelo usuário

| Número | Área | Destinos definidos |
| --- | --- | --- |
| 1 | Obras | Consultar e administrar obras e universos/conjuntos |
| 2 | Planejar | 2.1 Plano narrativo; 2.2 Personagens e mundo; 2.3 Relações; 2.4 Tempo; 2.5 Mapas; 2.6 Dinâmica de atributos |
| 3 | Criar | 3.1 Biblioteca; 3.2 Escrita; 3.3 Comic |
| 4 | Revisar | Textos, comentários, pendências e alterações |
| 5 | Manuscrito | Organização editorial da obra |
| 6 | Publicar | 6.1 Site; 6.2 Edição e fontes; 6.3 Catálogo do site; 6.4 Comentários; 6.5 Serviços; 6.6 GitHub |
| 7 | Projeto | Abrir, salvar, recuperar e administrar o arquivo do projeto |
| 8 | INDE | Dicionários, aparência, teclado, configurações, preferências, ajuda e informações do programa |

- F2 chama o menu em qualquer ambiente. A mesma tecla pode fechá-lo quando já aberto, sem executar uma escolha.
- As posições e sequências são estáveis; frequência de uso não reordena as opções.
- Números, teclado de navegação e mouse devem alcançar os mesmos destinos. Esc recua um nível; na raiz fecha e devolve o foco.
- O menu informa localização e projeto enquanto aberto.
- A opção contextual **0 — Retomar…** fica separada das oito áreas e identifica a origem real, como “Retomar a escrita” ou “Retomar o mapa”.
- Abrir o menu é uma ação de interface: não executa publicação, edição de dados, recuperação ou outro comando autoral.
- Os destinos de Projeto e INDE reutilizam os serviços e confirmações existentes; nomes de destinos não autorizam suas operações automaticamente.
- A primeira abertura de um projeto recém-criado leva a Obras. No primeiro fluxo de criação de universo/conjunto e obra, mostrar uma orientação como **“Pressione F2 para navegar pelo INDE”**, evitando sua repetição permanente.

Na prévia, as áreas principais e as subdivisões indicadas pelo usuário são a referência. As subdivisões adicionais demonstradas em Projeto e INDE ainda precisam ser reconciliadas com os comandos reais, sem criar duplicatas.

## 3. Páginas focadas

- Retirar a navegação permanente **entre módulos** e concentrar esses destinos no navegador F2. Preservar abas, instrumentos e navegação interna diretamente nas páginas.
- Manter o conteúdo específico da página e a headerbar da janela, incluindo os controles de janela.
- Distinguir conteúdo de navegação: um catálogo de personagens é o conteúdo daquela página; o seletor global de ambientes é navegação.
- Preservar os instrumentos necessários à tarefa, visíveis diretamente na página, com acesso por teclado e ações locais. A retirada da navegação global não inclui abas ou barras internas.
- Preservar links autorais e vínculos no texto: são parte do conteúdo e continuam podendo abrir seus relacionados.
- Manter as abas visíveis Texto, Semântica, Estrutura e Composição da consolidação EDITOR-06, trabalhando sobre a mesma folha.
- Declarar a mudança de comportamento em relação ao antigo Foco específico de Escrita: a direção agora abrange as páginas do programa.

## 4. Memória e retorno

### Último estado por ambiente

Reutilizar e completar o mecanismo atual de captura/restauração. Ele já registra contextos de Escrita, Planejamento, Manuscrito, Revisão e Comic; o contexto principal atual não cobre integralmente os filtros internos de Mapas e gráficos.

- RAM para alternância imediata e registro persistente em disco para retomada após encerrar o programa.
- Separação por usuário/perfil, identidade do projeto e ambiente; acrescentar identidade do documento/elemento quando necessário.
- Guardar a saída e registrar alterações relevantes de forma agrupada, evitando gravação pesada por tecla ou movimento.
- Confirmar em disco com substituição consistente e versão do formato, aproveitando as proteções de preferências existentes.
- A memória da interface não substitui o salvamento, a recuperação ou a autoridade dos dados autorais.
- Não marcar o conteúdo do projeto como editado apenas por navegar ou rolar uma página.
- Não depender apenas de cache descartável para a retomada depois de fechar.

| Ambiente/conteúdo | Estado a conservar conforme aplicável |
| --- | --- |
| Escrita | Documento, parágrafo/trecho por identidade, cursor, seleção, referência de rolagem, lente e instrumentos ativos |
| Biblioteca | Pesquisa, filtros, agrupamento, item selecionado e posição da lista |
| Plano narrativo/Manuscrito | Estrutura ativa, unidade selecionada, expansões, filtros e posição |
| Personagens e mundo/Relações | Elemento ou relação, seção da ficha, pesquisa, filtros, seleção e posição |
| Tempo/Cronologia | Linha/sistema, recorte, filtros, seleção e enquadramento da vista |
| Mapas | Mapa/camada, elemento, zoom e enquadramento |
| Comic | Comic/página/quadro/elemento, seleção, zoom, rolagem e contexto do inspetor |
| Revisar | Documento, fila/filtro, comparação e posição pertinente |
| Obras/Publicar/Projeto/INDE | Página ou registro aberto e estado pertinente, sem retomar uma operação destrutiva ou remota automaticamente |

“Exatamente como deixou” significa continuidade da tarefa. Mudanças de janela, fonte e conteúdo podem exigir adaptar coordenadas. Usar identidades e referências de conteúdo, com vizinho sobrevivente quando o alvo desaparecer; explicar a adaptação sem restaurar dados autorais antigos.

### Origem de consultas

- Conservar a origem separadamente do último estado de cada ambiente.
- Distinguir voltar uma etapa de retomar a origem de uma consulta; páginas intermediárias não sobrescrevem essa origem acidentalmente.
- O ponto de saída não fica restrito à Escrita. A opção Retomar deve identificar o conteúdo de origem.
- Preservar alterações feitas durante a consulta. Retomar uma vista não desfaz essas alterações.
- Rascunhos e formulários exigem guarda de saída própria: não perder campos nem confirmar ações ao navegar. Declarar quais rascunhos sobrevivem ao encerramento.
- Não aplicar resposta assíncrona ao projeto, documento ou sessão que deixou de ser o alvo atual.

## 5. Reparos e pendências recuperados

“Sem encerramento encontrado” abaixo descreve o histórico consultado, não uma nova reprodução na versão atual. Primeiro confirmar o estado e reaproveitar correções existentes.

| ID | Assunto | Natureza e resultado a perseguir |
| --- | --- | --- |
| R01 | Parágrafos longos recortados | Defeito visual observado no reboot de A cartomante; conferir altura/quebra durante digitação, Enter, salvamento, Biblioteca, reabertura e Leitura limpa, sem depender de alternar a vista como contorno |
| R02 | Atualização visual tardia | Atraso observado entre capturas; medir entrada, processamento e pintura antes de atribuir causa ou duração exata; preservar a ordem das entradas |
| R03 | Recorte com filha e pai fora da borda | Reprodução mínima falhou com “Seção superior ausente”; transportar pertencimento/contexto segundo regra explícita e conservar a origem |
| R04 | Saída independente de composição integral | Reprodução com pai/filha falhou porque novas identidades não atualizaram a referência do pai; remapear as relações internas conjuntamente |
| R05 | Alcance visual de passagem interna | Investigar a divergência aparente entre intervalo parcial do parágrafo e cabeçalho/linha que sugerem bloco inteiro; apresentar início, fim e contexto corretos |
| R06 | Suspeita de duplicação intermitente | Causa não comprovada; distinguir criação repetida, feedback de destino, seções coincidentes e duplicação real; não apagar ou fundir identidades por semelhança |
| R07 | Fluidez e escala | Completar E1a/E6: edição, remoção de vazios, reordenação, adoção/checkpoint, recomposição e retomada; medir percentis/pausas e não declarar meta geral de 100 ms comprovada |
| R08 | Seleção, navegação, clipboard, foco e histórico misto | Reconciliar E3 com os avanços posteriores e fechar os percursos remanescentes; desfazer conforme ações reais do usuário, sem reverter fontes erradas |
| R09 | Busca e análises em conteúdo composto | Declarar escopos de corpo, células, legendas e frases de fórmulas; alvos tipados e navegação ao proprietário, sem offsets fictícios ou substituição indevida de resultado calculado |
| R10 | Fórmulas ligadas a entidades | Integração planejada de variável de papel, identidade, nome/pseudônimo e troca controlada de alvo; distinta dos vínculos semânticos e das previsões com nomes já implementados |
| R11 | Condições visuais Todas/Alguma | Ampliação pendente dos cartões; reconciliar com a representação existente e conservar fontes avançadas sem tradução incompleta silenciosa |
| R12 | Quotas, retenção e crescimento | Tornar limites compreensíveis e tratar conteúdo retirado/consumido, histórico e granularidade sem destruir dependências ou recuperação; não introduzir coleta destrutiva automática |
| R13 | Tradução de saídas | Conferir perdas da folha para papel/HTML e lacunas DOCX/EPUB; respeitar a decisão de não tornar o trabalho inteiro WYSIWYG; impressão/exportação têm preparação própria |
| R14 | Seções com objetos anexados | Base SN-08 existe com recusas deliberadas; integração futura da movimentação conjunta precisa conservar objetos e hierarquia. Preservar a decisão de manter a reordenação de seções sem UI/atalhos até autorização específica para expô-la |
| R15 | Legibilidade e densidade de informação | Reconciliar espaço útil, painéis e priorização do tooltip com o desenho focado e as correções EDITOR-06; não tratar todo relato visual histórico como falha ainda presente |
| R16 | Consulta lexical | Cobertura e relevância insuficientes observadas no conto; distinguir qualidade do catálogo de defeito do motor. A melhoria das previsões não encerra automaticamente esta questão |
| R17 | Validação de uso prolongado e plataformas | Fechar a matriz aplicável de teclado/foco/acessibilidade/IME, perfis maiores e sessões prolongadas; instalação limpa, impressora e outros desktops são verificações separadas, sem alegação de passe não realizado |

Os itens de integração, qualidade e ampliação continuam identificados como tais. Um defeito com reprodução e uma capacidade ainda ausente não recebem o mesmo diagnóstico.

## 6. Reconciliação do que já avançou

Antes de corrigir, conferir os avanços posteriores: arquivo único e recovery, inserção após ordens divergentes, arrasto lateral, alinhamento, instrumentos nativos, cabeçalhos narrativos, nomes nas marcações, tooltips e desempenho.

Neste chat já foram trabalhados previsões offline, vocabulário personalizado e de projeto, vínculos navegáveis, reconhecimento dos comandos in-line, consolidação das abas, menu Arquivo e problemas de espaço/captura de entrada. Preservar seus testes e contratos, sem reconstruir essas capacidades como se estivessem ausentes.

Os erros de itálico, alcance excessivo das marcações e uma criação repetida na preparação dos experimentos não são defeitos comprovados do INDE. O fluxo de mapeamento e saídas do reboot ficou incompleto após a interrupção; é trabalho experimental pendente, separado dos reparos do aplicativo.

## 7. Ordem técnica de execução proposta

1. Confirmar checkout, branch, alterações preexistentes e executável; fixar regressões dos defeitos atuais usando fixtures e cópias verificadas. Reconciliar R01–R17 com o código atual.
2. Corrigir os bloqueios de exibição e transporte de conteúdo enriquecido que impedem conferir a retomada com confiança; investigar atrasos com medidas próprias.
3. Completar os contratos de estado por ambiente e de retorno à origem, incluindo persistência em disco e isolamento entre projetos.
4. Integrar o navegador F2 com a ordem definida, seus destinos reais e as guardas de entrada/saída.
5. Aplicar páginas focadas e o aviso inicial de Obras, preservando instrumentos, ações locais, acessibilidade e modos de saída.
6. Tratar os demais reparos e integrações do inventário por dependência, sem repetir trabalho já concluído; conservar explícitas as limitações deliberadas e as verificações ainda não executáveis no ambiente.
7. Validar os percursos completos, preparar demonstração nativa utilizável com dados sintéticos e entregar executável/caminho de abertura, resultados e pendências reais.

Esta ordem organiza dependências do pacote; não apaga a série histórica E0–E7 nem renumera as fases maiores OBJ-01. Recursos universais com Comic, grade arbitrária, TeX/planilha completos e outras expansões gerais do roteiro histórico não se tornam requisitos implícitos apenas por terem sido citados nas conversas.

## 8. Critérios de conclusão e validação

- Fluxo real de teclado: Escrita → F2 → 2 → 2 → personagem → F2 → 0, retomando documento, trecho e posição. Repetir com origem em Mapa, Planejamento, Tempo, Manuscrito e demais ambientes pertinentes.
- Entrar normalmente em cada ambiente retoma seu último estado; consultar um relacionado conserva a origem correspondente.
- Encerrar e reabrir restaura os estados persistentes no projeto correto. Alternar dois projetos com nomes iguais não mistura localizações, seleções nem contexto.
- Navegação não perde edições, rascunhos ou seleção; falha/cancelamento tem saída; operações protegidas mantêm suas guardas.
- Destinos removidos, alterações de conteúdo, mudança de tamanho da janela e preferências antigas têm fallback declarado e testado.
- Conteúdo integral e identidades permanecem corretos após reparos de layout e composição, incluindo salvar/reabrir e desfazer/refazer pertinentes.
- Acesso às ferramentas preservado sem navegação permanente; temas claro/escuro e entradas por teclado/mouse conferidos.
- Testes proporcionais: regressão que demonstra a correção, persistência, entrada real e percursos combinados; ampliar somente quando falhas ou mudanças justificarem.
- Medições distinguem tempo da aplicação, observador e automação. Usar evidência visual para altura, posição e legibilidade; integridade SQLite sozinha não comprova a apresentação.
- Entrega local verificável e demonstração nativa separadas de aceite humano, commit, push, publicação e instalador. Este pacote não autoriza implicitamente essas operações externas.

## 9. Fontes de retomada

- [Plano de maturidade e série E](PLANO-MATURIDADE-EDITOR-OBJ-01.md).
- [Reconciliação das fases OBJ-01](RECONCILIACAO-OBJ-01.md).
- [Consolidação recente da interface](EDITOR-CONSOLIDACAO-06.md).
- [Base interna SN-08](SECOES-NARRATIVAS-SN-08-POSICOES.md).
- [Limites de desempenho EDITOR-05](../validacao/VALIDACAO-EDITOR-PERFORMANCE-05.md).
- [Composição, apresentação e saídas EDITOR-03](../validacao/VALIDACAO-EDITOR-COMPOSICAO-03.md).
- [Marcações EDITOR-04](../validacao/VALIDACAO-EDITOR-MARCACOES-04.md).
- [Reboot: observações do uso real](../../../Experimentos-de-uso/Reboot-A-Cartomante-20261213/RELATORIO.md).
- [Diagnóstico restrito das composições](../../../Projetos-de-teste/A-Cartomante-20261213/revisao-02/relatorios/DIAGNOSTICO-PROGRAMA.md).

Base atual a consultar: `cpp/overlay/src/ui/main_window_context.cpp`, `cpp/overlay/src/ui/main_window.cpp`, o gerador proprietário das fontes/overlays, `cpp/comic_workspace_state.cpp` e os contratos `capture_view`/`restore_view` dos ambientes. A captura principal atual não cobre todos os ambientes e não deve ser apresentada como implementação completa desta proposta.

Prévia visual aprovada para discussão: `inde-navegacao-focada.html` no diretório de visualizações deste chat (`01a27e4e-9e95-75e3-8013-c95d9590ae58`). É simulação visual; suas opções e retornos não são backend nativo já implementado.

## Ajuste de interação e estrutura — r4

O clique da roda é um atalho fixo adicional para o mesmo navegador do F2. A rolagem permanece independente. O escopo de páginas focadas preserva ferramentas e navegação interna. A revisão de barras, painéis e formulários está registrada em [Estrutura das páginas e mouse](../validacao/ESTRUTURA-PAGINAS-E-MOUSE-R4.md).
