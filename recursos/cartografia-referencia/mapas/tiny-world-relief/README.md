# Pipeline 2 — complemento mundial de relevo para Tiny World Map

Primeira versão funcional gerada em **3 de novembro de 2026**. Objetivo acordado: compreender serras, cadeias montanhosas, planaltos e vales amplos, sem pequenas variações locais. O tamanho é consequência dos critérios cartográficos, sem teto de 5–10 MB.

## O que foi entregue

- Curvas de nível vetoriais mundiais, separadas do mapa de cidades do pipeline 1.
- Três níveis de detalhe por zoom, com arquivos regionais carregados sob demanda e cache de 32 conjuntos.
- Uma alternativa opcional com os três níveis em um único JavaScript: `dist/tiny-world-relief-all.js`.
- Demo Leaflet offline com controle de intensidade, seleção de detalhe, ativar/desativar e consulta de altitude ao clicar perto de uma curva.
- Gerador retomável, verificações de integridade e relatórios de testes em navegador.

| Nível | Uso automático | Equidistância | Tolerância de simplificação* | Curvas/segmentos | Vértices | Dados JS descompactados |
|---|---|---:|---:|---:|---:|---:|
| Visão ampla | Zooms 2–4 | 1.000 m | 5.000 m | 11.246 | 177.570 | 2.057.961 bytes |
| Regional | Zooms 5–7 | 500 m | 2.000 m | 54.178 | 1.057.633 | 10.989.640 bytes |
| Regional fino | Zoom 8 em diante | 250 m | 750 m | 227.730 | 5.028.853 | 47.238.936 bytes |

**Total dos três níveis: 60.286.537 bytes**, além de manifesto e renderizador. A representação mais detalhada não fica toda na memória na versão regional. Os segmentos da tabela podem ser partes da mesma curva dividida entre regiões; não são uma contagem de montanhas.

*Tolerâncias em metros da projeção Web Mercator, destinadas à escala de desenho. Não equivalem a erro garantido no solo: a relação varia com a latitude. A equidistância indica diferença de altitude entre curvas, não resolução horizontal nem precisão vertical.

## Abrir o demo

```bash
cd tiny-world-relief
python3 -m http.server 8000
```

Abra `http://localhost:8000`. A pasta contém o Leaflet e o mapa base original usados no exemplo. Não são necessários serviços de mapas ou conexão à internet. Clique nos botões Andes, Himalaia, Sudeste do Brasil e Amazônia para comparar formas de terreno. Clique próximo de uma curva para consultar sua altitude.

Para visualizar o arquivo único, abra `standalone.html` pelo mesmo servidor. A vantagem é distribuir um único script de relevo; o custo é carregar e interpretar todos os níveis de uma vez. A versão regional é a recomendada para navegação sustentável.

## Combinar com as 5 milhões de localidades do pipeline 1

O relevo é um `L.GridLayer.TinyRelief` independente; não substitui nem altera `L.GridLayer.TinyWorld`. Distribua as pastas `tiny-world-expanded` (pipeline 1) e `tiny-world-relief` como irmãs. Sirva a pasta que contém ambas e abra `tiny-world-relief/combined.html`.

Na sua própria página, mantenha o mapa existente e acrescente:

```html
<script src="tiny-world-relief/dist/manifest.js"></script>
<script src="tiny-world-relief/relief.js"></script>
<script>
  map.createPane('reliefPane');
  map.getPane('reliefPane').style.zIndex = 250;
  map.getPane('reliefPane').style.pointerEvents = 'none';
  const relevo = new L.GridLayer.TinyRelief({
    pane: 'reliefPane',
    detail: 'auto',
    opacity: 0.65
  }).addTo(map);
</script>
```

O caminho dos arquivos regionais é resolvido em relação a `relief.js`. Preserve a pasta `dist` ao lado dele, ou configure `dataUrl` com a URL da pasta que contém `overview`, `regional` e `detail`.

Para usar o arquivo único, carregue apenas `dist/tiny-world-relief-all.js` em lugar dos dois scripts acima. Ele já inclui o manifesto. A classe e a forma de adicionar a camada são as mesmas. Inclua apenas uma implementação de `TinyRelief` por página.

