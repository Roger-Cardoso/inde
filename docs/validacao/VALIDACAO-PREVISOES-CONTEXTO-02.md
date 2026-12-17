# Validação PREV-02 — previsões contextuais e levantamento de vocabulário

16/12/2026, America/Bahia. Workspace `obj01-audit`, branch `feature/inde-p5-single-file`. Alterações locais; sem commit, push ou execução remota de CI. Os projetos autorais não foram usados no treino ou alterados pelos testes.

## Melhoria das previsões em português

**Implementação e validação locais aprovadas.** Aplicativo completo e ferramentas compilados em Release com os avisos estritos do projeto. A recompilação final retornou `no work to do`. O teste do motor e os três testes Python de integridade/preparação passaram. A integração gráfica final passou em **20 verificações**.

O modelo final foi derivado do Tatoeba português, com quatro palavras anteriores de contexto e sequências de até cinco palavras. Tamanho: **3845431 bytes**, com **225.000 sequências retidas** e **3214148 palavras de treino**. Fonte, créditos e hashes: `recursos/previsao/manifest.json`. A aplicação continua offline e sem dependências novas de motores neurais.

### Comparação quantitativa

Foram reservados aproximadamente 5% dos segmentos completos. A partição usa hash de sequências de tokens normalizados, e variantes que só diferem em pontuação/espaçamento são deduplicadas antes da divisão. Nenhuma sequência completa idêntica aparece em treino e teste. Os três sistemas receberam os mesmos **20.000 contextos**, com aprendizado e ortografia desativados para medir a previsão geral. Há **16.995 posições elegíveis** para avaliar duas palavras seguintes.

| Configuração | Primeira sugestão | Até 3 itens | Até 6 itens | Expressão: próximas duas palavras |
| --- | ---: | ---: | ---: | ---: |
| PREV-01 + Onboard | 3,35% | 4,96% | 10,54% | 0,01% |
| PREV-01 + corpus novo (isola os dados) | 13,50% | 20,69% | 28,41% | 2,59% |
| PREV-02 + corpus novo | 18,36% | 27,55% | 34,94% | 5,98% |

Definições: um acerto de próxima palavra corresponde à primeira palavra de um item exibido, inclusive quando o item é uma expressão. "Até 6" usa os seis itens reais da lista, que podem repetir a primeira palavra em itens de palavra/expressão. O acerto de expressão exige que uma expressão oferecida comece exatamente pelas duas próximas palavras do trecho reservado. Não é uma medida de revisão gramatical ou entendimento narrativo.

A comparação intermediária usa o algoritmo antigo com o corpus novo: separa a melhora dos dados da melhora de classificação/busca de expressões. O binário anterior foi copiado antes de alterar o motor e preservado em `dados/previsao-contexto-02/baseline-probe`; seu hash e o do binário atual estão em [proveniencia-avaliacao.json](evidencias-previsoes-contexto-02/proveniencia-avaliacao.json).

Uma comparação preliminar com divisão por frase textual foi preservada em `comparacao-preliminar`. Os valores acima a substituem: a versão final agrupa também sequências iguais com pontuação diferente. O modelo e os arquivos de teste foram refeitos e reavaliados após essa alteração.

Os dados são portugueses de variantes mistas, com muitas traduções e nomes recorrentes. Variantes próximas e subsequências menores compartilhadas ainda podem existir entre partições. Portanto os ganhos medidos se referem a esta amostra; não são promessa de qualidade equivalente em qualquer obra ou gênero.

### Exemplos inspecionados

O arquivo [exemplos-novos.json](evidencias-previsoes-contexto-02/exemplos-novos.json) preserva exemplos escolhidos fora do preparador, inclusive falhas. Na inspeção:

- `de vez ` oferece `em` e `em quando`.
- `ela abriu a ` prioriza `porta`, `janela` e `caixa`.
- `eu estou com ` oferece expressões como `dor de cabeça`.
- O exemplo do cavaleiro ainda pode sugerir `esposa` e outras continuações inadequadas para `sua es`: o modelo não deduz livremente o significado de uma cena.

Os exemplos não foram usados para acrescentar frases de treino ou regras especiais ao modelo. Os testes sintéticos de contexto usam outro arquivo de contagens, descartável e independente do corpus distribuído.

### Runtime e recursos

A execução isolada do probe com sete exemplos registrou pico de **69.016 KiB** e tempo total de **2,47 s**, incluindo inicialização, leitura fria e consultas. Isso é memória/tempo do processo de diagnóstico inteiro, não da janela completa nem uma medida de resposta visual por tecla. As consultas GTK continuam fora da thread da interface. Os tempos dos três arquivos de comparação foram obtidos em processos concorrentes e não devem ser usados como benchmark comparativo de velocidade.

A descoberta de recursos foi conferida com um diretório temporário relocável e um modelo de vocabulário distinto: `@system` encontrou e sugeriu `portabilidade` nesse modelo, em vez de usar silenciosamente o caminho de desenvolvimento. Evidência: [descoberta-recursos.json](evidencias-previsoes-contexto-02/descoberta-recursos.json). O instalador existente copia `recursos`, incluindo modelo e créditos; não foi montado um novo pacote distribuível nesta sessão.

