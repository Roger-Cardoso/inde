# Biomas e ecorregiões — Ecoregions 2017

Complemento temático independente, gerado em 3 de novembro de 2026, preservando **846 ecorregiões classificadas em 14 biomas** e um registro adicional de gelo/rocha não classificado. A fonte contém 847 identificadores, todos preservados.

## O que o mapa representa

Classificação biogeográfica terrestre de referência do **RESOLVE Ecoregions 2017**, CC BY 4.0. Não representa vegetação observada em 2026, desmatamento, agricultura, urbanização nem cobertura atual do solo. As classes globais não são idênticas aos seis biomas oficiais brasileiros do IBGE; por exemplo, o Cerrado aparece como uma ecorregião dentro de uma classe global de campos e savanas tropicais/subtropicais.

As cores dos biomas vêm da fonte. Ao aproximar, os contornos de ecorregiões podem ser ligados; clicar numa área consulta seu nome e o bioma. O seletor permite destacar uma classe. O registro N/A é desenhado primeiro, em cinza, para não encobrir classes costeiras sobrepostas na fonte.

## Abrir e integrar

```bash
cd tiny-world-biomes
python3 -m http.server 8000
```

Abra `http://localhost:8000`. Todos os recursos são locais. A página inclui o mapa base original e Leaflet; não exige executar o gerador.

Na aplicação existente, depois do Leaflet e da criação de `map`:

```html
<script src="tiny-world-biomes/dist/manifest.js"></script>
<script src="tiny-world-biomes/topo-layer.js"></script>
<script>
  map.createPane('bioPane');
  map.getPane('bioPane').style.zIndex = 220;
  const biomas = new L.GridLayer.TinyBiomes({
    pane: 'bioPane', opacity: 0.35,
    showEcoregions: true
  }).addTo(map);
</script>
```

Preserve `dist/` ao lado de `topo-layer.js`. O exemplo integrado com os seis pacotes está em `tiny-world-boundaries/combined.html`, com as pastas como irmãs. Uma transparência mais baixa favorece a leitura de nomes, relevo e rios sobre o preenchimento.

## Preparação, qualidade e memória

A fonte original tinha **69 polígonos inválidos** na verificação GEOS. Uma limpeza automática que resolvesse sobreposições por área eliminaria uma ecorregião antártica; essa abordagem não foi usada na entrega. Em vez disso:

1. Reparação individual com GDAL/GEOS `MakeValid`, mantendo os identificadores.
2. Topologia compartilhada e generalização esférica de Visvalingam ponderado, intervalo de 500 m e `keep-shapes`, com Mapshaper 0.7.101.
3. Segunda reparação das geometrias após a simplificação.
4. Exportação TopoJSON sem quantização final, evitando reintroduzir autointerseções em anéis pequenos por arredondamento.
5. Empacotamento gzip/base64 com coordenadas em listas planas para reduzir a memória de decodificação, sem alterar valores.

O resultado contém os 847 identificadores, com **zero polígonos inválidos** no teste final. As coordenadas empacotadas foram comparadas exatamente com a topologia validada. Isso não reclassifica nem elimina arbitrariamente sobreposições ecológicas da fonte, nem garante ausência de toda possível ambiguidade entre áreas.

O bloco mundial tem 23.792.513 bytes antes da compactação externa do ZIP. É carregado uma vez; esta camada tem poucas regiões ecológicas, embora os polígonos sejam complexos. No teste local otimizado, o heap ficou aproximadamente em 84–94 MB após navegar, com pico observado de 155 MB na abertura; antes da representação plana, superava 340 MB. Não são limites garantidos nem memória total do navegador.

A superfície é generalizada para compreensão ecológica regional: limites de biomas e ecorregiões não são linhas naturais de precisão cadastral. Pequenos detalhes e transições graduais não são reproduzidos integralmente. O desenho Leaflet limita a projeção a ±85,0511°.

## Reprodução

São necessários `curl`, GDAL/OGR, Python 3 e Node/npm para regenerar; o demo pronto não exige essas ferramentas além de um servidor HTTP simples. O script fixa Mapshaper 0.7.101:

```bash
bash scripts/generate.sh
```

O script baixa a fonte quando ausente, cria intermediários de reparação e produz o pacote. Reserve disco adicional para GeoJSONs temporários, muito maiores que o mapa pronto. Esses intermediários e o ZIP bruto de 149 MB não estão no pacote distribuído.

`data-validation.json` registra os resultados. A validação completa requer a fonte e `source/final.topojson`, obtidos ao regenerar. `browser-results.json` registra a navegação offline por Brasil, Europa, Saara e Austrália, a consulta de classificação e os controles. Os nomes científicos da fonte são preservados; as opções de biomas no seletor foram traduzidas para português.

## Fonte e licença

- Mapa, dados e licença: https://ecoregions.appspot.com/
- Download: https://storage.googleapis.com/teow2016/Ecoregions2017.zip
- Publicação: Dinerstein et al. (2017), *An Ecoregion-Based Approach to Protecting Half the Terrestrial Realm*, BioScience 67(6):534–545, https://doi.org/10.1093/biosci/bix014
- Dados: RESOLVE / autores, CC BY 4.0, https://creativecommons.org/licenses/by/4.0/

Foram realizadas reparações, generalização, conversão de topologia e empacotamento. Os autores da fonte não avaliaram nem endossaram esta aplicação. Preserve a atribuição, a indicação de modificações e a licença. Código novo MIT; Leaflet BSD-2-Clause; mapa base TinyWorld/OSM ODbL, conforme arquivos de licença em `vendor/`.