No modo regional, todos os arquivos devem ser distribuídos/armazenados localmente para cobertura mundial offline. Em uma aplicação remota, apenas visitar algumas regiões não garante disponibilidade offline de regiões nunca baixadas: a instalação ou o service worker precisa armazenar o conjunto desejado. O pacote entregue contém a cobertura completa.

## Fonte e preparativos

Fonte: **NOAA NCEI ETOPO 2022**, superfície, grade global de 30 segundos de arco, 43.200 × 21.600 pixels. Aproximadamente 928 metros entre amostras no equador; a distância longitudinal diminui em latitudes maiores. É adequada como fonte de relevo regional, não como DEM de navegação de campo.

- Elevações em metros relativas ao geoide **EGM2008**, aproximação do nível médio do mar.
- Groenlândia e Antártida usam a superfície do gelo, não o terreno sob as geleiras.
- O arquivo fonte tem **1.585.813.987 bytes**. Não é incluído no pacote de mapas prontos.
- A varredura independente de todos os pixels encontrou **zero pixels inválidos ou sem dados**.
- SHA-256 e parâmetros estão em `source/source-info.json` e `dist/manifest.json`.
- Licença dos dados: **CC0-1.0**, conforme metadados oficiais. A atribuição NOAA é mantida no mapa.

