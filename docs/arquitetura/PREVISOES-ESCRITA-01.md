# Previsões de escrita — PREV-01

**Atualização:** dados e classificação foram evoluídos em [PREV-02](PREVISOES-CONTEXTO-02.md). O conteúdo abaixo registra a primeira entrega; consulte PREV-02 para o modelo atualmente distribuído.

Implementação local no editor GTK4 da branch de trabalho `feature/inde-p5-single-file`, sobre a folha compartilhada de OBJ-01. Requisito de origem: chat “Corretor preditivo no computador”, de 16/12/2026; integração conforme o editor desenvolvido em “Auditar e corrigir fundação OBJ-01”.

## Uso

Na especialidade **Texto**, abra **Edição → Previsões…**. O comando **Previsões de escrita…** também está na busca de comandos. O recurso vem habilitado. Durante uma pausa de digitação de 220 ms, um popup acompanha o cursor do parágrafo ativo e mostra até seis sugestões, identificadas por tipo.

- **↑/↓** escolhem sem tirar o foco do texto; **Tab** aceita; **Esc** dispensa.
- Clicar em uma sugestão também a aceita. Enter continua sendo a operação normal de parágrafo/seção.
- Continuar digitando invalida a lista anterior e solicita outra após a pausa.
- A sugestão aceita entra no histórico de texto como uma operação própria, com desfazer/refazer e salvamento normais no `.inde`.
- O popup não aparece com seleção, composição IME, formulário de objeto pendente, no meio de uma palavra nem sob um perfil de visibilidade parcial. O último limite evita usar texto oculto como contexto.

Há controles separados para habilitação geral, completar palavras, correção, próxima palavra, expressões, classificação pelo contexto aprendido e aprendizado. As preferências ficam em `interface.ini`, grupo `writing-prediction`, no diretório de configuração do INDE.

## Fontes e alcance

O motor interno `text_prediction` oferece consulta e aprendizado sem depender da interface GTK. Nesta primeira entrega ele combina:

1. Frequências e bigramas, com recuo às frequências gerais quando não há contexto conhecido, do modelo de contagens `/usr/share/onboard/models/pt_BR.lm`, quando instalado pelo sistema. É o formato de contagens do Onboard, não um leitor genérico de arquivos ARPA de probabilidades logarítmicas.
2. Busca por prefixo em vetor lexical ordenado. Sem o modelo Onboard, usa as entradas literais de `/usr/share/hunspell/pt_BR.dic`, retirando as flags; não expande as flexões do `.aff`.
3. Correções pelo `EnchantSpellingProvider` já existente no INDE, quando o provedor pt_BR está disponível.
4. Frequências das escolhas aceitas e suas combinações com até três palavras anteriores, em SQLite local.

As expressões combinam até duas palavras sugeridas. A classificação contextual usa estatísticas; não gera parágrafos, não compreende a cena e não promete correção gramatical. O modelo Onboard instalado tem vocabulário muito maior que sua cobertura de bigramas; a qualidade das próximas palavras e expressões varia. Presage, MARISA e KenLM continuam possíveis provedores futuros, sem serem dependências desta entrega.

Não há acesso aos cadastros de entidades, às seções narrativas como fonte de sugestões, ao futuro dicionário semântico nem a serviços de rede. Classes gramaticais, flexões detalhadas, acepções e aprendizado por rejeições não fazem parte de PREV-01.

## Aprendizado

Só a escolha explícita aceita alimenta `writing-prediction.sqlite3`, em `$XDG_DATA_HOME/inde` (por padrão `~/.local/share/inde`). Não há varredura do projeto, importação automática do manuscrito ou armazenamento de frases inteiras. O banco contém as palavras aceitas, seu contexto de até três palavras e contagens; arquivo com permissão `0600`, limite de 50 mil combinações e contagens saturadas.

Desabilitar aprendizado impede novas escolhas de alimentá-lo e retira suas preferências da classificação. **Apagar aprendizado de previsões deste computador** remove as combinações existentes. O banco é separado do projeto e não acompanha cópias/exportações do `.inde`. A preferência é geral para o perfil do aplicativo; escolhas aceitas podem influenciar outras obras nesse computador.

## Integração e invariantes

Cada `ObjectTextProjection` possui um controlador de popup e compartilha o mesmo motor. Consulta, carga das fontes, correção e SQLite executam fora da thread GTK. A interface consulta uma janela de até 512 caracteres antes do cursor, nunca o documento inteiro. Há no máximo uma consulta em andamento por controlador; resultados antigos são descartados.

O recibo de consulta inclui documento, época, revisão, intervalo do parágrafo e cursor. Antes de mostrar e aceitar uma lista, o controlador verifica foco, seleção, disponibilidade e recibo. A aceitação traduz offsets Unicode locais para offsets do buffer autoritativo e usa `application::replace_selection` + `apply_edit_transaction`; não edita diretamente o buffer da projeção. As mesmas regras conservam formatação, parágrafos, âncoras e histórico.

O popup é ancorado na caixa comum que contém a projeção; não é filho GTK do `TextView`, cuja desmontagem exige filhos de texto ancorados. `ObjectTextProjection` desmonta o controlador antes de liberar seus sinais e marcas. Desfocar, ocultar, iniciar preedit ou mover a seleção dispensa resultados pendentes. O popup não intercepta combinações com Ctrl, Shift, Alt ou Super.

## Dependências e portabilidade

Não foram incorporados código ou arquivos de modelos de terceiros. São usados recursos já instalados no sistema. Em instalações Linux sem esses dados, o painel informa as fontes ausentes; o editor continua funcionando. Para ter a mesma base lexical desta máquina, instale `onboard-data`, `hunspell-pt-br` e o provedor Enchant/Hunspell apropriado à distribuição.

Distribuir modelos junto de um futuro instalador exige registrar sua proveniência e licenças. Esta entrega não altera empacotamento nem instala pacotes no computador.

## Verificação

- `cmake --build build-nativo --target inde inde_text_prediction_tests inde_object_text_projection_tests --parallel 2`
- `build-nativo/inde_text_prediction_tests`
- `xvfb-run -a build-nativo/inde_object_text_projection_tests`
- `xvfb-run -a -s '-screen 0 1600x1100x24' python3 tests/project_file/test_native_text_prediction.py /tmp/inde-prediction-gui-UNICO`

O teste gráfico cria um projeto descartável e isola os diretórios XDG. Digita e aceita sugestões por eventos X11, verifica o histórico e reabre o arquivo salvo. Os resultados desta execução estão em `docs/validacao/VALIDACAO-PREVISOES-ESCRITA-01.md`.
