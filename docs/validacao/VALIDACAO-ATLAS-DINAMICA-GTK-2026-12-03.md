# Conferência pontual GTK — atlas e dinâmica de atributo

Em 3 de dezembro de 2026, o INDE foi aberto no display X11 real `:0` e operado por teclado e mouse com projeto fictício. A navegação e os diálogos descritos abaixo foram conferidos no aplicativo. **Há uma ocorrência Gtk-CRITICAL de foco pendente de investigação. A rodada global continua adiada.** Este registro não representa aceite humano, release ou aprovação integral dos laboratórios.

## Base e isolamento

- Checkout: `obj01-audit`, branch `feature/inde-p5-single-file`, HEAD `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`, com alterações locais preexistentes, inclusive arquivos não rastreados.
- Executável existente: `build-nativo/inde-especial`; SHA-256 `6c3625a16e3022259d58dce29fc29a3058b91b6ab009568ae8a4c1957459c146`. Não houve recompilação nem alteração de código do aplicativo nesta conferência.
- Display: `:0`, 1920 × 1080, X.Org 21.1.11. Backend GTK X11 e renderizador Cairo; a rodada não avalia aceleração gráfica por hardware.
- A fixture foi criada por `inde_project_file_native_tests` exclusivamente em [fixture](evidencias-atlas-dinamica-2026-12-03/fixture). O retorno e a preparação constam em [fixture.log](evidencias-atlas-dinamica-2026-12-03/fixture.log). Esse executável também executa suas próprias verificações nativas locais; a bateria global e `run_graphical_50.py` não foram acionados.
- Projeto utilizado: [Projeto-portatil.inde](evidencias-atlas-dinamica-2026-12-03/fixture/Projeto-portatil.inde). Perfis, dados, cache e estado desta sessão estão na pasta de evidências, separados do perfil habitual. O ambiente está em [environment.json](evidencias-atlas-dinamica-2026-12-03/environment.json).
- O modo existente `--arquivo-usabilidade` abre a janela real e observa controles em JSON. As ações desta rodada usaram eventos X11; não foram chamados diretamente os handlers GTK para simular aceite ou seleção.
- Acervo real selecionado pelo diálogo: `/home/roger/Documents/Projects/mapa`, contendo os seis pacotes `tiny-world-*`. O acervo foi consultado; os dados autorais usados para escrita e persistência são sintéticos.
- Comandos gráficos fora do sandbox foram submetidos a aprovações pontuais. O sandbox também bloqueou leituras comuns com `bwrap: loopback: Failed RTM_NEWADDR: Operation not permitted`, que precisaram de execução aprovada fora dele.

## Percursos confirmados

Cada captura indicada possui um JSON de mesmo nome com a observação dos controles, salvo quando especificado de outra forma.

