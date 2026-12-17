# EDITOR-05 — performance e continuidade de leitura

Data: 13 de dezembro de 2026, America/Bahia.

## Escopo e proveniência

Trabalho no checkout `obj01-audit`, branch `feature/inde-p5-single-file`,
HEAD `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. O checkout já continha alterações
e arquivos de entregas anteriores. Não houve limpeza, reset, commit ou push.
A base congelada em `fontes/inde-integrado-schema37` é consumida por geradores;
as correções ficam no overlay C++/GTKmm, nos geradores e nos testes.
A cópia oficial irmã ficou no HEAD `d41a5c9b9809ca7d40beb6ff10f22f1a5b451e0b`,
com a alteração de modo preexistente de `Preparar-ponte.sh` preservada. Não se
apresenta esse checkout como limpo. `preservacao.json` registra a conferência.

Nenhum projeto autoral foi aberto. Todos os projetos de medição, falha,
recuperação e demonstração foram produzidos pelo teste. Nenhum projeto autoral foi
migrado e nenhuma definição de schema foi alterada. O arquivo único `.inde`, o Documento canônico e seu
histórico continuam sendo as autoridades existentes.

Evidências: [pasta local](evidencias-editor-performance-05/), com origem dos
arquivos em `base.json`, cópias anteriores em `antes/cpp/`, medições brutas,
logs e resultados. As capturas tardias estão explicitamente separadas no JSON;
não representam falsamente o início da tarefa.

## Problemas encontrados e correções

1. Alternar Leitura limpa ou especialidades podia substituir/reconstruir
   widgets, mudar a altura acima da leitura e revelar um cursor distante.
   Agora a continuidade usa identidade do parágrafo, caractere Unicode e Y
   visual, com até três âncoras vizinhas. Foco e revelação do cursor são ações
   distintas. A recomposição acompanha frames sem bloquear a thread GTK.
2. O retorno da preparação de impressão perdeu 1.492 pixels no primeiro ensaio
   completo de 100 parágrafos. A saída agora guarda uma âncora explícita de
   retorno; a folha oculta conserva sua última posição válida. HTML usa a mesma
   regra. Esse defeito foi reproduzido, corrigido e entrou na regressão.
3. As preferências de leitura ainda representavam o GtkTextView oculto do
   editor anterior. Agora incluem a âncora da folha nativa por documento e na
   barreira de salvamento do arquivo único. Busca e navegação explícita revelam
   seu destino na folha real.
4. Consultas a objetos e unidades de leitura repetiam buscas lineares; os
   cabeçalhos procuravam cada parágrafo de novo. Os índices são invalidados
   em toda substituição de estado. Uma sincronização de Documento exatamente
   idêntico evita trabalho quando a folha já está corretamente montada.
5. Toda projeção de parágrafo recebia invalidação a cada alteração de texto.
   Agora conteúdo, tags e seleção invalidam apenas intervalos afetados,
   preservando os guardas de Unicode, IME e substituição entre parágrafos.
6. O núcleo redecodificava e revalidava representações idênticas. Caches locais
   de bytes exatos reutilizam projeções já validadas, sem dispensar leitura,
   SHA dos snapshots/blobs, vínculo de origem, geração e CAS. Candidatos de
   gravação continuam sendo integralmente validados.
7. O desenho da superfície copiava mapas de estilo de todos os elementos por
   frame. Agora usa propriedades imutáveis compartilhadas, valores padrão
   comuns e ordenação de ponteiros. Espaçamento inalterado não pede novo layout.
8. A busca incremental revelava o resultado roubando foco do campo de pesquisa.
   O teste adicional reproduziu a falha. Também encontrou deslocamento ao
   reapresentar uma seleção já existente na abertura do painel. A seleção
   idêntica não pede nova navegação; a revelação da seleção agora tem uma
   operação própria sem transferência de foco. A animação tardia do painel foi
   removida. Em 1.000 parágrafos, o GTK refinava a geometria do cursor depois
   de pintar uma linha antes fora da tela, deixando até poucos pixels cortados;
   a revelação agora acompanha frames e cancela por nova navegação/seleção.
9. O cálculo de revelação ainda comparava coordenadas da superfície sem sua
   margem com a rolagem do conteúdo. Agora mede diretamente na viewport e
   aplica o delta visual. A verificação da linha encontrada detectou o corte.
10. Selecionar novamente o Documento ativo reconstruía a sessão. Com Documento
    completo idêntico, inclusive timestamps, mantém a sessão e a posição;
    diferenças continuam recarregando. O ensaio adicional de reabertura cobre
    esse caso e registra as coordenadas antes/depois em JSON.
11. Cancelar formulários reconstruía uma folha ainda compatível. A reconciliação
   reaproveita widgets quando possível, com reconstrução de segurança quando
   o estado realmente exige.

## Performance medida

Máquina: Intel Core i5-2300, x86_64, kernel 6.8.0-155, GTKmm 4.10, Release -O3.
Núcleo: um aquecimento e nove amostras, mesmos arquivos sintéticos antes/depois,
sem compilações ou ensaios gráficos concorrentes durante essas medições.
Mediana em milissegundos:

| Operação | 250: antes → depois | 1.000: antes → depois | Redução em 1.000 |
|---|---:|---:|---:|
| Consultar Documento atual, com conferência | 4,84 → 0,32 | 19,53 → 1,55 | 92,1% |
| Obter projeção da folha | 31,76 → 6,95 | 127,32 → 27,59 | 78,3% |
| Sincronizar Documento inalterado | 10,69 → 6,32 | 42,73 → 25,17 | 41,1% |
| Adotar edição e retornar ao estado anterior | 508,38 → 161,25 | 2.126,38 → 688,80 | 67,6% |

Fontes: `core-before-{250,1000}.json`, `core-seeded-{250,1000}.json` e
`comparacao-nucleo.json`. A última operação inclui duas adoções e conferências;
não é o tempo de uma tecla. O custo restante ainda pode ser perceptível em
manuscritos grandes. Não se promete tempo constante.

O componente real de superfície GTK com 1.000 GtkLabels sintéticos passou de
10,63 ms para 2,70 ms por quadro (mediana; redução de 74,6%). Um aquecimento e
nove frames, GdkFrameClock before/after-paint, mesmo Cairo/Xvfb e mesmo driver
compilado contra o código anterior e atual. Geometria livre, fluxo, prévia
independente, cancelamento e espaçamento foram conferidos nos dois executáveis.
Esse microbenchmark não representa mil TextViews nem a latência total do editor.
Fontes: `surface-{before,after}.log`, `comparacao-superficie.json`.

O benchmark geral também exercitou busca ASCII/Unicode e estatísticas em 1 MiB,
revisão linguística aquecida, Comic com 80 painéis × 16 elementos e ordenação
editorial de 10.000 nós. Sucesso em todos os cenários; números em
`general-benchmark.log`. Sem comparação anterior equivalente, não se atribui
um percentual de melhoria a esses módulos.

## Contrato de continuidade e cobertura

O driver usa teclado/mouse X11 reais e observa a interface; não injeta comandos
no modelo, no SQLite ou em callbacks de negócio. A cada transição compara até
três identidades visíveis e aceita até 2 px de diferença na primeira sobrevivente.
Nos ensaios finais a observação também mede o primeiro caractere do parágrafo
em coordenadas reais da janela, incluindo sua rolagem local, e a caixa da linha
encontrada na busca. As referências antigas sem esse campo usavam a caixa do
widget. Não se compara percentual de latência entre instrumentações diferentes.
As operações incluem as dez especialidades nos dois temas, Leitura limpa,
faixa/navegação/Foco, ferramentas, redimensionamento, parágrafo/réguas,
impressão/HTML com retorno, cancelamentos de tabela/fórmula/equação,
rolagem manual, digitação/remoção, vazios com undo e identidade, formatação,
Enter/undo, reordenação, marcações, troca de documento e salvar/encerrar/reabrir.
Também verifica prosa exata, integridade SQLite e chaves estrangeiras.

A observação rápida evita percorrer subárvores ocultas e fora da tela; não
virtualiza nem altera a folha. Lê o buffer autoritativo completo antes do corte
e comprova que houve descarte de observação. Tempos gráficos incluem polling,
despacho e estabilização; ensaios funcionais também podem concorrer com outros
testes. Esses números não são apresentados como latência pura ou percentuais.

Resultados já concluídos na versão final:

- CTest Release: **95/95**, 230,69 segundos (`ctest-r6-95.log`).
- Display `:0` autorizado, perfil isolado e projeto de 100 parágrafos:
  **82 operações, nenhuma falha**, diferença medida de **0 px** nas
  verificações do primeiro caractere (`display0-r6/resultado.json`), incluindo
  busca, foco e reabertura após o resultado distante.
- Design nativo: **20 verificações** (`design-r2/resultado.json`).
- Faixa, temas, formulários e histórico: **61 verificações**
  (`chrome-r2/resultado.json`).
- Seis corrupções após aquecer caches: todas recusadas sem mudar a revisão.
  O teste também integra os 95 da suíte completa.

- Manuscrito de 1.000 parágrafos: **79 operações, nenhuma falha**, diferença
  medida de **0 px** nas verificações (`final-surface-1000/resultado.json`).
  Essa rodada inclui a superfície otimizada e antecede apenas a separação de
  foco/revelação na busca, que recebe ensaio adicional dedicado.
- Folha compartilhada: **95 verificações** (`shared-final/resultado.json`).
- Marcações semânticas: **14 verificações** (`semantic-final/resultado.json`).
- Base congelada: **758 arquivos idênticos** aos bytes do tar.gz original;
  SHA e contagem em `base-congelada.json`.

- Arquivo único em blocos com blobs sintéticos de **1, 4 e 16 MiB**:
  seis salvamentos por cenário, no-op e restauração com conferência do
  histórico passaram (`arquivo-unico-resultados.json`). Houve compilação
  concorrente; os tempos são observações e não um comparativo de ganho.

- Repetição final em 1.000 parágrafos: **22 operações**, incluindo as dez
  especialidades, ferramentas, Leitura limpa, busca/foco e reabertura;
  **nenhuma falha, 0 px** (`navigation-r6-1000/resultado.json`).
- Ensaio focado de busca/reabertura: **4 operações**, nenhuma falha
  (`navigation-reopen-r6/resultado.json`).
- A correção final de persistência adiciona a origem opcional `viewport_top` e
  não conclui a restauração enquanto a âncora ainda não está montada. Campos
  antigos sem a origem mantêm o fallback relativo; nenhum schema foi alterado.

- Pacote deslocado para pasta com espaços: **6 verificações**, incluindo
  8.295 hashes, diagnóstico de recursos, cópia/perfil novos, edição no
  manuscrito de 250 parágrafos, salvamento, readback SQLite/FKs e dois
  encerramentos normais sem críticos GTK (`pacote-r2/resultado.json`).
- Pasta pronta: `build-nativo/distribuicao/INDE-EDITOR-PERFORMANCE-20261213`.
- Arquivo: `build-nativo/distribuicao/INDE-linux-x86_64-editor-performance-20261213.tar.gz`.
- SHA-256 do tar.gz: `d6058bb1ecc15fe20feba9f92666ceb8dd72fbb3d513155d94665b41adfa51b3`.
- ELF no pacote e no build testado: `5f621a7e7f312ad129a5bbfd467c3acbd924fc290a91ebc0c0b270d12ecc66a6`.
- Conferência de serviços repetida após o nome final da pasta: sucesso
  (`servicos-final.log`). O modelo fictício do pacote permaneceu intacto.


## Falhas de ensaio preservadas

Os diretórios de tentativas anteriores foram mantidos, inclusive os que falharam.
As referências antigas demonstram saltos reais. A primeira otimização de
sincronização pulou indevidamente a montagem inicial e foi corrigida exigindo
widgets já montados. O ensaio de saída primeiro procurava um botão inexistente;
foi ajustado para usar Voltar à escrita antes de revelar o salto real.
O teste de design precisava rolar o menu de contexto que cresceu no EDITOR-04;
foi corrigido usando a roda real. A primeira verificação da visibilidade do resultado exigia o centro do
parágrafo clicável, inadequado quando apenas sua primeira linha está na tela.
A observação passou a registrar a caixa do cursor em coordenadas da janela,
e o teste confere a linha efetiva do resultado dentro da viewport.
O primeiro ensaio extra de busca usou texto acentuado que o xdotool não
entregou corretamente; o caso foi repetido com uma consulta ASCII equivalente,
que reproduziu o defeito real de foco. O teste de chrome exige um gerenciador de
janelas externo; uma tentativa sem ele falhou na ativação X11. O primeiro ensaio do pacote usou Home numa linha quebrada: o texto foi
corretamente inserido no começo dessa linha visual, não no começo do Documento.
O roteiro automático foi corrigido para Ctrl+Home e passou a conferir o offset
zero antes de digitar. Nenhuma dessas tentativas é contada como aprovação.

## Limites reais

- Não existe teste exaustivo de todas as combinações possíveis. A matriz acima
  é verificável; IME real, acessibilidade, impressão em dispositivo físico, outros desktops/drivers e instalação
  em outra máquina ainda precisam de ensaios humanos próprios.
- A folha continua montando widgets dos parágrafos; não houve virtualização
  completa nem troca de toolkit. Documentos muito maiores ainda podem ter
  abertura, checkpoint e recomposição custosos. Em uma rodada instrumentada com
  1.000 parágrafos, a fase de restauração GTK ainda registrou mediana de cerca
  de 6,53 s e máximos de 7,15 s; esses custos de operações estruturais exigem
  trabalho posterior. Não se declara que todas as ações ficaram instantâneas.
  A medição `change_to_frame_tick` do TextView legado oculto não é usada para
  avaliar latência: seu frame pode só ocorrer muito depois da edição.
- Navegação, busca, digitação que acompanha o cursor e rolagem manual mudam a
  leitura intencionalmente. Remoção/ocultação da âncora usa vizinho sobrevivente;
  limites físicos da rolagem podem impedir preservar sua coordenada exata.
- A CI foi atualizada; não foi enviada ao GitHub nem executada remotamente.
  Sanitizers desta rodada e aceite humano do novo candidato não foram realizados.
- O pacote nativo depende das bibliotecas do sistema registradas no seu
  BIBLIOTECAS.json. Não é release pública nem pacote universal.

## Entrega e reprodutibilidade

Veja [roteiro de uso](../roteiros/EDITOR-PERFORMANCE-05.md) e
[contratos técnicos](../arquitetura/EDITOR-PERFORMANCE-05.md).
O `manifesto.json` desta pasta relaciona fontes, evidências e o artefato.
Para conferir sem abrir o editor:

```sh
python3 tests/project_file/verify_editor_performance_evidence.py \
  --pacote build-nativo/distribuicao/INDE-EDITOR-PERFORMANCE-20261213 \
  --arquivo build-nativo/distribuicao/INDE-linux-x86_64-editor-performance-20261213.tar.gz
```
