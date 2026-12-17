# PREV-02 — previsão contextual de português offline

Implementado em 16/12/2026 sobre PREV-01, na cópia `obj01-audit`. O popup, as transações do editor e o formato `.inde` continuam com seus contratos. Esta etapa melhora dados, classificação e construção de expressões; a conexão com cadastros e dicionários pessoais foi levantada em documento próprio, sem ativá-la.

## Comportamento

O motor considera até **quatro palavras anteriores** para prever a seguinte: sequências de até cinco palavras. A opção **Considerar até quatro palavras anteriores nas previsões** controla tanto o contexto do modelo quanto o aprendido. Quando desativada, a consulta fica limitada à última palavra. Pontuação de fim de frase e `;`/`:` encerram o contexto; termos com hífen e apóstrofo internos permanecem uma palavra. Offsets continuam contando caracteres Unicode.

As sugestões aceitas continuam entrando no histórico como uma operação própria. O aprendizado pessoal permanece local e opcional, com a mesma tabela SQLite: combinações antigas de até três palavras continuam válidas, e novas escolhas podem registrar até quatro. Não há migração de schema ou leitura automática de manuscritos para treinamento.

## Classificação

O algoritmo antigo usava pontuações fixas para fontes, apenas o último termo do modelo e uma extensão gulosa por bigrama. Agora:

1. Reúne candidatos das frequências gerais, do prefixo e dos contextos disponíveis de uma a quatro palavras.
2. Combina distribuições de contagens, com desconto para contextos com pouca evidência e recuo às distribuições menores. Os números são escores de um modelo podado; não representam probabilidades linguísticas calibradas.
3. Limita o peso de escolhas pessoais, especialmente as preferências globais: uma escolha isolada não recebe um bônus fixo capaz de dominar qualquer frase.
4. Explora um conjunto limitado de continuações de duas ou três palavras. Cada passo volta a consultar o contexto inteiro disponível, em vez de concatenar o bigrama global mais frequente.
5. Exige suporte e associação acima da frequência geral para estender expressões; um marcador de fim de segmento pode interromper a extensão. A busca tem limites de raízes, ramos, profundidade e resultados.

A classificação permanece estatística. Não executa análise sintática completa, não conhece a cena e não garante concordância ou sentido. Em contexto inédito, o recuo ainda pode produzir opções inadequadas. O exemplo de teste do cavaleiro continua expondo esse limite; a avaliação registra também os casos ruins.

## Modelo distribuído

`recursos/previsao/pt-context-v1.lm` contém contagens derivadas do export público português do **Tatoeba**, snapshot de 12/12/2026. O modelo foi construído com 3,21 milhões de palavras de treino, com até 225 mil sequências retidas, e ocupa cerca de 3,85 MB. Os números e hashes exatos estão em `recursos/previsao/manifest.json`.

O corpus reúne variantes brasileiras e europeias, frases traduzidas e nomes recorrentes. Não é exclusivamente pt-BR nem uma amostra representativa de literatura. O Enchant pt_BR continua sendo a fonte de correções ortográficas.

O Tatoeba publica o export geral sob **CC BY 2.0 FR**; a parcela CC0 é separada e não foi confundida com o export geral. Referências oficiais: [downloads e termos](https://tatoeba.org/en/downloads), [arquivos de português](https://downloads.tatoeba.org/exports/per_language/por/). Créditos, licença e alterações acompanham o modelo em `NOTICE.md` e `CONTRIBUTORS.txt`; a licença do código original do INDE não substitui os termos destes dados.

A aplicação procura o modelo nos recursos configurados pelo launcher e na localização instalada relativa ao executável. A compilação local possui caminho de desenvolvimento. Sem o recurso, conserva os fallbacks Onboard/Hunspell de PREV-01. O runtime não faz downloads. A instalação já copia a pasta `recursos`; os créditos acompanham o modelo no pacote.

## Preparação e reprodução

Ferramenta: `scripts/manutencao/preparar-modelo-previsao.py`, apenas Python padrão, sem acesso à rede. Os dois arquivos originais foram preservados em `fontes/previsao-tatoeba-20261212/`. O runtime não precisa deles.

```sh
python3 scripts/manutencao/preparar-modelo-previsao.py \
  --sentences fontes/previsao-tatoeba-20261212/por_sentences.tsv.bz2 \
  --credits fontes/previsao-tatoeba-20261212/por_sentences_detailed.tsv.bz2 \
  --output recursos/previsao \
  --evaluation dados/previsao-contexto-02
```

A preparação normaliza Unicode, remove frases repetidas, separa pontuação, preserva apóstrofos/hífens internos e conta sequências. Há limites por ordem, frequência mínima e no máximo 16 sucessores por contexto. Os hashes da origem, autoria, modelo e teste ficam no manifesto.

A separação treino/teste usa hash do segmento inteiro tokenizado, após normalização e deduplicação: aproximadamente 95% para treino e 5% reservadas. Frases/orações que só diferem em pontuação ou espaços são unificadas antes dessa divisão. A avaliação escolhe 20 mil posições de maneira determinística entre as frases reservadas, incluindo palavras fora do vocabulário. Sequências completas de tokens idênticas não aparecem nas duas partições; traduções parecidas, nomes recorrentes e trechos menores compartilhados ainda podem ocorrer. As métricas devem ser lidas com essa limitação.

## Verificação

- `inde_text_prediction_tests`: casos de cinco palavras, desambiguação com as mesmas duas palavras finais, contexto desativado, expressão dependente da frase, marcador de término, efeito limitado de um aceite global, Unicode, pontuação e regressões PREV-01.
- `test_prediction_model.py`: integridade, limites, metadados de licença/créditos e contrato Unicode do preparador.
- `inde_text_prediction_probe`: avaliação reproduzível de contextos TSV, com métricas e amostras opcionais; `@system` testa a descoberta do modelo pelos recursos do aplicativo.
- `test_native_text_prediction.py`: teclado, mouse, histórico, persistência, limpeza e expressão contextual na folha real.

Resultados e limites da execução: [VALIDACAO-PREVISOES-CONTEXTO-02.md](../validacao/VALIDACAO-PREVISOES-CONTEXTO-02.md).
