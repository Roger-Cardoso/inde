# EDITOR-03 — entrega e validação de 12 de dezembro de 2026

Implementação nativa C++20/GTK4/gtkmm na branch
`feature/inde-p5-single-file`, sobre HEAD
`e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`, com alterações locais ainda não
publicadas. Este corte descarta as abas de conteúdo estilo Google Docs e
conserva suas réguas/guias, junto das demais capacidades acordadas. A folha
continua compartilhada entre especialidades, com seções e reordenação.

## Entrega utilizável

- Pasta: `build-nativo/distribuicao/INDE-EDITOR-COMPOSICAO-20261212`.
- Executável de abertura: `Abrir-INDE-Editor`; `Abrir-INDE-Seções` permanece
  como alias compatível. São entradas para o binário ELF compilado.
- Arquivo: `build-nativo/distribuicao/INDE-linux-x86_64-editor-composicao-20261212-r2.tar.gz`.
- SHA-256 do arquivo: `1230ac5e95ad6bcf50e62f219542474d1a36a14b1e9e2a96a72240148b6ac628`.
- Manifesto instalado: 8.295 arquivos conferidos individualmente.
- A abertura cria uma cópia nova da demonstração e um perfil isolado em
  `testes/`. Os documentos, personagens, gráfico e recursos são fictícios.
- A demonstração inclui duas organizações, texto, contextos narrativos
  aninhados, tabela, imagem, equação, estilo e perfis de saída.

O roteiro está em [EDITOR-COMPOSICAO-03](../roteiros/EDITOR-COMPOSICAO-03.md).
A arquitetura e os limites de tradução estão em
[EDITOR-COMPOSICAO-03](../arquitetura/EDITOR-COMPOSICAO-03.md).

## Capacidades implementadas

| Área | Comportamento entregue |
| --- | --- |
| Manuscrito | Árvore editorial real, seleção independente da principal, documentos sem posição explicitados, várias organizações sobre os mesmos documentos |
| Organização | Criar, duplicar, definir principal, criar unidades, colocar/retirar documentos, ordenar colocações, desfazer/refazer; duplicar não copia a prosa |
| Parágrafos | Espaço antes/depois, entrelinha, recuos, primeira linha, alinhamento, tabulação e herança de tipografia ao criar parágrafo com Enter |
| Estilos | Criar/aplicar/atualizar/desvincular/excluir, com propriedades locais e validação de herança |
| Posição | Fluxo, ponto na sequência e posição livre; medidas, camadas, rotação, espelhamento, bloqueio, proporção, grupos, alinhamento e distribuição |
| Relação com texto | Reserva acima/abaixo, envolvimento retangular por blocos, frente e fundo |
| Arraste | Ctrl+arrastar move; Ctrl+Shift+arrastar redimensiona; encaixe e Escape para cancelar sem escrita |
| Apresentação | Preenchimento, borda, raio, sombra, brilho, opacidade, recorte e reflexo de figura sem substituir o recurso original |
| Réguas/guias | Exibir, criar, editar, remover e configurar passo/encaixe; medidas da folha autoral em pixels |
| Papel | Perfil próprio, margens, cabeçalho, rodapé, numeração, paginação, prévia e PDF pelas mesmas páginas Cairo/Pango |
| HTML | Perfil próprio de leitura; exportação conserva grade/objetos traduzíveis; prévia nativa e abertura do HTML local no navegador |
| Interface | Biblioteca antes de Arquivo; ferramentas integradas ao editor existente; temas claro e escuro sem reconstruir a escrita |

## Evidência técnica

Todos os testes de edição e arquivo usaram projetos sintéticos e perfis
isolados. Os testes gráficos usaram Xvfb, com entrada real por teclado/mouse.

| Verificação | Resultado | Evidência |
| --- | --- | --- |
| Build Release completo | Aprovado | `build-release.log` |
| CTest Release | 91/91; 378,05 s | `ctest-release.log` |
| Modelo/editorial novo, incluído no CTest | 43 verificações | `inde_editor_design_tests` |
| Saída nova, incluída no CTest | 12 verificações | `inde_editor_output_tests` |
| Interface nova, versão final | 20 verificações | `design-resultado.json`, `gtk-design.log` |
| Folha compartilhada/especialidades | 95 verificações | `shared-resultado.json` |
| Interface, temas e formulários anteriores | 61 verificações | `chrome-resultado.json` |
| Regressão nativa anterior | 4 testes; 45,611 s | `native-tests.log` |
| Pacote relocável, caminho com espaços | 6 verificações, incluindo 8.295 hashes, abertura, edição, salvamento, reabertura e encerramento | `package-resultado.json`, `package-test.log` |

Os 43 e 12 itens são verificações internas dos dois testes incluídos nos 91,
não casos adicionais a somar a esse total. Os ensaios de interface também
possuem sobreposição intencional de comportamento.

Após a suíte completa, a única alteração de produto foi substituir a busca
quadrática de widgets por consulta ao índice de unidades já mantido pelo
editor. O build final, as 20 verificações gráficas e o pacote relocável foram
conferidos depois dessa alteração. Não se declara uma medição numérica de
ganho de velocidade nem um novo passe completo de sanitizadores.

