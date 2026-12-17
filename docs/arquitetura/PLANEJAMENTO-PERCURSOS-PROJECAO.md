# Ordem de leitura, percursos e ambiente de projeção narrativa

## Relação entre filhos e percurso

Um trecho do Planejamento visual pode apontar para uma composição interior. Cada participação direta dessa composição fornece exatamente um marco do percurso do pai. A identidade é o ID da participação, e os marcos seguem a ordem local de leitura. Inicialmente, são distribuídos entre os extremos para dois ou mais filhos, no centro para filho único; não há marcos quando não há filhos. O arrasto permite ajustar esses espaçamentos. Netos pertencem aos percursos de seus próprios pais e não aumentam o número de marcos do avô.

O usuário pode abrir **Ordem dos filhos…** ao selecionar um pai, ou pelo menu de contexto. **Ordem de leitura…** organiza a composição atualmente aberta. O editor permite escolher o trecho e sua posição, aplicar à prévia, cancelar ou salvar a ordem. A operação usa a ordenação transacional já existente de `contextual_participations.position`, com conferência de revisão e reversão pelo histórico do Projeto. Não declara sucessão temporal, não acrescenta dependências e não rearranja os blocos no canvas.

A ordem pertence à participação na composição; não é uma classificação global do acontecimento compartilhado. Quando vários pais usam a mesma composição interior, seus percursos mostram a mesma ordem daquele interior. Todas as participações diretas entram na representação, inclusive as pertencentes a opções; o percurso não decide qual opção narrativa está ativa.

As cinco alturas antigas permanecem apenas como referência de compatibilidade para desenhar trechos que ainda não têm coordenadas individuais. Não há controles de perfil, posição ou tamanho no overlay. Cada marco pode ser arrastado diretamente na face do pai selecionado, sem abrir seu interior: no reto, apenas horizontalmente; no quebrado e no curvo, horizontal e verticalmente. O quebrado liga os marcos por segmentos com vértices angulosos; o curvo usa transições suaves.

As posições são relativas à face, persistidas por elemento visual pai e ID da participação filha em `contextual_visual_points`. A tabela de extensão é instalada ao salvar coordenadas, sem alterar o schema autoral 37. A consulta de um Projeto antigo não a instala. A primeira edição já entra na captura de operações do Projeto e pode ser desfeita. A revisão do pai inclui as coordenadas; o gesto também confere a revisão do interior capturada no início. Limites: até 2.000 posições por pai, 20.000 por composição, com participação no orçamento agregado existente.

O arrasto ajusta o espaçamento sem atravessar os vizinhos da ordem de leitura. Ao reordenar os filhos explicitamente, as posições horizontais são distribuídas na nova ordem usando os espaçamentos salvos; a altura continua ligada à identidade do filho. Trocar para reto esconde os desvios verticais, sem apagá-los; voltar ao quebrado/curvo os recupera. Mover ou redimensionar o pai pelo canvas conserva as posições relativas. Escape cancela a prévia, e desfazer/refazer usa o histórico da disposição. Remover um filho ou pai retira suas posições pelas referências do banco; as posições acompanham a reversão da remoção.

O canvas identifica os marcos pela ordem e exibe a lista de filhos no tooltip. O carregamento é de um nível; interiores reutilizados são lidos uma vez por atualização para alimentar seus pais. Falha ao carregar um interior aparece como indisponibilidade, não como composição vazia.

## Ambiente da Projeção narrativa

**Planejar → Plano narrativo → Projeção narrativa**, ao lado de **Planejamento visual**, abre uma página própria na pilha do Plano narrativo. O atalho antigo do menu de contexto agora encaminha à mesma página e à mesma composição. O gráfico usa a área central expansível e o inspetor lateral tem espaço reservado e rolagem. Não é mais um editor dentro de um pequeno overlay.

A composição de origem pode ser escolhida na página. A projeção continua em `data/cronoline/<plan-id>.sopa`, fora do Documento e das declarações canônicas de planejamento. Os marcos podem ser livres ou ligados explicitamente a participações da composição; o cadastro de trechos não é obrigatório para desenhar um marco. **Ir ao trecho vinculado** confere que o vínculo ainda existe e retorna à composição/participação correspondente. Um vínculo ausente é mostrado para revisão e não é apagado silenciosamente.

**Traçado dos trechos** cria, somente em uma projeção sem faixas e mediante clique explícito, um marco por participação da composição na ordem atual. Depois disso a projeção é um desenho autoral independente; reordenar a composição não reposiciona um desenho já editado. Essa ação não substitui faixas existentes.

## Comparação com o HTML V24

Referência local: `Cronoline/WEB/Gráfico-Projeção-Narrativa-V24.html`, SHA-256 `00bd6414be106795660e434fc5ad1e5a5ad50ba03948273ae475d8a755d7d6dc`. O arquivo de referência foi preservado.

| Operação no HTML | Equivalência e refinamento nativos |
| --- | --- |
| Faixas com nome e cor | Seleção e edição no inspetor; adicionar e retirar com desfazer/refazer |
| Linhas retas, ECG e onduladas | Traçados reto, quebrado e curvo; nova linha nasce com dois extremos utilizáveis |
| Inserção de pontos entre extremos | Ferramenta para clicar no corpo do traçado, além da edição por formulário |
| Mover ponto e linha | Arrasto de marco e do traçado inteiro; coordenadas também editáveis por teclado |
| Alças Bézier | Exibição e arrasto das alças selecionadas, além dos campos de entrada/saída |
| Dividir e unir linhas | Divisão no marco interno; união por extremos com deduplicação do marco comum e preservação do rótulo seguinte; vínculos incompatíveis são recusados |
| Separadores | Inserir por clique, selecionar, mover, nomear, colorir e retirar |
| Câmera e zoom | Rolagem do gráfico, ampliar, reduzir e panorama; campos de câmera importados são preservados no arquivo, sem substituir a navegação nativa |
| Formato `.sopa` | Importação/exportação interoperável, incluindo Unicode, metadados adicionais e alças |
| Exportação SVG/PNG | Renderização nativa da projeção completa; limite explícito para PNG grande |
| Exclusões imediatas | Desfazer/refazer local do desenho, além de salvar ou descartar o rascunho |

A comparação inclui execução dos métodos de modelo do HTML em JavaScript com prompts/downloads/DOM substituídos por stubs de teste. Não foi uma avaliação visual do HTML em navegador. O arquivo exportado pelo código original foi lido, reexportado pelo motor nativo e decodificado para comparação estrutural completa.

## Salvamento e proteção do trabalho

Depois de salvar, a referência observada do arquivo é atualizada; o segundo salvamento usa a nova versão. A proteção contra gravação concorrente permanece ativa. Desfazer/refazer pertence à sessão do editor; **Descartar alterações** restaura a última projeção salva.

Alterações pendentes impedem trocar a composição, a Obra ou fechar/trocar o Projeto. Navegar para outro ambiente mantém o rascunho vivo; o fechamento aponta de volta para a projeção pendente. Seletores de arquivo em andamento também bloqueiam a troca de contexto. Para confirmar um `.inde` único, salve primeiro a projeção e depois o Projeto.

A ordem de leitura e o arquivo `.sopa` são preservados no transporte e reabertura do arquivo único. Não houve migração de schema ou conversão dos projetos autorais do usuário. Os testes e a demo usam somente um Projeto fictício.
