# Pipeline 3 — hidrografia progressiva para Tiny World Map

Objetivo: visão mundial com rios principais e lagos, revelando uma rede mais densa de rios menores ao aproximar. Não foi aplicado um teto artificial de tamanho de arquivo.

## Fonte escolhida e alcance

A rede vem do **RiverATLAS v1.0**, derivada da hidrografia HydroSHEDS/HydroRIVERS; os polígonos de água vêm do **HydroLAKES v1.0**. A escolha evita exigir o processamento do planeta OSM e permite aproveitar uma rede roteada, com identificadores e referência ao próximo trecho a jusante.

A rede subjacente seleciona rios com área de drenagem de pelo menos 10 km² ou vazão média de pelo menos 0,1 m³/s. Isso oferece rios menores, mas **não todo córrego real nem todos os cursos mapeados no OSM**. Grande parte da rede é derivada de modelos de elevação. A posição pode diferir da margem ou do leito observado em imagens, e a existência de uma linha não prova água permanente. A região acima de 60°N tem dados de origem mais grosseiros; não há cobertura equivalente da Antártida. Consulte a documentação da fonte para a cobertura exata.

HydroLAKES inclui lagos e reservatórios a partir de 10 hectares. Nomes são os já associados aos lagos na fonte; muitos estão ausentes. Não foram associados pontos GeoNames ao rio mais próximo, pois esse procedimento poderia produzir nomes errados. A rede não possui nomes de rios nesta versão.

## Visibilidade por escala

| Zoom mínimo | Rios: área a montante | Lagos: superfície |
|---|---:|---:|
| 3 | ≥ 10.000 km² | ≥ 100 km² |
| 6 | ≥ 1.000 km² | ≥ 10 km² |
| 8 | ≥ 100 km² | ≥ 1 km² |
| 10 | Todos os trechos disponíveis | Todos os lagos disponíveis |

Os grupos são cumulativos. A fonte conserva pequenos trechos que ligam partes da rede; o comprimento isolado não é usado como filtro. A largura dos rios desenhados depende da ordem de Strahler, não representa a largura física do canal. Não há garantia de que toda conexão real esteja presente na base.

## Como abrir

```bash
cd tiny-world-hydro
python3 -m http.server 8000
```

Abra `http://localhost:8000`. O mapa e as bibliotecas são arquivos locais. Os botões comparam Amazônia, Sudeste brasileiro, uma região árida e Europa. O controle permite ligar/desligar e ajustar a intensidade da água.

Os blocos `.js` carregam dados compactados com gzip e codificados em base64. A descompactação usa `DecompressionStream`, disponível nos navegadores modernos; não exige cabeçalhos especiais do servidor. O renderizador mantém até 32 blocos decodificados no cache. O navegador pode manter outros dados internos em cache; esse limite não é uma promessa de memória total.

## Integrar ao pipeline 1

Mantenha o Leaflet, o mapa de cidades e a variável `map` já existentes. Acrescente:

```html
<script src="tiny-world-hydro/dist/manifest.js"></script>
<script src="tiny-world-hydro/hydro.js"></script>
<script>
map.createPane('hydroPane');
map.getPane('hydroPane').style.zIndex = 250;
map.getPane('hydroPane').style.pointerEvents = 'none';
const agua = new L.GridLayer.TinyHydro({
  pane: 'hydroPane', opacity: 0.85
}).addTo(map);
</script>
```

O caminho `dist/` é resolvido ao lado de `hydro.js`. Distribua a pasta inteira. Em uma aplicação remota, é preciso instalar/cachear as regiões desejadas para acesso offline; carregar uma região não torna regiões nunca baixadas disponíveis. O pacote local contém os blocos gerados.

Para combinar as três camadas, coloque relevo em um painel acima do mapa base e hidrografia em outro painel acima do relevo. O demo incluído usa o mapa base original para ser independente dos outros pacotes. O renderizador de hidrografia não depende de qual versão de TinyWorld está sendo usada.

## Processamento

1. Leitura sequencial de shapefiles dentro dos ZIPs, sem extrair a base mundial inteira.
2. Seleção dos campos necessários, omitindo atributos ambientais não usados.
3. Simplificação de linhas com tolerância de 0,0005 grau, preservando os extremos de cada trecho; polígonos usam simplificação com preservação de topologia e conservam anéis interiores. Essa tolerância é angular, varia fisicamente com latitude e não é uma precisão garantida no solo.
4. Coordenadas Web Mercator normalizadas, quantizadas em 10 milhões de unidades por volta mundial (aproximadamente 4 m em unidades projetadas). Isso é mais fino que a resolução da fonte.
5. Particionamento por nível de detalhe e região. Trechos não são cortados nas bordas dos blocos: são referenciados nos blocos que seu envelope toca; o renderizador elimina duplicatas e o canvas recorta o desenho.
6. Compressão gzip por bloco e geração de manifesto com contagens e tamanhos.

