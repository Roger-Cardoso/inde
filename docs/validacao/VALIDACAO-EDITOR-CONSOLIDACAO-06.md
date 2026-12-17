# Validação EDITOR-06 — abas consolidadas e Arquivo

16/12/2026, America/Bahia. Checkout `obj01-audit`, branch `feature/inde-p5-single-file`, base Git `e357e11`, com alterações locais. Contrato: [EDITOR-06](../arquitetura/EDITOR-CONSOLIDACAO-06.md).

## Interface real

O roteiro `tests/project_file/test_native_editor_chrome.py` opera o aplicativo compilado por teclado e ponteiro em Xvfb, com perfil e projeto sintéticos isolados. O observador de widgets é somente leitura. O [resultado](evidencias-editor-consolidacao-06/interface/resultado.json) registra **64 verificações aprovadas**:

- Somente Texto, Semântica, Estrutura e Composição como abas; ausência do botão antigo de organização.
- Mesma prosa e identidades de parágrafos nas quatro abas e nos temas claro e escuro.
- Instrumentos de Linguística/Vínculos acessíveis em Semântica e equações/tabelas/fórmulas acessíveis em Composição.
- Recolhimento da faixa, navegação, Foco e Localizar devolvendo o espaço à folha.
- Formulários laterais, inserção de tabela/equação, cancelamento, desfazer/refazer e aparência autoral dos objetos.
- Arquivo em janela menor, sem salvar/desfazer/refazer ou ações duplicadas de Estrutura; manutenção das ações próprias do documento.
- Abertura e fechamento de Organização do documento e Recuperação de escrita com o primeiro clique; cancelamento da reabertura da composição preservando o texto.
- Restauração real das seis preferências antigas: `narrative`, `tables`, `formulas`, `math`, `linguistic` e `bindings`. Somente a preferência de interface do perfil sintético é editada entre processos encerrados; documentos não são injetados.
- Salvamento e encerramentos normais, reabertura do `.inde`, texto exato, integridade SQLite e chaves estrangeiras.

Capturas: [Composição](evidencias-editor-consolidacao-06/interface/claro-composition.png), [Semântica](evidencias-editor-consolidacao-06/interface/claro-semantic.png), [Composição escura](evidencias-editor-consolidacao-06/interface/escuro-composition.png), [Arquivo](evidencias-editor-consolidacao-06/interface/menu-avancado.png) e [Foco](evidencias-editor-consolidacao-06/interface/claro-foco.png).

Durante a validação foram identificadas e corrigidas duas falhas de layout: medição de rótulos com quebra na faixa e reserva de altura pelo painel Localizar fechado. Foi corrigida também a captura de entrada do popover ao abrir outro formulário. O roteiro de preferências usa GKeyFile para respeitar o formato da configuração GTK.

## Folha compartilhada e seções narrativas

O roteiro `test_native_shared_structure.py` passou em **53 verificações**: [resultado](evidencias-editor-consolidacao-06/folha-compartilhada/resultado.json). Exercitou a mesma folha nas abas atuais, edição, contexto narrativo, seleção, movimentação, limites de seções e persistência. Confirmou dois encerramentos normais, texto e identidades das seções após reabrir, integridade SQLite/chaves estrangeiras e ausência de críticos GTK e erros de tema nos processos INDE.

As seções continuam editáveis diretamente na folha; a retirada da aba não remove sua estrutura autoral. [Captura de Estrutura](evidencias-editor-consolidacao-06/folha-compartilhada/claro-structure.png).

## Compilação, reprodução e limites

Compilação Release concluída: [log](evidencias-editor-consolidacao-06/build.log). Conferência final do alvo `inde`: `ninja: no work to do`. `git diff --check`, compilação sintática dos roteiros alterados e leitura YAML do workflow P5 passaram. O gerador foi alterado na origem; os overlays são regenerados pelo CMake.

```sh
cmake --build build-nativo --parallel 2 --target inde
xvfb-run -a -s '-screen 0 1600x1200x24' dbus-run-session -- sh -c 'xfwm4 --compositor=off >/tmp/editor-06-wm.log 2>&1 & python3 tests/project_file/test_native_editor_chrome.py /tmp/editor-06-interface-novo'
xvfb-run -a -s '-screen 0 1600x1200x24' dbus-run-session -- sh -c 'xfwm4 --compositor=off >/tmp/editor-06-shared-wm.log 2>&1 & python3 tests/project_file/test_native_shared_structure.py /tmp/editor-06-folha-novo'
```

Os diretórios de teste devem ser novos. Foram mantidos críticos GTK fatais. O aviso Compose conhecido `Can't handle >16bit keyvals` e diagnósticos de serviços auxiliares do desktop/Xvfb são separados de falhas da aplicação; não se afirma log global vazio. Nenhum projeto autoral foi usado.

Os roteiros existentes no workflow P5 foram adaptados às abas atuais; a execução remota do workflow não foi feita nesta sessão. Esta entrega é implementação e validação locais, sem commit, push ou montagem de um novo instalador. Evidências e fontes relacionadas estão identificadas por SHA-256 no [manifesto](evidencias-editor-consolidacao-06/manifest.json).