Os testes exercitam CAS contra revisão antiga, histórico de colocações,
herança/ciclos de estilos, undo/redo, remoção/restauração de unidades,
compatibilidade dos estados anteriores, gravação/reabertura da composição 7,
identidades dos parágrafos, FKs e integridade SQLite. A saída é obtida sem
salvar o manuscrito e sem executar alterações de fórmulas. Um membro de linha
lado a lado é impedido de assumir posição flutuante até voltar à coluna única.

O PDF sintético conferido tem cinco páginas A4; tabelas, conteúdo textual e
recursos passam pelo motor real de saída. Há amostras e capturas em
`evidencias-editor-composicao-03/`. Não representam aceite humano do produto.

## Falhas encontradas e corrigidas durante a validação

1. Ao reaplicar apresentação/guias, a destruição de uma projeção consultava
   `get_buffer()` num TextView já destruído. A remoção da tag de entrelinha
   agora usa a tabela do buffer de origem e desconecta os sinais.
2. Após reconstrução dos widgets, Escape podia não chegar ao corpo durante
   um segundo arraste. O início do gesto aceito captura o foco; o teste
   verifica que cancelar não altera o estado gravado.
3. A prévia do arraste podia deslocar o próprio referencial. Os deltas usam
   coordenadas da superfície da janela, com teste de movimento e encaixe.
4. O histórico de aparência de parágrafos precisava usar o comando de design
   da composição. Desfazer/refazer agora percorre essa autoridade e foi
   exercitado pela interface.
5. A seleção editorial precisava preservar metadados canônicos para conferir
   snapshots compostos. A projeção temporária de produção restaura esses
   metadados antes da validação, sem reescrever o Documento.

O teste de digitação imediata usa uma sequência ASCII para não depender do
remapeamento Unicode de `xdotool` em X11 com atraso zero. Os testes existentes
de texto Unicode continuam passando; essa limitação do injetor não foi
apresentada como defeito resolvido no editor.

## Compatibilidade, preservação e limites

- O checkout oficial `../inde` continua em
  `d41a5c9b9809ca7d40beb6ff10f22f1a5b451e0b`. Sua única diferença observada
  permanece a alteração preexistente de modo de `Preparar-ponte.sh`.
- O checkout de trabalho já tinha muitas alterações e arquivos não rastreados;
  `base.json` e `git-inicial.txt` registram o ponto de partida. Os hashes do
  manifesto identificam este corte sem atribuir toda a árvore suja a ele.
- Nenhum projeto autoral foi aberto para migração. Nenhum push, publicação,
  mudança de main ou instalação global foi feito. Pacotes anteriores foram
  preservados. O arquivo único `.inde` continua sendo a entrega normal.
- A extensão de composição 7 só é adotada por uma edição explícita das novas
  propriedades. Estados anteriores são legíveis; executáveis antigos não
  devem editar um projeto que já adotou o novo estado.
- A escrita de organizações cria tabelas de extensão com transação/histórico;
  não altera globalmente o número do schema. Consultar não promove o formato.
- O envolvimento é retangular por blocos inteiros, sem contorno por linha ou
  forma arbitrária. Não se declara equivalência integral com o Word.
- O primeiro perfil de papel é linear: empilha linhas lado a lado e adapta
  posições livres/rotação à sequência, com diagnóstico. Nem todos os efeitos
  da folha são traduzidos. O HTML conserva a grade e prioriza leitura
  responsiva. A prévia HTML nativa confere leitura; o navegador confere o
  arquivo HTML efetivo. A escrita não se tornou WYSIWYG global.
- Imagens preservam o original e seu ajuste de proporção; altura é também
  restrição mínima de conteúdo. Não se promete distorção irrestrita de todos
  os widgets ou paridade geométrica entre saídas.
- DOCX/EPUB antigos não receberam tradução completa do modelo novo. O PDF
  pode ser impresso por um visualizador; não há integração nova com impressora.
- A CI foi atualizada, mas não executada remotamente porque nada foi enviado.
  Não houve novo passe integral Debug/ASan/UBSan/LeakSanitizer, teste em outro
  computador, impressora física ou benchmark de manuscrito grande. A fluidez
  desses cenários ainda exige medição própria.

## Conferência reproduzível

Na raiz deste checkout:

```sh
python3 tests/project_file/verify_editor_composition_evidence.py \
  --pacote build-nativo/distribuicao/INDE-EDITOR-COMPOSICAO-20261212 \
  --arquivo build-nativo/distribuicao/INDE-linux-x86_64-editor-composicao-20261212-r2.tar.gz
```

Esse comando verifica hashes das fontes delimitadas, evidências, arquivos
instalados, ELF, demonstração e arquivo compactado. Não altera o projeto nem
substitui a execução dos testes. Comandos completos de build, GUI e CTest,
resultados e hashes ficam registrados junto ao manifesto do corte.