O grupo de visão mundial fica em um bloco global; os demais usam células de 10° ou 5°. As geometrias não são simplificadas novamente a cada zoom: varia a seleção da rede. Isso mantém posições e conexões estáveis durante a aproximação.

## Reproduzir

Gerador: Python de sistema com GDAL/OGR. O demo não exige Python com GDAL; o servidor padrão é suficiente. A base RiverATLAS compactada tem cerca de 2,42 GB e a de lagos cerca de 820 MB. A extração completa consumiria muito mais disco, por isso não é usada.

```bash
mkdir -p source
curl -fL --retry 2 --continue-at - --max-time 600 \
 https://api.figshare.com/v2/file/download/20087486 -o source/RiverATLAS.zip
curl -fL --retry 2 --continue-at - --max-time 600 \
 https://data.hydrosheds.org/file/hydrolakes/HydroLAKES_polys_v10_shp.zip -o source/lakes.zip
/usr/bin/python3 scripts/build.py --rivers source/RiverATLAS.zip --lakes source/lakes.zip --output dist
/usr/bin/python3 scripts/validate.py
```

Use uma nova pasta de saída para outra geração. O gerador grava blocos compactados intermediários, mas não oferece retomada no meio da leitura das fontes nesta versão. Após interrupção, use uma pasta nova. `--sample` seleciona a América do Sul para ensaios e marca a saída como amostra.

## Validações e interpretação

`data-validation.json` documenta a decodificação independente, anéis dos lagos, vínculos a jusante, conexões sem extremo compartilhado e diferenças de visibilidade entre trechos conectados. Essas contagens devem ser consideradas ao avaliar a rede: a aplicação não preenche automaticamente lacunas ou corrige o roteamento da fonte.

`browser-results.json` registra os testes no Chromium com acesso à internet bloqueado, incluindo mudança de zoom, regiões úmidas e áridas e ativar/desativar. A medição de heap JavaScript não equivale à memória total do navegador.

As contagens e os tamanhos efetivamente gerados estão em `dist/manifest.json`. Não confunda registros duplicados entre blocos com feições únicas da fonte.

## Limitações desta primeira versão

- Cursos d'água muito pequenos, canais artificiais, sazonalidade e nomes podem faltar. Esta é uma base hidrográfica modelada, não um inventário OSM atualizado.
- Não foi feita classificação de água permanente/intermitente.
- Feições com envelope que atravessa a linha internacional de data são contadas separadamente como omitidas pelo gerador. Precisam de tratamento específico antes de alegar cobertura sem lacunas nessa região.
- Alguns lagos e costas do TinyWorld original são muito generalizados: podem aparecer desencontros e contornos duplicados. Essa é uma diferença real entre fontes; não foi escondida deslocando rios ou lagos.
- Os rótulos estão no canvas do mapa base; a sobreposição pode cruzá-los. A intensidade pode ser ajustada.
- Não é uma base de navegação fluvial, disponibilidade hídrica ou risco de inundação.

Veja `DATA-LICENSES.md` para fontes, citações, modificações e licenças. Os dados não são CC0; a licença MIT do código não substitui as licenças das fontes.


Para comparar as três camadas prontas, mantenha as pastas dos pipelines como irmãs, sirva a pasta que contém as três e abra `tiny-world-hydro/combined.html`. Essa página usa o mapa regional de 5 milhões de localidades e o relevo do pipeline 2, além da hidrografia. Os pacotes anteriores não são repetidos no ZIP de hidrografia.


## Resultado da geração mundial

Foram processados e mantidos **8.477.883 trechos de rios** e **1.427.688 lagos/reservatórios**. Nenhuma feição foi omitida pelos critérios de geometria vazia ou envelope na linha internacional de data nesta execução. Os blocos finais ocupam **467.602.985 bytes** (incluem a codificação base64 dos dados gzip). Foram gerados 2297 blocos. O tempo de geração foi de 1.372,29 s neste ambiente, com as fontes já baixadas. Esses números não são uma previsão para outras máquinas.


**Leia também `RESULTADOS.md` antes de adotar esta versão.** Ele registra os testes, o consumo observado e a limitação visual de traçados retificados em planícies.
