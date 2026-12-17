# Fronteiras internas — primeira versão mundial

Camada independente de Leaflet para limites administrativos internos, gerada em 3 de novembro de 2026 a partir do catálogo **geoBoundaries gbOpen**.

## Conteúdo efetivo

| Nível | Países/territórios com dados | Unidades na geometria | Arcos compartilhados | Dados JS |
|---|---:|---:|---:|---:|
| ADM1 | 198 | 3.235 | 6.441 | 19.625.588 bytes |
| ADM2 | 180 | 49.305 | 135.420 | 106.028.388 bytes |

São 378 conjuntos por país e nível, totalizando 125.653.976 bytes antes de compactar o pacote. Cada conjunto é carregado quando seu envelope cruza a área visível: ADM1 a partir do zoom 4 e ADM2 a partir do zoom 7. O cache da aplicação conserva até seis conjuntos; isso não é limite de memória total do navegador.

**ADM2 não significa município em todos os países.** No Brasil, esta fonte oferece municípios; em outros países podem ser departamentos, condados, prefeituras ou outra divisão. Não há promessa de fronteiras de todas as cidades do planeta. Níveis locais ADM3/ADM4 não foram acrescentados nesta versão. Município e mancha urbana também são conceitos distintos.

## Uso local

```bash
cd tiny-world-boundaries
python3 -m http.server 8000
```

Abra `http://localhost:8000`. Ative/desative os níveis e clique perto de um limite para ver as unidades vizinhas, o tipo administrativo e o ano informado pela fonte. A página inclui Leaflet e uma cópia do mapa base original; não exige internet.

## Integrar ao mapa existente

Após carregar Leaflet e seu mapa TinyWorld, adicione:

```html
<script src="tiny-world-boundaries/dist/manifest.js"></script>
<script src="tiny-world-boundaries/topo-layer.js"></script>
<script>
  map.createPane('adminPane');
  map.getPane('adminPane').style.zIndex = 260;
  const limites = new L.GridLayer.TinyBoundaries({
    pane: 'adminPane', opacity: 0.8,
    showADM1: true, showADM2: true
  }).addTo(map);
</script>
```

Para evitar contornos estaduais duplicados, o demo desliga os estados antigos do mapa base com `render: {state_borders: {options: {minZoom: 99}}}`. A camada nova não substitui os países/costas do TinyWorld.

`combined.html` reúne todos os pacotes: `tiny-world-expanded`, `tiny-world-relief`, `tiny-world-hydro`, `tiny-world-boundaries`, `tiny-world-biomes` e `tiny-world-depths` devem estar em pastas irmãs. Sirva a pasta que contém as seis e abra `tiny-world-boundaries/combined.html`. O controle de camadas permite ligar relevo, hidrografia e profundidades quando desejado.

## Qualidade e limites encontrados

Os arcos do TopoJSON nativo são preservados, sem simplificação geométrica adicional nesta camada. Um arco compartilhado é armazenado e desenhado uma vez, ligado aos nomes das unidades vizinhas; não são simplificados dois lados da mesma fronteira separadamente. Contornos externos que pertencem a uma única unidade não são repetidos, pois o mapa base já fornece costa e países. Consequentemente, divisões em ilhas separadas podem não produzir uma linha interna.

A auditoria em `data-validation.json` registra 12 conjuntos com múltiplas unidades, mas sem arcos compartilhados, e 24 divergências entre o número anunciado nos metadados e o conteúdo efetivo do arquivo TopoJSON. Conferências diretas confirmaram divergências na própria fonte, como Hungria ADM1: 20 unidades anunciadas e 19 geometrias no arquivo. Não foram inventadas fronteiras para completar essas lacunas.

O catálogo ADM1 também continha um registro duplicado da Índia com identificador ADM0, mas URL ADM1; ele foi descartado em favor do registro correto do mesmo país. Os arquivos de índices recebidos e o registro excluído são preservados para auditoria.

Os anos variam por fonte. Por exemplo, o Brasil ADM1 é rotulado como 2006 e ADM2 como 2020; não é uma base cadastral atualizada para 2026. Limites de níveis/países diferentes podem divergir entre si e da costa generalizada do TinyWorld. Áreas disputadas seguem a representação das fontes e não constituem posição sobre soberania.

`coverage.json` apresenta a disponibilidade por nível e lacunas relativas ao catálogo gbOpen ADM0; essa referência não equivale a uma lista universal de países soberanos. A cobertura é ampla, mas não completa.

## Reprodução e testes

O gerador usa Python 3 e `curl`, com downloads concorrentes limitados a seis. O snapshot da API está em `source/adm1-index.json` e `source/adm2-index.json`; os links de geometria fixam o commit do repositório de origem.

```bash
python3 scripts/build.py
python3 scripts/validate.py
```

Os conjuntos já gerados são reutilizados quando o identificador da fonte coincide; arquivos brutos temporários são removidos após a conversão. Cada `.json` em `dist/` conserva metadados, licença, URL e SHA-256 da geometria original. Não misture resultados de outras fontes sem revisar a atribuição e a licença.

A auditoria verifica propriedade dos arcos e referências às unidades. Não prova precisão cadastral ou atualidade. O teste no Chromium, com internet bloqueada, verificou Brasil, Índia, Europa e Indonésia, o controle de visibilidade e a consulta de vizinhos. Resultados e medições locais estão em `browser-results.json`; a integração com os outros pacotes está em `combined-browser-results.json`. Heap JavaScript não é memória total do navegador.

## Fontes e licenças

- Projeto: https://www.geoboundaries.org/
- API: https://www.geoboundaries.org/api.html
- Código e dados de origem: https://github.com/wmgeolab/geoBoundaries
- Citação: Runfola et al. (2020), *geoBoundaries: A global database of political administrative boundaries*, PLOS ONE, https://doi.org/10.1371/journal.pone.0231866

**Os dados têm licenças diferentes por país/nível**: CC BY, CC BY-SA, ODbL, domínio público, licenças governamentais e casos de permissão direta registrados pelo projeto. Veja `SOURCES.csv` e os metadados em `dist/`; preserve atribuições e condições, incluindo compartilhamento pela mesma licença quando aplicável. O caso OMN-ADM2 está identificado como `Other - Direct Permission`, com o comprovante apontado pela fonte; não o apresente como CC0.

Código novo: MIT (`LICENSE`); Leaflet: BSD-2-Clause; mapa base TinyWorld/OSM: ODbL. As licenças correspondentes estão em `vendor/`. A licença do código não altera as licenças das geometrias.
