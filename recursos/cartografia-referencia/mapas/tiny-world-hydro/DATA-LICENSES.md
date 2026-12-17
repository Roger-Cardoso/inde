# Fontes, licenças e atribuições

## Rede de rios usada nesta entrega

**RiverATLAS v1.0**, distribuição shapefile do HydroATLAS. A base coletiva é publicada sob CC BY 4.0. Esta entrega seleciona as geometrias e os campos preexistentes `HYRIV_ID`, `NEXT_DOWN`, `UPLAND_SKM` e `ORD_STRA`; não redistribui os outros 281 atributos ambientais. O documento técnico esclarece que partes da coleção conservam suas licenças específicas (CC BY 4.0 ou ODbL 1.0). Consulte os documentos incluídos, sobretudo a seção 4.1 de `source/HydroATLAS.txt`.

- Produto e licença: https://www.hydrosheds.org/hydroatlas
- Documentação: https://data.hydrosheds.org/file/technical-documentation/HydroATLAS_TechDoc_v10_1.pdf
- Download oficial: https://figshare.com/ndownloader/files/20087486
- Endpoint oficial usado para o download: https://api.figshare.com/v2/file/download/20087486
- Citação: Linke, S. et al. (2019). Global hydro-environmental sub-basin and river reach characteristics at high spatial resolution. *Scientific Data* 6:283. https://doi.org/10.1038/s41597-019-0300-6
- Hidrografia subjacente: Lehner, B., Grill, G. (2013). Global river hydrography and network routing: baseline data and new approaches to study the world's large river systems. *Hydrological Processes* 27(15):2171–2186. https://doi.org/10.1002/hyp.9740

O pacote original HydroRIVERS foi examinado durante a preparação, mas **não é a fonte de rios do gerador final**. Sua licença própria não deve ser confundida com uma licença CC0. Os arquivos brutos HydroRIVERS não são incluídos no pacote de distribuição.

## Lagos e reservatórios

**HydroLAKES v1.0**, CC BY 4.0. Contém polígonos de lagos e reservatórios a partir de 10 hectares (0,1 km²). São utilizados os campos `Hylak_id`, `Lake_name`, `Lake_type` e `Lake_area`, além das geometrias.

- Produto: https://www.hydrosheds.org/products/hydrolakes
- Download: https://data.hydrosheds.org/file/hydrolakes/HydroLAKES_polys_v10_shp.zip
- Citação: Messager, M.L., Lehner, B., Grill, G., Nedeva, I., Schmitt, O. (2016). Estimating the volume and age of water stored in global lakes using a geo-statistical approach. *Nature Communications* 7:13603. https://doi.org/10.1038/ncomms13603

## Modificações realizadas

Seleção de campos, generalização geométrica, quantização, seleção de visibilidade por escala e particionamento para renderização no navegador. Os autores das fontes não avaliaram nem endossaram estas modificações. O conjunto é uma representação cartográfica derivada, não o produto original dos autores.

## Código e mapa base

Código novo: MIT (`LICENSE`). A licença do código não substitui as licenças dos dados. Leaflet: BSD-2-Clause (`vendor/LEAFLET-LICENSE`). O mapa base de exemplo: tiny-world-map/OpenStreetMap, ODbL (`vendor/TINY-WORLD-LICENSE`).

Data de consulta e processamento: 3 de novembro de 2026. Preserve estas atribuições ao redistribuir a aplicação e seus dados.

Texto da licença CC BY 4.0: https://creativecommons.org/licenses/by/4.0/ . Texto ODbL 1.0: https://opendatacommons.org/licenses/odbl/1-0/ .
