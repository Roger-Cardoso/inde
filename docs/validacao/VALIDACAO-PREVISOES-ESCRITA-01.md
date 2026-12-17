# Validação de previsões de escrita — PREV-01

Data: 16/12/2026, America/Bahia. Workspace: `obj01-audit`, branch `feature/inde-p5-single-file`. Implementação local, sem commit, push ou execução remota de CI nesta entrega. O checkout já continha outras alterações; elas foram mantidas.

## Resultado

**Compilação e testes locais aprovados.** Aplicativo completo compilado em Release, com os avisos estritos configurados pelo projeto. Teste do motor aprovado; regressão das projeções GTK aprovada; integração gráfica final aprovada nas **18 verificações**, com encerramento normal e `app.log` vazio sob `G_DEBUG=fatal-warnings`.

O teste gráfico criou projeto e perfil XDG descartáveis, separados dos projetos autorais, e usou teclado/mouse por X11 num Xvfb isolado. Os portais do desktop emitiram mensagens de ambiente e desconexão ao encerrar Xvfb; o processo do INDE encerrou com código zero e sem avisos próprios.

## Motor

O teste `inde_text_prediction_tests` verifica completação, próxima palavra, expressões, recuo a frequências gerais quando falta bigrama, controles independentes, limites de prefixo, fronteiras de sentença, isolamento de comandos inline, acentos e Unicode decomposto, maiúsculas, aprendizado persistente, desativação e limpeza do aprendizado, vocabulário literal Hunspell e ausência de recursos.

Com o Onboard pt_BR e o Enchant instalados nesta máquina, a consulta inicial mediu **170,31 ms** e a média de 100 consultas posteriores mediu **0,820097 ms**. São medidas locais do motor para um prefixo, não um benchmark de latência visual ou de manuscritos grandes. A interface adiciona uma pausa de 220 ms após a digitação.

O modelo retornou `estado`, `estado novo`, `está`, `estados`, `este` e `espécie` para o prefixo de teste. Essa lista comprova o funcionamento e também ilustra o limite de qualidade contextual do corpus: ainda pode sugerir continuações pouco adequadas à frase. Não se trata de revisão gramatical.

Evidência: [motor.log](evidencias-previsoes-escrita-01/motor.log).

## Projeções e integração gráfica

O teste `inde_object_text_projection_tests` passou em Xvfb: Unicode, edições recusadas, recusa de projeção desatualizada, formatação, visibilidade, estado ocupado e deslocamentos entre parágrafos. Não houve mudanças no formato persistido ou no schema.

A integração gráfica final verificou:

- Popup não altera o texto.
- Popup conserva foco na escrita.
- Seta e Tab inserem a sugestão selecionada.
- Aceitação é uma operação de undo separada da digitação.
- Refazer restaura previsão.
- Esc fecha sem inserir e permanece fechado.
- Não oferece substituição no meio de uma palavra.
- Clique insere sem perder seleção canônica.
- Palavra seguinte funciona mesmo sem bigrama específico.
- Seleção dispensa popup sem substituir texto.
- Cada nível tem controle próprio.
- Escolhas aceitas persistem em SQLite fora do projeto.
- Apagar aprendizado conclui pela interface.
- Desativar previsões conserva digitação sem popup.
- Encerramento limpo.
- Texto aceito reabre exatamente como foi salvo.
- Arquivo .inde reabre íntegro após sugestões.
- Limpeza remove escolhas sem alterar o projeto.

Depois de salvar e encerrar o aplicativo, o CLI reabriu o `.inde` em outra pasta. O conteúdo da tabela `documents` coincidiu exatamente com o texto observado na interface; `PRAGMA integrity_check` retornou `ok`, e `PRAGMA foreign_key_check` não retornou violações. O aprendizado aceito foi observado no banco separado antes de sua remoção explícita pela interface; ao final, a tabela de escolhas estava vazia e o projeto continuava íntegro.

Evidências finais:

- [Resultado completo](evidencias-previsoes-escrita-01/gtk-final/resultado.json)
- [Execução e verificações](evidencias-previsoes-escrita-01/gtk-final/execucao.log)
- [Popup](evidencias-previsoes-escrita-01/gtk-final/01-popup.png)
- [Sugestão aceita](evidencias-previsoes-escrita-01/gtk-final/02-aceita.png)
- [Popup dispensado](evidencias-previsoes-escrita-01/gtk-final/03-dispensada.png)
- [Preferências](evidencias-previsoes-escrita-01/gtk-final/04-preferencias.png)

## Correção encontrada durante a validação

A primeira execução confirmou os comandos, mas revelou um loop de avisos GTK ao encerrar: um popover filho de `GtkTextView` era tratado pela desmontagem como filho de texto ancorado. O processo de teste foi encerrado; o log repetitivo foi reduzido a um excerto. O popup passou a pertencer à caixa comum que contém a projeção, com tradução das coordenadas do cursor e desprendimento ao ocultar a vista. A execução `gtk-02` confirmou o encerramento limpo. A execução `gtk-final` repetiu a integração com o recuo às frequências gerais e aprovou as 18 verificações. O teste agora trata avisos GTK como falha imediata para evitar regressão desse loop.

A configuração CMake foi repetida após os testes. Os overlays mantiveram a integração, e Ninja retornou `no work to do`: a regeneração é idempotente. Evidência: [regeneração](evidencias-previsoes-escrita-01/regeneracao-idempotente.log).

## CI e limites de validação

O workflow P5 recebeu os caminhos do novo módulo, o alvo de teste do motor, seu filtro CTest e uma execução gráfica própria. O workflow remoto não foi executado nesta sessão.

Não foram feitos teste humano de aceitação, sessão prolongada de escrita, comparação entre grandes corpora ou benchmark da folha com milhares de parágrafos. O guard de IME usa o estado já existente do editor; esta rodada não valida todos os motores de entrada e layouts de teclado. PREV-01 se aplica às projeções da folha compartilhada; documentos legados que permaneçam no editor antigo precisam primeiro identificar os parágrafos para usar essa folha.

Contrato e uso: [PREVISOES-ESCRITA-01.md](../arquitetura/PREVISOES-ESCRITA-01.md).
