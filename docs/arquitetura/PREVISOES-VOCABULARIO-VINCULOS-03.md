# PREV-03 — vocabulário offline e vínculos navegáveis

Implementação local de 16/12/2026. Continua o [PREV-02](PREVISOES-CONTEXTO-02.md) e executa os três primeiros cortes do [levantamento de vocabulário](LEVANTAMENTO-PREVISOES-VOCABULARIO-INDE.md). Não altera o schema dos projetos.

## Uso na escrita

Em **Texto → Previsões…**, há controles separados para dicionários pessoais, nomes/apelidos e termos temporais. O popup identifica a origem; seu tooltip identifica o dicionário, a entidade ou o calendário. **↑/↓** escolhem, **Tab** ou clique aceitam e **Esc** dispensa. A aceitação conserva a operação única de desfazer/refazer do editor canônico.

| Fonte | Conteúdo oferecido | Escopo |
| --- | --- | --- |
| Dicionário pessoal | Palavras dos dicionários pessoais habilitados, conservando acentos, hífens e maiúsculas internas | Perfil deste computador, conforme o cadastro existente do INDE |
| Entidades | Nomes canônicos e todos os nomes alternativos cadastrados | Projeto aberto |
| Tempo | Nomes de calendários, meses, dias da semana, unidades no singular/plural, símbolos com pelo menos dois caracteres, eixos, marcos e referências temporais nomeadas | Projeto aberto |
| Aprendizado | Palavras e combinações gerais aceitas pelo usuário | UUID do projeto; armazenamento local fora do `.inde` |

Digitar `Dom Va` pode completar `Dom Vareon` substituindo o prefixo composto inteiro, sem produzir `Dom Dom Vareon`. A grafia cadastrada prevalece; um prefixo todo em maiúsculas solicita a versão em maiúsculas. Palavras completas conhecidas das fontes habilitadas deixam de gerar sugestões de correção ortográfica indevidas. O limite do prefixo foi alinhado aos 80 caracteres do dicionário pessoal. As completações também funcionam depois de aspas e parênteses.

Aceitar uma sugestão insere texto. Não cria associação semântica ou data. As fontes cadastradas não entram no aprendizado estatístico, de modo que remover um nome ou desativar um dicionário retira sua contribuição sem deixar uma cópia aprendida. Uma palavra comum pode continuar aparecendo pelo modelo geral.

## Separação dos dados

Entidades, aliases e termos temporais são lidos somente do banco do projeto ativo, com filtro pelo UUID e conferência independente da identidade do banco. Não há índice global desses cadastros. Um snapshot de outro projeto é recusado pelo motor. As escolhas gerais passam a usar `choices_scoped(scope,context,word,n)`, também por UUID; consultas sem UUID não leem nem gravam aprendizado.

As contagens antigas de `choices`, sem informação do projeto de origem, são preservadas mas não são usadas. A ação explícita **Apagar aprendizado de previsões deste computador** remove as contagens antigas e as de todos os projetos. Nenhuma migração tenta adivinhar a origem de dados antigos.

O dicionário pessoal continua sendo o cadastro compartilhado do perfil (`$XDG_CONFIG_HOME/inde/dictionaries.json`), já utilizado pela revisão textual. Não se copiam automaticamente palavras de projetos para esse cadastro. A preferência explicita “deste computador”. Um dicionário pessoal exclusivo por projeto exigiria um novo contrato de cadastro e armazenamento; esta entrega preserva o contrato existente.

## Leitura e atualização

`personal_dictionary_provider` copia entradas habilitadas quando o snapshot da revisão muda; o worker recebe somente dados imutáveis. O índice do projeto é construído no worker por consultas em lote, em conexão SQLite somente leitura e transação consistente. Não chama serviços GTK no worker nem faz consultas por entidade a cada tecla.

O cache pertence à instância da Escrita e considera UUID, banco, assinatura de banco/WAL, geração do dicionário e fontes habilitadas. Uma alteração durante a coleta invalida a resposta. O recibo de aceitação inclui também documento, época de edição, revisão, intervalo e cursor. Enquanto a lista está visível, mudanças de snapshot provocam atualização; a aceitação confere o recibo novamente.

As entradas são ordenadas por chave NFC/casefold. A busca usa limites binários por prefixo e examina no máximo 256 entradas por sufixo, com seis resultados no popup. A coleta tem teto de 100 mil entradas com aviso de vocabulário parcial; não fica limitada às 100 entidades do limite padrão da API. Calendários são decodificados pelo codec existente, incluindo a conferência de hash. Falhas na fonte não bloqueiam a digitação nem o modelo geral.

## Links no texto e tooltips

Trechos com vínculos explícitos a entidades recebem um sublinhado derivado e cursor de link. **Ctrl+clique** abre a ficha no Planejamento. Pelo teclado, posicione o cursor no trecho e use **Alt+Enter**, também disponível na busca de comandos como **Abrir elemento vinculado no Planejamento…**. O botão **Voltar à escrita** restaura o contexto de origem.

O tooltip mostra o nome atual da ficha, nome alternativo escolhido quando houver, tipo do elemento, papel do vínculo, resumo e nota do vínculo. Mantém os detalhes semânticos e o contexto narrativo já existentes. Se houver várias entidades no mesmo trecho, a abertura apresenta uma escolha explícita de fichas.

A resolução considera campos de entidade de anotações de intervalo ativas com âncora resolvida e as referências explícitas legadas. Anotações arquivadas, âncoras ambíguas e texto que apenas coincide com um nome não viram links. A navegação revalida documento, vínculo e existência da entidade antes de abrir. O sublinhado não integra as marcas de formatação autorais e não é persistido como estilo no documento.

## Limites desta entrega

O contexto lexical de entidades e tempo é o projeto inteiro. Ainda não há prioridade por obra, personagem presente na cena, calendário vigente ou adoção temporal. A origem mostrada evita afirmar vigência. Não há geração de todas as datas, flexões inventadas, resolução automática de homônimos ou novos vínculos ao aceitar uma previsão. Links de abertura são para fichas de entidades; um campo de data não se transforma em link de entidade.

As dependências continuam sendo as do aplicativo: SQLite, GTK e revisão ortográfica local. A operação não requer rede, serviço de IA ou download de modelo durante a escrita. O modelo geral em português distribuído no PREV-02 permanece o mesmo.

## Fontes e reprodução

Implementação: `cpp/text_prediction_vocabulary.*`, `cpp/text_prediction.*`, `cpp/text_prediction_popup.*`, `cpp/writing_prediction_vocabulary.cpp`, `cpp/text_entity_links.*`, `cpp/writing_entity_links.cpp`, `cpp/writing_semantic_hover.cpp`, `cpp/writing_object_integration.cpp` e gerador `cpp/integrar_editor_visual.py`.

Testes: `cpp/text_prediction_vocabulary_tests.cpp` e `tests/project_file/test_native_prediction_vocabulary_links.py`. A integração CI foi acrescentada ao workflow P5; sua execução remota não faz parte da validação local. Resultados e evidências ficam no [registro de validação](../validacao/VALIDACAO-PREVISOES-VOCABULARIO-VINCULOS-03.md).