| Percurso | Resultado observado | Evidência |
| --- | --- | --- |
| Abrir o projeto e entrar em Mapas | Documento fictício disponível; Mapas apresenta Composição cartográfica, Região vetorial e Planeta clássico. | [01](evidencias-atlas-dinamica-2026-12-03/01-inicial.png), [02](evidencias-atlas-dinamica-2026-12-03/02-mapas.json) |
| Entrar no atlas sem acervo no perfil novo | Mensagem de indisponibilidade orienta usar Localizar acervo real. A interface permanece navegável. | [03](evidencias-atlas-dinamica-2026-12-03/03-atlas-inicial.json) |
| Selecionar a pasta dos seis pacotes | Seletor nativo aberto; pasta selecionada e atlas carregado, com mapa e atribuições. | [04](evidencias-atlas-dinamica-2026-12-03/04-localizar-acervo.json), [08](evidencias-atlas-dinamica-2026-12-03/08-atlas-carregado.png) |
| Maximizar e inspecionar localidade | Janela maximizada; clique no rótulo Salvador retorna coordenadas, nome e fonte GeoNames. | [10](evidencias-atlas-dinamica-2026-12-03/10-atlas-janela.png), [11](evidencias-atlas-dinamica-2026-12-03/11-atlas-inspecao-salvador.json) |
| Zoom e deslocamento pelo teclado | `+` e seta direita levam de zoom 5 a zoom 6, com mudança de longitude. | [12](evidencias-atlas-dinamica-2026-12-03/12-atlas-zoom-teclado.json) |
| Enquadramento Brasil | Seleção leva a latitude −22°, longitude −44°, zoom 7. | [13](evidencias-atlas-dinamica-2026-12-03/13-atlas-enquadramento-brasil.json) |
| Camadas, ADM2 e atribuições | Ativadas fronteiras internas, biomas, profundidades, localidades, relevo e hidrografia. ADM2 aparece com fronteiras; o mapa apresenta limites, rios, biomas e curvas. A atribuição inclui as fontes correspondentes. ADM2 também foi alternado. | [14](evidencias-atlas-dinamica-2026-12-03/14-atlas-biomas.png), [16](evidencias-atlas-dinamica-2026-12-03/16-atlas-seis-camadas.png), [17](evidencias-atlas-dinamica-2026-12-03/17-atlas-filtro.png) |
| Filtro de biomas | Selecionado Florestas tropicais úmidas; outras áreas deixam de receber a cor de bioma. | [50](evidencias-atlas-dinamica-2026-12-03/50-atlas-filtro-reaberto.png) |
| Voltar ao mundo e retornar ao atlas | Retorno à composição sem mundo cadastrado; nova abertura recupera o acervo e a vista do atlas. | [18](evidencias-atlas-dinamica-2026-12-03/18-retorno-mundo.json), [50](evidencias-atlas-dinamica-2026-12-03/50-atlas-filtro-reaberto.json) |
| Arrastar e cancelar seleção de acervo | Após arraste, centro da vista passa a −21,4898°, −45,0986°, zoom 7. Seletor de acervo cancelado; captura final sem controles do seletor. | [52](evidencias-atlas-dinamica-2026-12-03/52-atlas-apos-arraste.json), [55](evidencias-atlas-dinamica-2026-12-03/55-atlas-final-sem-dialogo.json) |
| Abrir Dinâmica de atributo | Formulário modal com abas Parâmetros, Regimes e Cenário, curva e consultas. Ao abrir, a consulta de 500 h mostra 176,95 e a meta 250 é alcançada em 937 h. | [22](evidencias-atlas-dinamica-2026-12-03/22-dinamica-inicial.png) |
| Recusar parâmetros inválidos | Limite 50, menor que atributo inicial 100: mensagem de validação, curva sem amostras e botões de salvar/exportar indisponíveis. | [28](evidencias-atlas-dinamica-2026-12-03/28-invalido-confirmado.json) |
| Proteger e descartar rascunho | Tentativa de fechar mantém o formulário com “Salve ou descarte o rascunho antes de fechar.” Descartar restaura valores e resultados padrão. | [31](evidencias-atlas-dinamica-2026-12-03/31-protecao-rascunho.json), [32](evidencias-atlas-dinamica-2026-12-03/32-cenario-campos.png) |
| Validar e salvar Cenário | Campos vazios recusados. Salvo cenário `Conferencia GTK atlas e dinamica`, atributo `Resistencia`, atividade `Treino sintetico sem economia real`, sem vínculos a personagem ou entidade. | [33](evidencias-atlas-dinamica-2026-12-03/33-cenario-vazio.json), [34](evidencias-atlas-dinamica-2026-12-03/34-cenario-salvo.json) |
| Consulta fora do horizonte | Em cenário válido, consultar 2000 h com horizonte 1000 h mostra “Hora fora do horizonte”. | [35](evidencias-atlas-dinamica-2026-12-03/35-hora-fora-valida.json) |
| Adicionar e retirar regime | Regime muda a curva e o valor em 500 h para 145,37; a meta fica fora do alcance. Retirar restaura 176,95 e alcance em 937 h; rascunho descartado antes da exportação. | [36](evidencias-atlas-dinamica-2026-12-03/36-regime-valido.json), [37](evidencias-atlas-dinamica-2026-12-03/37-regime-retirado.json) |
| Exportar e cancelar CSV | Seletor nativo permite gravar CSV na pasta de evidências; mensagem “Curva exportada.” Uma nova exportação foi cancelada e retornou ao formulário. | [38](evidencias-atlas-dinamica-2026-12-03/38-exportar-csv.json), [39](evidencias-atlas-dinamica-2026-12-03/39-csv-exportado.json), [49](evidencias-atlas-dinamica-2026-12-03/49-exportacao-cancelada.json) |
| Confirmar e reabrir o arquivo único | Ctrl+S confirma estado 4. Após encerrar normalmente e reabrir, selecionar o cenário salvo na lista recupera título, atributo e atividade. | [40](evidencias-atlas-dinamica-2026-12-03/40-projeto-confirmado.json), [48](evidencias-atlas-dinamica-2026-12-03/48-cenario-restaurado.png) |

## Conferência dos artefatos

O [CSV exportado](evidencias-atlas-dinamica-2026-12-03/curva-teste.csv) contém cabeçalho `Hora,Atributo` e 1.001 amostras, de 0 a 1000 h. Os valores conferidos são 100 na hora 0, 176,947115633 na hora 500 e 259,128788243 na hora 1000. O valor de 500 h concorda com o arredondamento exibido no formulário.

