# SN-08 — estrutura interna e posições independentes

11 de dezembro de 2026, Bahia. Checkout `obj01-audit`, branch
`feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`.
Alteração incremental sem commit, push ou migração de projetos autorais.

## Resultado e escopo

A base interna agora move uma seção com suas descendentes entre irmãos,
para outro pai ou para a raiz documental. Destinos usam identidades de pai
e filho de referência. Ordem e profundidade são derivadas, sem geometria ou
lado a lado. Nenhum comando de movimentação de seção foi registrado na
interface, nos menus ou nos atalhos. Os 34 arquivos de interface comparados
com o manifesto da SN-07 permanecem idênticos.

As posições vazias podem existir e ser reordenadas sem parágrafos ou caracteres
de preenchimento. A edição de uma linha vazia em Texto conserva a seção,
fecha sua âncora quando necessário para não absorver o vizinho e permite que
um bloco volte a ela pelo movimento já existente. Pais vazios e filhas vazias
são destinos distintos, alcançados um nível por vez nos casos cobertos.

O preenchimento inicial da SN-07 permanece nas operações já aprovadas. Este
corte permite apagá-lo sem destruir o agrupamento ou seu destino; não retira
automaticamente linhas de projetos existentes. O nome, contexto e identidade
da seção continuam separados da identidade do parágrafo apagado.

## Cobertura e evidência

| Verificação local | Resultado |
| --- | --- |
| Suíte nativa completa, Xvfb e D-Bus privados | 88/88 passaram; 382.44 s |
| Rodada focal após a proteção final de objetos | 1/1 passou; 71 verificações |
| Núcleo de posições e reordenação de seções | 71 verificações passaram |
| Regressão do núcleo de Seções Narrativas | 235 verificações passaram |
| Limpeza e retorno sem preenchimento, teclado real | 26 verificações passaram |
| Regressão anterior de teclado | 35 verificações passaram |
| Hierarquia e entrada nos cabeçalhos | 23 verificações passaram |
| Reserva do último bloco | 24 verificações passaram |
| Publicação e privacidade | 15 verificações passaram |
| Fontes da interface comparadas com SN-07 | 34 arquivos idênticos |
| Base congelada integrada | 758 arquivos conferidos; schema 37 preservado |

O teste interno inclui movimento da subárvore inteira, transferência e promoção,
herança de contexto, seleção Unicode por ID, payloads compartilhados, estilos,
referências nomeadas, alternativas multilinha, reordenação de vazias coincidentes,
snapshot/recovery, undo/redo e reabertura SQLite. Testa recusas de ciclos,
profundidade 65, destinos inexistentes ou de outro pai, blocos parciais,
permutação incompleta/duplicada e fragmentação de referências.

A campanha gráfica usa xdotool com sonda somente de leitura. Apaga o
preenchimento por Delete e por Backspace em Texto, verifica a preservação das
seções ocultas, retorna à especialidade Seções Narrativas e reordena um bloco
para o destino sem preenchimento. Confere texto, ID, contexto, cursor,
desfazer/refazer, salvamento e dois encerramentos normais, para raiz e subseção.

Um teste adicional de revisão cobre a filha vazia no fim do pai: a posição
estrutural não pode fazer o contexto do pai capturar o primeiro bloco da seção
seguinte. A rodada geral anterior a esse ajuste foi interrompida; seu log é
preservado e não conta como passe. A compilação final inclui a correção.

A revisão final ampliou a recusa de movimentação conjunta para objetos
anexados a passagens parciais descendentes. O executável foi recompilado e
as 71 verificações do núcleo, incluindo essa recusa, passaram novamente em
rodada focal. Esse último ajuste de guarda ocorreu durante a suíte geral;
o log focal final fica separado para identificar a revisão efetivamente testada.

Resultados e hashes ficam em `evidencias-secoes-sn08-posicoes/manifesto.json`.
Conferência somente de leitura:

```sh
python3 tests/project_file/verify_sections_positions_evidence.py
```

## Limites e sequência futura

O motor interno exige limites de blocos completos. Passagens parciais e
seções com objetos anexados não são movimentadas como se a disposição da
folha mista já estivesse integrada: a operação é recusada. A futura exposição
na interface precisa coordenar esse proprietário, definir o gesto e seus
indicadores e conferir os casos de apresentação nas especialidades.

Sem alteração de schema, migração ou conversão dos projetos reais. O corte
usa Release no Linux local, sem nova campanha de sanitizadores ou outra
distribuição. A CI foi ampliada, mas não executada remotamente nesta rodada.
Não foi montado outro pacote de distribuição para as operações internas.
O executável de desenvolvimento foi recompilado; a entrega SN-07 foi preservada.
