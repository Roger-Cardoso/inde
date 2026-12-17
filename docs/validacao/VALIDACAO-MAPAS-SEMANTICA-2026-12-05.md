# Validação focal — mapas internos e leitura semântica

Data 2026-12-05. Checkout `obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Alterações anteriores preservadas; sem commit ou publicação real nesta tarefa. Rodada global adiada. Evidências em `evidencias-mapas-semantica-2026-12-05/`.

## Mapas reais incorporados

Os seis conjuntos já existentes em `/home/roger/Documents/Projects/mapa` foram incorporados fisicamente em `recursos/cartografia-referencia/mapas`. Não houve download nem transformação geométrica adicional. Foram preservados os manifestos originais, recursos de execução, documentação de origem e licenças. O catálogo deixou de conter o caminho do computador e passou a declarar `bundled_required` e a raiz relativa `mapas`.

Conferência completa: 8.091 arquivos de execução e 1.177.218.827 bytes. Os SHA-256 de todos esses arquivos coincidiram com os manifestos; os hashes dos seis manifestos coincidiram com o catálogo. Configuração e instalação do CMake recusam uma base obrigatória incompleta. O ensaio de instalação incompleta foi recusado sem oferecer fallback externo.

O teste nativo abriu as bases internas, carregou e renderizou separadamente fronteiras, biomas, profundidades, localidades, relevo e hidrografia. Cada camada produziu geometrias temáticas reais, com capturas PNG e contagens em `atlas-dados/resultado-dados.json`. As contagens representam registros dos blocos carregados, não uma contagem de objetos visíveis na tela ou uma nova auditoria de precisão geográfica.

O teste GTK abriu o atlas com perfil isolado e uma preferência antiga apontando `/acervo/externo/ausente`. As seis camadas carregaram pelo caminho interno, o recorte pôde ser preparado e o seletor externo não apareceu. `G_DEBUG=fatal-criticals`, sem Gtk-CRITICAL. O teste de CSV/atlas anterior foi atualizado para conferir a abertura interna; o diálogo de acervo deixou de ser uma operação do produto.

## Comparação com o protótipo semântico

Foram lidos o exportador e o schema do editor Python em `/home/roger/Documents/Projects/editor_semantico`, além da integração do protótipo UniLit. Os arquivos foram preservados; caminhos e hashes constam em `referencias-prototipo.json`. A comparação foi de código/contrato, sem afirmar um passe gráfico no editor Python.

O protótipo exporta atributos HTML. O editor atual guarda declarações tipadas, identidades e âncoras Unicode separadas do texto. A tradução nativa anterior aceitava fala/pensamento básicos e perspectiva de Documento limitada, mas recusava campos de interlocução, perspectiva local, classes como descrição e relações. A existência do leitor HTML e de alguns auxílios não equivalia à cobertura do modelo atual.

A implementação traduz os tipos públicos atuais de narração, descrição, diálogo, pensamento, perspectiva e ocorrência de entidade, além de relações explícitas de resposta, referência e retomada. A Edição passou a permitir entidades selecionadas de outros tipos, incluindo lugares. O leitor usa essas declarações em auxílios opcionais, com consulta de fichas, destinos navegáveis e perspectiva local. Sobreposições locais são apresentadas como ambiguidade; ao deixar a região local, volta a perspectiva de Documento.

Notas editoriais, sugestões, pareceres, pistas/antecipações e contextos/associações de planejamento permanecem privados. Campos de nota e metadados temporais não são exportados como atributos ocultos. Tipos desconhecidos, âncoras ambíguas e entidades não selecionadas recusam a geração. A versão linear mantém o texto e suas marcações; o leitor autocontido incorpora o runtime dos auxílios sem requisições externas. O [contrato](../arquitetura/CARTOGRAFIA-INTERNA-E-LEITURA-SEMANTICA.md) detalha equivalências e limites.

## Verificações semânticas

Uma obra fictícia foi criada pelo serviço nativo, com duas personagens, um lugar, diálogo com interlocutor/meio/ato/interação, pensamento, narração, descrição, ocorrência, perspectiva de Documento, perspectivas locais e sobrepostas e três relações. Incluiu notas privadas e pistas com sentinelas para detectar vazamento. O Projeto foi salvo e reaberto antes de preparar o segundo retrato.

Quatorze verificações de modelo/geração passaram: atributos públicos, tipos de entidades, destinos, IDs HTML únicos, reabertura, entrada compatível Python, ausência das sentinelas privadas, recusa sem saída parcial para entidade ausente/âncora ambígua/tipo desconhecido e contagem de palavras independente das divisões semânticas. A contagem da obra fictícia foi 276 palavras, igual ao texto nativo. Resultados em `semantica-02/resultado-modelo.json`.

Quinze percursos no Chrome real passaram para leitura, ativação dos auxílios, fala, pensamento, ficha de lugar, Escape/foco, relações, narração/descrição, perspectiva sobreposta, focalização externa sem personagem, retorno à perspectiva do Documento, preferências persistidas, celular, leitor autocontido e aliases do editor Python. Não houve exceções de página ou recursos indisponíveis na rodada final. `semantica-02/resultado-browser.json` e capturas em `semantica-02/browser/`.

A primeira tentativa encontrou atraso no evento de devolução de foco do diálogo e falha na escolha do trecho local durante a rolagem. O roteiro passou a aguardar o evento de foco; a implementação de perspectiva passou a consultar os retângulos do trecho visível e sua cadeia de declarações. A tentativa inicial foi conservada como evidência, e a repetição terminou aprovada.

Quarenta regressões existentes de publicação, catálogo, composição por objetos e comic passaram em 32,644 s. A primeira tentativa expôs uma consequência de incorporar os mapas: o hash do motor web e o teste de cópia da ferramenta Python percorriam recursos cartográficos que não usam. A revisão do motor passou a excluir a cartografia, e a cópia de teste passou a levar somente recursos pertinentes ao publicador. A distribuição do INDE conserva os mapas completos.

## Distribuição e demonstração

Candidato: `build-nativo/distribuicao/INDE-linux-x86_64-mapas-semantica-20261205.tar.gz`. SHA-256 `5a7734eb6a88c3d612e96624e844cc3bc6f5050646ffd9884eaf8b6655e9c1f1`; 8291 arquivos no manifesto, aproximadamente 651 MiB compactados. O recibo, os hashes e o resultado do pacote instalado são registrados nas evidências. A primeira tentativa do gate de instalação excedeu o limite antigo de 60 s com as bases novas; o limite da instalação foi ajustado para 180 s. A repetição passou: integração desktop em 3,51 s, instalação completa em 92,54 s, total 96,06 s. Não foi removida nenhuma conferência.

Demo: `python3 scripts/demos/abrir-leitura-semantica.py --site`. Sem `--site`, abre o `.inde` fictício para editar e preparar; `--preparar` foi conferido sem abrir janelas. Não usa Projetos autorais ou serviços reais. As demos de autoria cartográfica também usam os recursos internos.

A conferência do pacote extraído passou: 8.291 arquivos com hashes iguais ao manifesto; as seis camadas reais foram carregadas dos recursos instalados pelo mesmo motor de atlas usado no teste nativo. O gerador instalado produziu as marcações, relações e perspectivas locais da Obra fictícia, sem sentinelas privadas. Execução com HOME privado, fora do checkout, somente zip no PATH, sem raiz de mapas externa ou acesso remoto. O atlas de dados foi exercitado por um helper de teste ligado ao motor; a interface GTK foi conferida separadamente no build. Os binários do aplicativo e do publicador extraídos coincidiram com os do build. Resultado: `installed/resultado.json`.

O pacote completo é maior devido à inclusão obrigatória das bases. Mapas não entram no `.inde` de cada Projeto nem no ZIP público do Site. Não houve escrita em GitHub/Cloudflare reais, alteração de credenciais ou trabalho autoral. Aceite humano, outro sistema/computador e rodada global continuam pendentes.