### Integração gráfica

Projeto e diretórios XDG descartáveis, Xvfb dedicado, eventos reais de teclado/mouse, mapa físico definido para o teste. Verificações finais:

- Popup não altera o texto.
- Popup conserva foco na escrita.
- Seta e Tab inserem a sugestão selecionada.
- Aceitação é uma operação de undo separada da digitação.
- Refazer restaura previsão.
- Esc fecha sem inserir e permanece fechado.
- Não oferece substituição no meio de uma palavra.
- Clique insere sem perder seleção canônica.
- Palavra seguinte funciona mesmo sem bigrama específico.
- Popup usa a sequência de vez em quando do modelo contextual.
- Seleção dispensa popup sem substituir texto.
- Cada nível tem controle próprio.
- Escolhas aceitas persistem em SQLite fora do projeto.
- Apagar aprendizado conclui pela interface.
- Desativar previsões conserva digitação sem popup.
- Encerramento limpo.
- Texto aceito reabre exatamente como foi salvo.
- Arquivo .inde reabre íntegro após sugestões.
- Limpeza remove escolhas sem alterar o projeto.
- Sem avisos GTK inesperados; regra Compose do sistema identificada separadamente.

O arquivo salvo foi reaberto pelo CLI em outra pasta. Seu texto coincidiu com o observado na interface; integridade SQLite `ok` e nenhuma violação de chaves estrangeiras. As escolhas aceitas apareceram no SQLite separado de aprendizado e foram removidas pela interface sem alterar o projeto.

Evidências: [resultado final](evidencias-previsoes-contexto-02/gtk-final-confirmado/resultado.json), [execução](evidencias-previsoes-contexto-02/gtk-final-confirmado/execucao.log), [expressão no popup](evidencias-previsoes-contexto-02/gtk-final-confirmado/05-contexto-portugues.png) e [preferências](evidencias-previsoes-contexto-02/gtk-final-confirmado/04-preferencias.png).

O GTK emitiu **885 avisos `Can't handle >16bit keyvals` ao ler regras Compose no arranque. O arquivo exato de origem não foi determinado. O diagnóstico corresponde ao [parser Compose do GTK](https://sources.debian.org/src/gtk4/4.18.6%2Bds-2/gtk/gtkcomposetable.c/). Três tentativas sob `fatal-warnings` foram interrompidas antes da Biblioteca, e mudar keymap/arquivo Compose não resolveu. A execução final manteve erros críticos fatais, limite de tamanho do log e recusa de qualquer outro aviso GTK; permitiu apenas esse diagnóstico identificado. O aplicativo encerrou normalmente com código zero. Não se afirma log vazio ou validação de todos os motores IME.

### Reprodução

```sh
python3 -m unittest discover -s tests/project_file -p test_prediction_model.py -v
build-nativo/inde_text_prediction_tests
build-nativo/inde_text_prediction_probe recursos/previsao/pt-context-v1.lm dados/previsao-contexto-02/heldout.tsv
xvfb-run -a -s '-screen 0 1600x1100x24 -nolisten tcp' dbus-run-session -- \
  python3 tests/project_file/test_native_text_prediction.py /tmp/inde-prev02-novo
```

O diretório gráfico deve ser novo. A origem do modelo e os comandos de reconstrução estão em [PREVISOES-CONTEXTO-02.md](../arquitetura/PREVISOES-CONTEXTO-02.md). O workflow P5 recebeu os caminhos de recursos/preparador, o probe, os testes do modelo e o teste gráfico atualizado; não foi executado remotamente nesta sessão.

## Levantamento de entidades, tempo e dicionário pessoal

**Levantamento concluído, implementação dos três provedores ainda não realizada.** O inventário confronta os tipos e serviços efetivamente compilados, identifica limites de paginação e formato, armazenamento pessoal, origem/UUIDs e invalidação de resultados.

O dicionário pessoal já fornece snapshot efetivo, mas falta injetá-lo no editor, preservar a grafia e integrar alterações. Entidades e aliases já existem; faltam coleta consistente, contexto de obra/projeto, nomes compostos e isolamento das frequências. Calendários expõem meses, dias e unidades; faltam índice e prioridade por calendário/eixo/revisão. Não foi encontrado um cadastro autônomo de eras nesse modelo.

Documento e proposta por cortes: [LEVANTAMENTO-PREVISOES-VOCABULARIO-INDE.md](../arquitetura/LEVANTAMENTO-PREVISOES-VOCABULARIO-INDE.md).

## Limites restantes

Aceite humano, sessão prolongada, manuscritos grandes e diferentes IMEs/layouts não foram validados globalmente. A qualidade contextual permanece estatística, o corpus mistura variantes e a integração com os três vocabulários autorais é uma proposta para próximas etapas. Nenhum schema foi migrado; a leitura dos dados gerais e a aceitação textual continuam independentes do cadastro narrativo.