Links: [produto NOAA](https://www.ncei.noaa.gov/products/etopo-global-relief-model), [dataset e licença](https://doi.org/10.25921/fd45-gt74), [guia de uso](https://www.ngdc.noaa.gov/mgg/global/relief/ETOPO2022/docs/1.2%20ETOPO%202022%20User%20Guide.pdf).

## Como o processamento funciona

1. Download único do DEM e leitura em 648 lotes geográficos de 10° × 10°. Regiões oceânicas sem curvas positivas produzem arquivos vazios pequenos.
2. Leitura com margem de seis pixels; a longitude dá a volta na linha internacional de data.
3. Suavização gaussiana do raster antes da vetorização: sigma de 0,8 pixel, raio de truncamento de quatro sigmas. É uma generalização em grade geográfica, não um filtro de distância física constante.
4. Extração com GDAL, equidistância inicial de 250 m. Somente curvas de altitude positiva, a partir de 250 m.
5. Recorte nas fronteiras regionais; reprojeção para Web Mercator; seleção dos intervalos e simplificação própria para cada nível.
6. Remoção de anéis pequenos inteiramente internos: comprimentos aproximados mínimos de 40 km, 15 km e 5 km. Segmentos que atravessam fronteiras são preservados para não criar lacunas.
7. Quantização de coordenadas normalizadas em um milhão de unidades por volta mundial, aproximadamente 40 m na escala projetada, e codificação por diferenças entre vértices. Essa quantização é mais fina que as tolerâncias de simplificação.
8. Arquivos JavaScript regionais, manifesto com contagens e checkpoints gravados de forma atômica. O renderizador Canvas seleciona regiões e curvas por enquadramento.

O formato compactado próprio usa registros `[altitude, limites, coordenadasPorDiferencas]`. Não foi usado TopoJSON: isolinhas independentes não compartilham os mesmos limites extensamente como polígonos administrativos; foi preferida uma representação simples com decodificação direta, sem outra biblioteca no navegador. Não houve simplificação orientada a atingir um tamanho arbitrário.

O relevo não precisa de novas extrações GeoNames/OSM: essas fontes continuam servindo às localidades e ao mapa base do pipeline 1. Os dados altimétricos vêm do DEM. Nomes adicionais de montanhas não foram incluídos nesta versão focada nas curvas.

## Reprodução e retomada

Requisitos do gerador: Python 3 com GDAL/OGR, NumPy e SciPy. Neste ambiente estão disponíveis pelo Python de sistema, `/usr/bin/python3`; não é necessário instalar dependências para visualizar os mapas prontos. Em Debian/Ubuntu, os pacotes correspondentes são `gdal-bin`, `python3-gdal`, `python3-numpy` e `python3-scipy`.

```bash
mkdir -p source
curl -fL --retry 3 --continue-at - \
  'https://www.ngdc.noaa.gov/mgg/global/relief/ETOPO2022/data/30s/30s_surface_elev_gtif/ETOPO_2022_v1_30s_N90W180_surface.tif' \
  -o source/ETOPO_2022_v1_30s_surface.tif

/usr/bin/python3 scripts/build_relief.py --samples
/usr/bin/python3 scripts/build_relief.py
/usr/bin/python3 scripts/verify_data.py
/usr/bin/python3 scripts/standalone.py
```

Amostras: Andes peruanos, Himalaia e Sudeste brasileiro. A execução mundial aproveita esses lotes quando os parâmetros são iguais. Repetir o comando mundial retoma checkpoints compatíveis. Ao trocar o arquivo DEM, confira o SHA-256 e use uma nova pasta `--output` ou remova os checkpoints: a assinatura de cache inclui parâmetros e tamanho da fonte, mas não recalcula seu hash em cada retomada.

O processamento mundial final levou 129,53 s neste ambiente, com a fonte já baixada e cache aquecido. Não é uma promessa para outra máquina. O pipeline lê lotes, não exige manter o raster global inteiro na memória.

## Validação concluída

- Todas as 648 regiões e todos os registros dos três níveis foram decodificados independentemente.
- Contagens, altitude/intervalo, coordenadas, limites de cada linha e limites regionais foram verificados.
- Junções entre lotes e entre −180°/+180° foram verificadas por emparelhamento dos extremos. Não restaram extremos sem par, respeitando a quantização e a ambiguidade dos cantos onde quatro lotes se encontram. Isso verifica continuidade de fronteira, não precisão geodésica ou ausência de toda interseção possível.
- Teste Chromium com requisições à internet bloqueadas: Andes, Himalaia, Sudeste brasileiro, Amazônia, linha internacional de data e Antártida.
- Consulta de altitude e ativar/desativar a camada testados.
- Integração com o mapa regional de **5.001.074 localidades** também testada.

Veja `data-validation.json`, `browser-results.json` e `combined-browser-results.json`. Tempos e heap JavaScript são medidas locais, não memória total do navegador. Os testes de navegador usam Playwright e Chromium; não são dependências do mapa nem do gerador.

## Limitações deliberadas e próximos ajustes possíveis

- As curvas representam uma superfície suavizada. Não servem para trilhas, engenharia, risco de inundação ou leitura exata da altitude de um ponto arbitrário. O popup informa a altitude da isolinha próxima, não uma consulta ao DEM no ponto clicado.
- Não há curvas abaixo de 250 m, inclusive curvas negativas em depressões continentais; planícies baixas podem ficar vazias. A ausência de curva não significa terreno perfeitamente plano. Batimetria não é exibida.
- A resolução do DEM e a suavização reduzem máximos de picos; não use as curvas para inferir a altura exata de um cume.
- A projeção Leaflet limita o desenho a ±85,0511°; os polos não aparecem. A Antártida é representada até esse limite.
- Os nomes e as geometrias do mapa base continuam com a qualidade do tiny-world-map original. Como a camada é independente, algumas curvas podem cruzar rótulos: intensidade e visibilidade são ajustáveis no demo.
- A simplificação foi orientada à leitura regional; aproximar muito pode revelar segmentos angulosos e não acrescenta dados novos. Rótulos repetidos sobre as linhas e sombreamento raster não foram incluídos.

Esta é uma primeira versão mundial funcional para avaliar a leitura. Ajustes futuros devem partir de comparações visuais e desempenho, preservando os arquivos fonte e os parâmetros, sem perseguir um teto artificial de tamanho.

## Licenças

Dados de relevo derivados de ETOPO 2022: CC0-1.0. Código novo do pipeline/renderizador/demo/verificação: MIT (`LICENSE`). Leaflet: BSD-2-Clause (`vendor/LEAFLET-LICENSE`). O mapa base incluído no demo: tiny-world-map/OpenStreetMap, ODbL (`vendor/TINY-WORLD-LICENSE`). A licença MIT do código não substitui a licença dos dados do mapa base.

Citação: NOAA National Centers for Environmental Information. 2022: *ETOPO 2022 15 Arc-Second Global Relief Model*. NOAA NCEI. https://doi.org/10.25921/fd45-gt74. Acesso em 3 de novembro de 2026. Foi utilizada a distribuição agregada de 30 segundos de arco.