A leitura somente em memória do SQLite incorporado ao estado 4 confirmou a tabela `attribute_growth_scenarios`, com um cenário de revisão 1 e os campos digitados pela interface. Os parâmetros persistidos são horizonte 1000, carga semanal 10, inicial 100, máximo 500, inclinação 0,005, intensidade 1,2, talento 0,1, proficiência 0,05; consulta 500 h, meta 250 e nenhum regime. A conferência reproduzível e os hashes estão em [verificacao.json](evidencias-atlas-dinamica-2026-12-03/verificacao.json) e [manifesto-evidencias.json](evidencias-atlas-dinamica-2026-12-03/manifesto-evidencias.json).

## Ocorrências e limites

- Os seletores de acervo emitiram `GtkDialog mapped without a transient parent. This is discouraged.` O código do seletor de pasta não informa a janela proprietária. A abertura, seleção e cancelamento puderam ser concluídos, mas o vínculo e o foco desse diálogo merecem ajuste posterior. Não houve alteração do código para corrigir isso nesta rodada.
- O ambiente alterna o foco entre a aplicação e o terminal das ferramentas. Algumas tentativas atingiram a janela errada, perderam o menu flutuante ou tentaram agir antes da atualização do observador. Houve também interferência da conclusão automática durante a digitação do caminho. Esses ensaios foram repetidos com foco explícito, colagem do caminho e observação dos controles. Não se atribui automaticamente essas falhas ao produto.
- Os arquivos `05`, `07`, `20`, `23`–`27`, `29`, `41`, `42`, `51`, `53` e `54` preservam etapas intermediárias, tentativas sem confirmação ou capturas ainda durante carregamento/fechamento. Seus nomes não constituem aprovação de teste. Em particular, `29` ainda tinha parâmetros inválidos e `42` ainda mostrava Novo cenário; a consulta válida e a recuperação correta são `35` e `48`.
- ADM2 e o filtro de biomas são condicionais às camadas. A ausência inicial desses controles não foi confirmada como problema de largura. A conferência principal usou janela maximizada em 1920 × 1080.
- Esta rodada não mede latência, uso de memória ou estabilidade prolongada. Não esgota os enquadramentos, níveis de zoom, filtros, temas, tamanhos de janela ou percursos de teclado.
- Permanecem fora deste recorte: criação/derivação de região cartográfica editável, vínculo de cenário com personagem/entidade real, conflitos entre sessões, cópias/conversões adicionais e avaliação autoral representativa. A persistência pontual aqui não substitui as verificações anteriores desses contratos.
- O log da primeira sessão contém uma ocorrência crítica: `(inde-especial:29950): Gtk-CRITICAL **: 10:20:43.075: gtk_window_get_focus: assertion 'GTK_IS_WINDOW (window)' failed`. Ela ocorreu durante a sequência de exportação CSV; a correlação temporal não isola sua causa. O CSV foi gravado, o cenário foi confirmado no estado 4 e a aplicação pôde ser encerrada e reaberta. A reabertura não contém outra ocorrência crítica até a conferência final. Isso não torna a primeira sessão tecnicamente limpa. A origem pode envolver o ciclo de vida/foco do seletor, do formulário ou do observador de teste e precisa de reprodução diagnóstica antes de atribuição definitiva.
- Não houve execução com `G_DEBUG=fatal-criticals`, depurador ou sanitizadores nesta rodada. A ocorrência deve ser tratada como pendência técnica, sem converter o sucesso dos percursos funcionais em aprovação completa.

## Estado deixado para revisão

INDE aberto em `:0`, na vista Mapa real, com o projeto fictício e sem seletor de arquivos pendente. O PID observado está em [app.pid](evidencias-atlas-dinamica-2026-12-03/app.pid), sujeito ao ciclo de vida normal do processo. O estado autoral salvo permanece no `.inde` de teste; preferências do atlas ficam no perfil isolado.

Os registros estão em [evidencias-atlas-dinamica-2026-12-03](evidencias-atlas-dinamica-2026-12-03), incluindo capturas PNG, observações JSON, logs e o auxiliar de interação. `acoes.jsonl` registra as chamadas feitas pelo auxiliar; algumas sequências adaptativas foram executadas diretamente nos comandos aprovados, portanto esse journal não é uma reprodução integral de todos os eventos X11.

**Rodada global adiada; percursos funcionais registrados com ressalva Gtk-CRITICAL; investigação de foco e aceite humano pendentes.**
