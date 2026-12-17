# Validação da correção visual das Seções Narrativas — SN-01

10/12/2026, Bahia. Checkout `obj01-audit`, branch `feature/inde-p5-single-file`,
base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Correção solicitada pelo autor após
rejeitar a apresentação inicial centrada em formulário. Referência: imagem da
conversa na cozinha, lembrança da festa e trecho da varanda fornecida neste chat.

## Resultado local

| Verificação | Resultado |
| --- | --- |
| Compilação do editor final e núcleo | Aprovada, Release |
| Suíte CTest nativa | 87/87, 397,73 s |
| Núcleo de Seções Narrativas | 34 controles aprovados |
| Percurso gráfico com mouse e teclado reais | 32 controles aprovados, dois encerramentos normais |
| Navegação focal: destino efetivamente visível | Aprovada, execução adicional |
| Projeção e privacidade | 15 controles aprovados |
| Integridade da base congelada integrada | 758 arquivos, SHA-256 conferido |
| Sintaxe Python/Bash e whitespace das mudanças | Conferidos |

A suíte nativa exercita motores, operações e persistência; o editor final é
conferido separadamente no percurso gráfico. A suíte passou durante este corte;
os ajustes finais da interface não mudaram os motores testados. Não houve nova
rodada de ASan/UBSan/LSan, aceite humano ou execução remota da CI. O workflow
existente passa a executar o driver gráfico ampliado e reter suas capturas.

## O que foi corrigido e conferido

A própria folha apresenta cabeçalhos clicáveis, controles de contexto com
edição local e escolha de herança, trilhos hierárquicos, realce preciso do trecho,
árvore de navegação e inspector com origem por campo. A estrutura não entra na
prosa. O editor de cada parágrafo continua sendo o viewport do buffer original;
não foi criado outro editor ou ambiente web.

O driver cria projeto e perfil novos, usa Xvfb/D-Bus/xfwm4 privados, envia entrada
X11 e observa widgets sem acionar sinais ou respostas programaticamente.
Confere criação antes da escrita, campos vazios recusados com edição aberta,
edição pelo cabeçalho, desfazer, texto livre guardado ao herdar, três níveis,
contextos independentes, árvore recolhível, navegação por posição, saída explícita
dos escopos, remoção com conservação da prosa, menu contextual, exclusividade dos
instrumentos na especialidade, arquivo único salvo/reaberto e encerramento.

O documento fictício “Conversa na cozinha — visual” reproduz a situação da
referência com prosa real editável. O trecho Varanda deve combinar POV da seção
principal, tempo da lembrança e lugar local. A cena de Raul deve conservar seu
contexto independente. A janela menor é exercitada com rolagem própria do
inspector; não se exige que um painel mais alto que a janela mostre tudo de uma
vez. Capturas e resultado final são retidos no diretório de evidências.

## Problemas encontrados durante a correção

- O primeiro clique do driver atingiu o corpo expandido da árvore, em vez do
  título do expansor. O driver agora clica no título e confere recolhimento.
- A navegação inicialmente só dava foco ao viewport. Foi corrigida para
  posicionar o cursor no buffer canônico antes de focar. O teste navega entre
  pai, descendente e cena irmã, conferindo valores efetivos.
- Digitar uma string vazia no driver não apaga o campo. Ele passou a enviar
  Backspace após selecionar o valor, exercitando a validação de fato.
- A checagem inicial da janela menor exigia todos os campos simultaneamente
  visíveis. O percurso passou a verificar alcance real com rolagem do painel.

A rodada final usa o mesmo binário do editor que foi inspecionado. Os avisos de
inicialização conhecidos de keyvals e serviços do desktop são registrados;
os controles recusam Gtk/Gdk/GLib-GObject críticos. As tentativas anteriores
permanecem nos diretórios `/tmp/inde-sn-visual-01` a `04`, enquanto disponíveis,
e não são apresentadas como passes.

## Preservação e limites

Sem commit, push ou publicação. Sem projeto autoral aberto, migração de schema
ou alteração do checkout oficial `inde`/main. O HEAD oficial continuou
`d41a5c9b9809ca7d40beb6ff10f22f1a5b451e0b`; a alteração preexistente de modo em
`Preparar-ponte.sh` foi conservada. A fonte congelada continua com SHA-256
`554623abec5d7c3c175dab2aa6bbabc8a95abd6e3d98a27191cea0260a4965c4`.

Os cabeçalhos ficam entre unidades de parágrafo; um início interno é apresentado
acima do parágrafo, sem inserir quebra. O realce de trecho mantém precisão por
caractere, enquanto trilhos indicam interseção do escopo com cada parágrafo.
Texto livre permanece uma opção independente e permanente. Integrações futuras
com tempo, espaço e entidades não foram simuladas nem substituem esse texto.
Ver [contrato e limites](../arquitetura/SECOES-NARRATIVAS-SN-01-VISUAL.md).

## Evidências e reprodução

O [manifesto](evidencias-secoes-sn01-visual/manifesto.json) associa fontes atuais,
logs e capturas por SHA-256. O manifesto anterior da SN-01 permanece histórico.
Execute `python3 tests/project_file/verify_sections_visual_evidence.py` para
conferir este corte; isso verifica integridade e os resultados retidos, sem
substituir uma execução dos testes.

Percurso gráfico completo, em diretório novo:

```bash
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  python3 tests/project_file/test_native_sections.py /tmp/inde-secoes-visual-novo
```

Checagem focal adicional, também em diretório novo:

```bash
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  python3 docs/validacao/evidencias-secoes-sn01-visual/navigation_probe.py /tmp/inde-secoes-navegacao-novo
```

A checagem focal reutiliza os helpers e o observador do driver, abre o documento
visual, navega à cena de Raul e exige que seu parágrafo esteja efetivamente
alcançável pelo mouse na viewport. Foi executada após a rodada completa, com
o mesmo binário. O panorama mostra a folha rolada ao início mantendo o cursor
na varanda; o inspector continua descrevendo essa posição, independentemente
do que foi rolado para fora da tela.

- [Panorama na folha nativa](evidencias-secoes-sn01-visual/gtk/panorama-visual.png).
- [Trecho parcial e suas origens](evidencias-secoes-sn01-visual/gtk/referencia-visual.png).
- [Janela menor, inspector rolado](evidencias-secoes-sn01-visual/gtk/janela-menor.png).
- [Resultado gráfico: 32 controles](evidencias-secoes-sn01-visual/gtk/resultado.json).
