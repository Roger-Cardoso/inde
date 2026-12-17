# Validação — cabeçalhos compactos e herança por edição

10/12/2026, Bahia. Checkout `obj01-audit`, branch `feature/inde-p5-single-file`,
base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Atende à revisão do autor sobre
linhas do cabeçalho, retirada dos botões aparentes, herança implícita e remoção
pelo início da escrita ou pelo menu do cabeçalho.

## Resultados locais

| Conjunto | Resultado |
| --- | --- |
| Compilação completa Release e editor final | Aprovada |
| Núcleo focal | 65 verificações aprovadas |
| Percurso gráfico real | 30 controles aprovados |
| Projeção/publicação e privacidade | 15 controles aprovados |
| Suíte nativa ampla | 86/87 na primeira rodada, 396,11 s |
| Repetição do único teste que falhou | 1/1 aprovado, 4,20 s |
| Fonte congelada integrada | 758 arquivos conferidos |

A falha inicial foi `inde_project_file_desktop_tests`, no subteste que escolhe a
associação MIME em perfil isolado. O subprocesso de integração do desktop saiu
com código 2. A repetição isolada passou em todos os seus oito casos. A causa da
falha inicial não foi estabelecida; não há alegação de uma rodada única 87/87.
As fontes da integração desktop não foram alteradas neste corte. Os dois logs
são preservados. Todos os 87 testes tiveram passe ao consolidar as execuções.

Sem execução remota da CI ou nova rodada de sanitizers. O workflow já executa
o driver gráfico ampliado. Este registro não substitui o passe humano em obra
longa e não certifica todas as combinações de IME, alternativas e reordenação.

## Verificações de comportamento

O driver usa projeto/perfil fictícios, Xvfb/D-Bus/xfwm4 privados, mouse e teclado
X11. O observador consulta estado e geometria, sem responder por sinais GTK.

- Confere as três entradas de POV/Tempo/Lugar com a mesma coordenada vertical,
  sem controles aparentes Herdar, Encerrar ou X.
- Repete o caso de seção vazia, Enter, escrita e apagamento. Backspace no início
  da seção agora retira o agrupamento, conservando a prosa. Desfazer o restaura.
- Edita nome e contexto diretamente. Foca um valor herdado e pressiona Enter sem
  alterá-lo, depois muda o pai e exige que o filho acompanhe a mudança.
- Confere no arquivo salvo que o campo do filho continua marcado como herdado,
  em vez de conter uma cópia independente fabricada pelo foco.
- Usa três níveis: uma edição intermediária governa os descendentes; uma edição
  posterior no descendente o torna independente da próxima alteração do pai.
- Abre o menu com clique direito sobre o cabeçalho e executa Encerrar seção.
  Abre também Remover seção e exige promoção dos filhos e conservação literal
  da prosa. Na promoção, os campos herdados passam ao novo superior e os valores
  independentes permanecem. Retirar a raiz libera os filhos na raiz do documento.
- Confere criação de objeto dentro e fora do escopo, confirmação do arquivo
  único, reabertura, conservação das seções vazias, recuperação explícita de
  uma seção antiga indisponível e dois encerramentos normais.

Os testes do núcleo cobrem herança por campo, origens, edição com o mesmo valor
recebido, independência vazia, remoção/promocão de texto e objetos, proteção de
seleções, não interceptar Backspace no interior do texto, snapshots e os casos
de integridade herdados do corte anterior. Novas irmãs não copiam declarações
locais da seção anterior. O histórico continua conservando o modo herdado/local.

Os logs gráficos finais não contêm Gtk/Gdk/GLib-GObject críticos. Os avisos
conhecidos de keyvals e de serviços do desktop continuam registrados. As mensagens
de conexão encerrada após a saída pertencem à desmontagem do ambiente privado.

## Design e preservação

O formulário visual de contexto foi reduzido a uma linha de rótulos e caixas,
com três colunas iguais, abaixo do nome editável. O editor permanece nativo e
usa a mesma folha e os mesmos objetos nas outras especialidades. O clique
secundário do cabeçalho tem precedência sobre o menu genérico do parágrafo.

Nenhum projeto autoral foi aberto ou migrado. Sem commit, push ou publicação.
O checkout oficial `inde`/main permaneceu em
`d41a5c9b9809ca7d40beb6ff10f22f1a5b451e0b`, conservando a alteração preexistente
de modo em `Preparar-ponte.sh`. Base integrada conservada: SHA-256
`554623abec5d7c3c175dab2aa6bbabc8a95abd6e3d98a27191cea0260a4965c4`.

A remoção não apaga ocorrências ou prosa; seus registros privados arquivados
preservam proveniência. Relações semânticas que impedem retirada continuam
protegidas. Não foi adicionado mecanismo de conversão silenciosa de dados
externamente divergentes. Não há nova migração de SQLite. Valores locais vazios
passaram a ser válidos; leitores antigos que os recusavam precisam da compilação
atual. Veja o [contrato](../arquitetura/SECOES-NARRATIVAS-SN-01-COMPACTO.md).

## Reprodução e evidências

```bash
cmake --build build-nativo --parallel 2
build-nativo/inde_narrative_sections_tests
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  python3 tests/project_file/test_native_sections.py /tmp/inde-secoes-compacto-novo
ctest --test-dir build-nativo --output-on-failure
```

Use um diretório novo no teste gráfico. O registro retido inclui logs, resultado
gráfico, leitura de SQLite do arquivo confirmado e capturas reais. Execute
`python3 tests/project_file/verify_sections_compact_evidence.py` para conferir
os hashes e os resultados retidos; isso não reexecuta os testes.

[Captura do cabeçalho compacto](evidencias-secoes-sn01-compacto/gtk/cabecalhos-diretos.png).
Os registros anteriores SN-01, VISUAL e ESCRITA permanecem como snapshots
históricos das fontes e das interfaces daqueles cortes.
