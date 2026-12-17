# Validação — Seções Narrativas pela escrita e conservação de seções vazias

10/12/2026, Bahia. Checkout `obj01-audit`, branch `feature/inde-p5-single-file`,
HEAD base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Corte posterior à primeira
correção visual, atendendo ao relato de Enter/apagar e à revisão do fluxo pelo
autor. Não é uma migração de obra nem uma nova fase do projeto.

## Resultados locais

| Conjunto | Resultado |
| --- | --- |
| Compilação completa Release e editor final | Aprovada |
| Suíte nativa CTest | 87/87, 419,65 s |
| Núcleo focal final de Seções Narrativas | 56 verificações |
| Integração de objetos e associação narrativa | Aprovada no teste nativo |
| Percurso gráfico final com entrada X11 real | 22 controles, dois encerramentos normais |
| Projeção/publicação e privacidade | 15 controles |
| Fonte congelada integrada | 758 arquivos conferidos |
| Sintaxe Python/Bash e whitespace | Conferidos |

A suíte completa passou durante o corte, após as correções de motores e
persistência. O núcleo focal final acrescenta a recuperação explícita e passou
em 56 controles. Os últimos ajustes de foco/apresentação foram conferidos com
a compilação final e o percurso gráfico. Não foi executada uma nova rodada de
ASan/UBSan/LSan ou CI remota. O workflow existente executa o driver atualizado.

## Defeitos corrigidos

1. Apagar todo o alcance de uma seção a tornava órfã. Agora uma edição aceita
   pode deixá-la vazia e editável, preservando identidade, campos e árvore.
   Marcações semânticas comuns conservam sua regra de orfandade.
2. Seções antigas sem limites resolvidos ficavam desativadas na árvore. Agora
   podem ser navegadas e restauradas explicitamente como seção vazia pelo
   cabeçalho. Digitar não legitima evidência externa divergente.
3. Apagar várias irmãs podia sobrepor seus pontos vazios. Seus registros são
   conservados e fechados, sem escolher arbitrariamente uma dona da escrita.
4. Gravidades opostas nas extremidades de um escopo vazio podiam fazer as
   marcas GTK capturarem texto que o motor não atribuía à seção. As gravidades
   são normalizadas e sincronizadas com os marcadores reais do editor.
5. Encerrar novamente uma seção fechada podia acrescentar outra quebra.
   O comando agora apenas posiciona a continuação fora dela.
6. O controle Encerrar do cabeçalho atua pelo ID daquele cabeçalho, em vez de
   depender de qual descendente coincidia com a posição anterior do cursor.
7. A edição do cabeçalho não bloqueia a folha ao guardar por perda de foco.
   O teste exige guardar o nome sem consumir o clique de navegação seguinte.
8. Escolher Herdar depois de digitar um valor conserva também a redação recém
   digitada. O controle passa a mostrar o valor efetivo herdado; o texto local
   pode ser retomado posteriormente.
9. O trilho alcança o parágrafo vazio final de uma seção aberta. Um escopo vazio
   fechado não ganha alcance sobre prosa nova apenas por coincidir com seu início.

## Fluxo exercitado

O teste gráfico cria projeto/perfil fictícios com o núcleo real, abre o editor
nativo, envia mouse e teclado e consulta um observador somente de leitura.
Não responde a formulários por sinais GTK nem usa uma implementação web.

O primeiro Enter cria uma seção sem cadastro. O percurso digita e apaga,
retorna ao parágrafo vazio, cria outra seção por Ctrl+Enter, apaga seu conteúdo
e o separador e exige ambos os cabeçalhos e a árvore ainda editáveis. Depois
edita nome/POV, troca herança preservando texto, cria subseção pelo teclado,
confere herança de POV, encerra a subseção, continua no pai e inicia uma irmã.
Desfaz/refaz escrita e confere a conservação da estrutura.

Cria uma equação dentro do escopo, encerra a seção e cria outra fora dele.
Confirma o arquivo único, reabre o conteúdo em SQLite e verifica por identidade
que apenas a ocorrência produzida dentro recebeu a associação. A primeira
rodada gráfica encontrou uma falha do driver: ele identificava a segunda
ocorrência pela posição no vetor, cuja ordem varia por ID. Foi corrigido para
usar a diferença entre identidades; nenhuma correção de produto foi inferida
dessa falha do teste.

A reabertura exige todos os cabeçalhos editáveis. Outro documento fictício
contém uma seção órfã do comportamento anterior; o teste navega nela, restaura
seus limites no cabeçalho e escreve sem duplicar a seção ou perder sua identidade.
Os logs finais não contêm Gtk/Gdk/GLib-GObject críticos. Avisos conhecidos de
keyvals e serviços do desktop continuam registrados. Mensagens de término do
Xvfb/D-Bus após a saída são parte da desmontagem do ambiente privado.

O teste nativo de objetos exercita equação, tabela e fórmula associados à seção,
undo/redo da associação, persistência e recusa de uma intenção com ponto fora
da jurisdição. O seletor gráfico de imagens não foi repetido neste corte; a
operação de importação recebe a mesma associação na camada de criação. Não foi
certificado um manuscrito autoral longo ou todas as combinações de IME, arranjos,
alternativas e reordenação junto a seções; os testes existentes dessas áreas
continuam na regressão nativa.

## Preservação e fronteiras

Sem commit, push, publicação ou projeto autoral aberto. Sem nova tabela SQLite
ou migração de schema. O campo privado opcional objects usa os snapshots e
checkpoints existentes. A criação do objeto e seu pertencimento são publicados
juntos pelo motor de composição. Fontes congeladas conservadas: SHA-256
`554623abec5d7c3c175dab2aa6bbabc8a95abd6e3d98a27191cea0260a4965c4`.

O checkout oficial `inde`/main permaneceu em
`d41a5c9b9809ca7d40beb6ff10f22f1a5b451e0b`, com a alteração preexistente de modo
em `Preparar-ponte.sh` conservada. Alterações locais de outras frentes foram
preservadas. Os manifestos SN-01 e SN-01-VISUAL anteriores são snapshots
históricos, não certificados das fontes posteriores.

A associação de objetos já existentes ao redesenhar limites não foi convertida
em inferência automática. Cabeçalhos continuam entre unidades de parágrafo;
limites internos de trecho conservam realce por caractere. Texto livre é
permanente. Veja o [contrato atual](../arquitetura/SECOES-NARRATIVAS-SN-01-ESCRITA.md).

## Reprodução

```bash
cmake --build build-nativo --parallel 2
ctest --test-dir build-nativo --output-on-failure
build-nativo/inde_narrative_sections_tests
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  python3 tests/project_file/test_native_sections.py /tmp/inde-secoes-escrita-novo
```

O diretório do teste gráfico deve ser novo. Para conferir o registro retido,
execute `python3 tests/project_file/verify_sections_writing_evidence.py`.
O manifesto associa fontes, resultados e capturas por SHA-256; conferir os
hashes não substitui reexecutar os testes ou o passe humano.

[Captura dos cabeçalhos diretos](evidencias-secoes-sn01-escrita/gtk/cabecalhos-diretos.png)
e [seção antiga restaurada](evidencias-secoes-sn01-escrita/gtk/recuperacao-secao.png).
A captura adicional usa o mesmo editor final e um manuscrito fictício preenchido,
com ferramentas recolhidas, sem editar a imagem ou a prosa por automação oculta.
