# Profundidades simplificadas dos oceanos

Extensão independente do relevo, com foco em referências amplas: plataformas, bacias, dorsais e fossas oceânicas. Não inclui batimetria detalhada de lagos ou reservatórios.

## Escopo e tamanho

São dois níveis:

| Nível | Uso automático | Profundidades previstas |
|---|---|---|
| Amplo | Zooms 2–4 | 1.000, 3.000, 5.000, 7.000, 9.000 e 11.000 m |
| Referência regional | A partir do zoom 5 | 500, 1.000 e intervalos de 1.000 m até 11.000 m |

Uma profundidade só produz linhas onde existe na superfície processada; a lista não significa que o processamento alcance exatamente o máximo de uma fossa real. Foram gerados **8.487 segmentos no nível amplo e 30.057 no regional**, distribuídos por 648 regiões. Os arquivos vetoriais somam 5.281.602 bytes de conteúdo; neste sistema de arquivos, os muitos blocos pequenos ocupam cerca de 8,7 MiB no disco. O pacote não leva o DEM bruto, que é muito maior.

As curvas são referências gerais, não cartas náuticas nem uma fonte de profundidade segura para navegação, fundeio ou engenharia. Áreas com menos de 500 m podem ficar sem curvas; não significa ausência de profundidade. Aproximar além da escala regional não cria precisão nova.

## Usar

```bash
cd tiny-world-depths
python3 -m http.server 8000
```

Abra `http://localhost:8000`. Use os botões para comparar Atlântico, Peru–Chile e Pacífico. Clique perto de uma curva para consultar sua profundidade aproximada, em metros positivos, relativa ao modelo. A consulta identifica a isolinha próxima, não a profundidade exata do ponto clicado.

Integração, depois do Leaflet e de criar `map`:

```html
<script src="tiny-world-depths/dist/manifest.js"></script>
<script src="tiny-world-depths/depths.js"></script>
<script>
  map.createPane('depthPane');
  map.getPane('depthPane').style.zIndex = 245;
  new L.GridLayer.TinyDepths({pane: 'depthPane', opacity: 0.6}).addTo(map);
</script>
```

O pacote é independente do relevo terrestre e pode ser ligado separadamente. Preserve a estrutura de `dist/`. Para ver todas as camadas juntas, use `tiny-world-boundaries/combined.html` com as pastas dos seis pacotes como irmãs.

## Fonte e processamento

- ETOPO 2022 da NOAA NCEI, superfície e alturas relativas ao geoide EGM2008, na distribuição original de 30 segundos de arco já utilizada no pipeline de relevo.
- Média para grade de **2 minutos de arco**, aproximadamente 3,7 km no equador, com distância longitudinal variável por latitude.
- Suavização gaussiana de 0,8 pixel antes da extração das curvas.
- Máscara de oceanos do **Natural Earth 1:10 milhões**, para excluir o interior dos continentes e águas interiores. Não foi usado simplesmente “todo valor negativo do DEM”.
- Lotes de 10° × 10° com margem e tratamento periódico de longitude; extração GDAL em níveis fixos, recorte, simplificação de 10 km projetados na visão ampla e 5 km na regional, além de remoção de pequenos anéis internos.
- Coordenadas normalizadas Web Mercator, quantização de um milhão de unidades por volta mundial, codificação por diferenças e índice regional.

Tolerâncias de simplificação são em metros da projeção, não uma promessa de erro físico no solo. As generalizações, a grade e a máscara podem aproximar, abreviar ou suavizar curvas junto à costa; não são margens de segurança. A costa do mapa base também é generalizada e pode divergir. Os polos além de ±85,0511° não são mostrados.

## Reprodução e validação

Para regenerar, Python de sistema com GDAL/OGR, NumPy e SciPy, além de `curl`:

```bash
/usr/bin/python3 scripts/prepare.py
/usr/bin/python3 scripts/build.py
/usr/bin/python3 scripts/validate.py
```

`prepare.py --dem /caminho/ETOPO_2022_v1_30s_surface.tif` permite reutilizar o DEM existente. Se as grades preparadas já existirem, não baixa novamente. Os arquivos de origem têm URLs e licenças em `source/source-info.json`.

A auditoria decodificou todos os registros, verificou níveis, coordenadas e junções. Não restaram extremos de fronteira sem correspondência fora da máscara costeira; três terminações no nível amplo e seis no regional estão junto a células de costa/terra da máscara, onde a curva pode terminar naturalmente. Isso verifica continuidade da representação, não a exatidão do fundo oceânico.

O Chromium foi testado com internet bloqueada no Atlântico, Peru–Chile e Pacífico, incluindo os controles. Os resultados estão em `data-validation.json` e `browser-results.json`. O heap observado foi da ordem de 12–17 MB nas áreas verificadas, não memória total do navegador nem limite garantido.

## Licenças

ETOPO 2022: CC0-1.0, NOAA NCEI; Natural Earth: domínio público. A atribuição é mantida no mapa e aqui:

- NOAA NCEI (2022), *ETOPO 2022 15 Arc-Second Global Relief Model*, https://doi.org/10.25921/fd45-gt74 ; distribuição agregada de 30 segundos de arco utilizada como entrada, acesso em 3 de novembro de 2026.
- https://www.ncei.noaa.gov/products/etopo-global-relief-model
- https://www.naturalearthdata.com/about/terms-of-use/
- https://naturalearth.s3.amazonaws.com/10m_physical/ne_10m_ocean.zip

Código novo MIT; partes do renderizador e os auxiliares foram reutilizados do pipeline anterior sob MIT. Leaflet BSD-2-Clause; mapa base TinyWorld/OSM ODbL, conforme arquivos em `vendor/`.
