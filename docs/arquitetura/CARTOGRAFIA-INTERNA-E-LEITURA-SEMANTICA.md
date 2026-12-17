# Bases cartográficas internas e leitura semântica nativa

## Cartografia incluída no INDE

Os seis conjuntos reais ficam em `recursos/cartografia-referencia/mapas/tiny-world-*`, junto do catálogo versionado. São recursos obrigatórios da aplicação e da instalação. O CMake confere o catálogo e a presença dos blocos ao configurar e instalar. O montador de distribuição inclui o diretório completo. Cada manifesto original continua fixado pelo SHA-256 do catálogo; cada bloco lido pelo atlas é conferido antes de ser decodificado. `scripts/manutencao/verificar-cartografia-interna.py --completo` confere os 8.091 arquivos de execução, totalizando 1.177.218.827 bytes, além da preservação de manifestos, licenças e documentação de origem.

O atlas resolve `mapas/` relativamente aos recursos do INDE. A preferência antiga `source_root` não seleciona mais o acervo, e a variável de raiz externa de modelos não participa do uso normal. O seletor Localizar acervo real foi retirado. Preferências continuam guardando somente câmera e camadas. Uma base ausente é uma instalação incompleta, com indicação de reinstalação; não abre um fluxo para adquirir um pacote opcional.

Os mapas não são copiados para cada Projeto nem enviados ao site literário. O hash do motor de publicação considera os recursos que o Site usa e exclui a cartografia: incorporar bases de mapas não deve fazer cada preparação de Site reler mais de um gigabyte de dados independentes. O teste de portabilidade da ferramenta Python de publicação também transporta apenas seus recursos pertinentes. A instalação do INDE conserva as bases completas.

Fronteiras administrativas, ecorregiões, isolinhas, localidades e redes hidrográficas mantêm as limitações e atribuições registradas no catálogo e nos documentos originais. Incorporar o acervo não transforma as fontes em levantamentos atualizados ou em dados cadastrais. Recortes autorais continuam passando pela criação explícita de regiões no Projeto.

## Contratos semânticos diferentes

O editor Python original exporta HTML com `data-role`, `data-speaker`, `data-thinker`, `data-pov-character`, campos complementares e registros `story-entities`/`story-glossary`. O INDE atual armazena texto e anotações tipadas separadamente, com identidades, escopo, campos, âncoras Unicode e estado de resolução. O publicador traduz essas declarações para o HTML público; o autor não precisa produzir HTML manualmente ou usar o editor antigo.

Antes desta entrega, a geração nativa aceitava fala/pensamento com somente seu responsável e uma perspectiva única de Documento com combinações limitadas. Campos adicionais de diálogo, perspectivas locais, várias classes semânticas e relações provocavam recusa. Havia auxílios no leitor, mas a passagem do modelo atual era incompleta.

| Modelo atual do INDE | HTML público / uso no leitor |
| --- | --- |
| Diálogo: speaker, addressees, medium, acts, interaction | `data-role="dialogue"`, speaker/addressee/medium/speech-act/interaction-role; identificação opcional da fala e interlocução |
| Pensamento: thinker, form, kinds | thinker/thought-form/thought-type; identificação do pensador e da forma |
| Narração: kind | narration/narration-type; identificação opcional do modo |
| Descrição: targets, aspects | description/target/description-aspect; modo de descrição e consulta das entidades escolhidas |
| Ocorrência de entidade: target | entity-mention/target; ficha pública de personagem, lugar ou outro tipo explicitamente selecionado |
| Perspectiva de Documento e intervalo | pov-scope/person/type/character/focalization; contexto local, retorno ao Documento e indicação de declarações locais sobrepostas |
| Relações response-to, reference e callback | Destinos por identidade pública; botões opcionais para ir à fala ou passagem referenciada |
| Notas editoriais, sugestões, pareceres, pistas, antecipações, contextos temporais e associações de planejamento | Mantidos privados, sem atributos ocultos no HTML público; a preparação informa a omissão |

Notas de perspectiva e de ocorrência não são publicadas. Tempos/datas internos não são convertidos automaticamente em cronologia para o leitor. Tipos ou campos desconhecidos, versões incompatíveis, identidades públicas ausentes e âncoras ambíguas continuam recusando a geração. Não se atribui uma personagem por proximidade no texto nem se inferem respostas, relações ou ponto de vista.

O renderizador divide o texto nos limites das marcações e da formatação, permitindo sobreposição e travessia de parágrafos sem duplicar palavras, perder texto ou emitir IDs HTML repetidos. A identidade em `data-text-id` pode reaparecer nos fragmentos da mesma marcação; o destino HTML é emitido uma única vez. Os auxílios deduplicam por identidade, e a contagem de palavras é independente dessas divisões.

## Seleção pública e experiência de leitura

A Edição agora permite escolher entidades de tipos diferentes, exibindo o tipo e avisando que nome e descrição serão públicos. Personagens continuam no catálogo de personagens; os demais itens entram no registro público de entidades. Uma referência sem entidade selecionada exige revisar a Edição, em vez de publicar automaticamente informações do Projeto.

No leitor, Auxílios de leitura permite ativar separadamente locutores/pensamentos, ponto de vista, entidades, relações e identificação de narração/descrição. As opções são locais ao navegador e começam desligadas. A ficha usa diálogo acessível, fecha com Escape e devolve foco; os botões de relação deslocam a leitura e focam o trecho de destino. Perspectivas sobrepostas são apresentadas como ambiguidade, sem escolher uma como verdade.

Os aliases antigos de locutor, pensador e POV continuam aceitos. Registros de entidades e glossário do protótipo continuam sendo usados pelos recursos de leitura existentes. A comparação não afirma que todos os papéis HTML do protótipo são tipos atuais do editor: títulos, citações, termos estrangeiros e outros papéis sem equivalência canônica continuam sujeitos às regras de autoria/importação correspondentes.

O HTML autocontido para download incorpora o mesmo runtime semântico e os dados públicos de entidades. Não depende de requisições externas para esses auxílios. A versão linear conserva as marcações e o texto; sua proposta continua sendo leitura linear simples.
