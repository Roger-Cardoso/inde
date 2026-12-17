# Tiny-world-map com cobertura mundial ampliada

Investigação e arquivos gerados em 3 de novembro de 2026.

## Resultado

Foi possível gerar um tiny-world-map modificado, mantendo o desenho mundial da v3 e substituindo os rótulos por dados GeoNames:

| Versão | Localidades | JavaScript descompactado | Gzip |
|---|---:|---:|---:|
| Original v3 `all-10000` | 9.890 | 1.218.052 bytes | Cerca de 450 KB, conforme README |
| `cities500` filtrado | 226.011 | 10.331.767 bytes | 4.030.055 bytes |
| GeoNames completo filtrado | 5.001.074 | 210.744.946 bytes | 68.992.473 bytes |
| Completo regional | Mesmos 5.001.074 | Base de 1.405.785 bytes + 1.132 arquivos regionais | Conforme compactação do servidor/pacote |

Os tamanhos e contagens exatos estão em `dist/*.stats.json` e `dist/regional/stats.json`. O arquivo regional maior tem 5.349.066 bytes. O mapa regional inclui cidades visíveis até o zoom 8 no arquivo base; a partir do zoom 9 carrega arquivos locais da região consultada. Mantém até 32 regiões no cache de dados da aplicação. Todos os arquivos regionais precisam estar presentes para cobertura offline completa.

**Recomendação:** versão regional para cobertura máxima; versão de 226 mil para integração simples em um único script. O arquivo único com 5 milhões funciona, mas custa mais tempo de abertura e memória.

## Por que o tutorial não funciona

1. O endereço de clonagem estava incompleto. O correto é `https://github.com/tinyworldmap/tiny-world-map.git`.
2. A única branch publicada é `gh-pages`. Examinei os 99 commits alcançáveis, com 98 árvores distintas, inclusive o commit inicial `6553ba5dc6600d4ef0ea2e90875b2254f5142ca3`. Não encontrei `package.json`, `scripts/generate-data.js`, comandos npm de geração nem o suposto limite editável.
3. A busca por `"tiny-world-map" in:name fork:true` encontrou 39 repositórios, incluindo o original. As árvores consultadas não apresentaram o gerador. Isso não demonstra que nenhum gerador exista em qualquer lugar; delimita a busca realizada.
4. O autor explica expressamente na [issue #7](https://github.com/tinyworldmap/tiny-world-map/issues/7#issuecomment-2069272853), em abril de 2024, que o código do processo ainda não havia sido aberto e que mapas personalizados eram um serviço pago. Portanto, a instrução para simplesmente rodar o pipeline público pressupõe arquivos não publicados.
5. O README descreve as 10 mil cidades mais populosas e a população de aproximadamente 48 mil da última faixa na época. Isso não comprova a existência de `MIN_POPULATION = 48000`.
6. O construtor real é `L.GridLayer.TinyWorld`. `L.TinyWorldMap`, `theme` e a seleção por `cities: 10000` não correspondem à interface documentada. Os conjuntos de cidades vêm embutidos no arquivo escolhido.
7. O valor de 450 KB é compactado com gzip. O arquivo v3 examinado tem 1.218.052 bytes sem compactação. A faixa de 30–80 MB citada no tutorial não pode ser tratada como previsão geral: nesta execução, a base completa ultrapassou 210 MB sem gzip.
8. No exemplo adicional, `city.lng` deveria ser `cidade.lng`. Uma camada de marcadores adiciona pontos e popups; não reproduz automaticamente a organização dos rótulos do tiny-world-map.

## O método que funcionou

O arquivo publicado reúne dados e renderizador Canvas dentro de uma função. A camada `city_labels` usa registros `[y, x, nome, zoomMinimo]`, com coordenadas normalizadas Web Mercator, não latitude/longitude direta. A [issue #12](https://github.com/tinyworldmap/tiny-world-map/issues/12#issuecomment-2727407837) confirma essa projeção.

O gerador próprio, `build.py`, faz o seguinte:

1. Lê o ZIP GeoNames diretamente, sem descompactar o arquivo mundial inteiro em disco.
2. Seleciona registros da classe `P` com códigos de localidades atuais: `PPL`, `PPLA`, `PPLA2`, `PPLA3`, `PPLA4`, `PPLA5`, `PPLC`, `PPLCD`, `PPLF`, `PPLG`, `PPLL`, `PPLR` e `STLMT`.
3. Exclui por padrão localidades históricas, abandonadas, destruídas, subdivisões/bairros e registros agregados `PPLS`. População desconhecida ou zero é aceita na versão completa. A opção `--all-p-codes` amplia a seleção, incluindo categorias que não representam cidades atuais.
4. Converte a posição, dá prioridade às capitais e depois à população e calcula em qual zoom cada nome pode aparecer.
5. Usa células de 80 × 24 pixels e verifica células vizinhas para espaçar os rótulos. Os nomes conservam o limite de 70 pixels do renderizador v3. No zoom 19 existe uma liberação final: registros muito próximos ou coincidentes podem se sobrepor. Todos continuam nos dados.
6. Agrupa rótulos por zoom mínimo e célula geográfica. O renderizador consulta esses grupos; não percorre cinco milhões de registros a cada tile.
7. Gera um `.js` independente e sua versão gzip. `regional.py` divide o mesmo conjunto em scripts regionais, mantendo a mesma projeção e o mesmo layout.

O desenho de países, estados, lagos e costas continua sendo o publicado na v3. A ampliação acrescenta localidades; não acrescenta ruas, endereços, edifícios nem fronteiras mais detalhadas.

## O que significa “mundo todo” aqui

A base completa consultada tem 13.483.543 registros geográficos de várias classes. A seleção resultou em 5.001.074 localidades, distribuídas por 248 códigos de países e territórios, incluindo 66.843 no Brasil. A seleção `cities500` resultou em 226.011, com 5.787 no Brasil. Esses códigos não equivalem a uma contagem de países soberanos.

Isso é cobertura mundial de uma base pública, não prova de que todas as cidades reais do planeta estejam cadastradas ou atualizadas. Os cinco milhões incluem vilas, pequenos povoados, localidades rurais e outras categorias habitadas, não apenas municípios ou cidades com status legal. Grafias, populações, duplicatas e qualidade variam entre países. GeoNames e OSM também não têm inventários idênticos.

Web Mercator não representa os polos; o gerador exclui posições além de ±85,05112878°. Nenhum registro selecionado neste download foi excluído por esse motivo.

## Alternativas investigadas

| Método | Adequação | Limitação |
|---|---|---|
| Dados GeoNames + renderizador tiny-world-map | Implementado e testado; preserva Leaflet e uso offline | Qualidade depende do GeoNames; exige gerador próprio |
| GeoNames via [`lutangar/cities.json`](https://github.com/lutangar/cities.json) | JSON pronto e scripts públicos de atualização | O README usa a seleção de população >1.000 ou certas sedes administrativas; não representa toda a base e não conserva população no JSON de cidades |
| Extrair `place=*` do OpenStreetMap | Permite manter a fonte OSM e incluir localidades sem população informada | Requer baixar e processar extratos ou o planeta; tratar nodes, ways, relations, duplicatas, centros e idiomas; o gerador original continua indisponível |
| [Planetiler](https://github.com/onthegomap/planetiler) + [PMTiles](https://github.com/protomaps/PMTiles) | Pipeline aberto para mapas vetoriais, inclusive ruas, com dados lidos por região/tile | Outra arquitetura, integração e armazenamento; não é recompilar tiny-world-map para um `.js` pequeno |
| Solicitar geração aos autores | Caminho comercial documentado no README | Depende de disponibilidade, preço, termos e cobertura acordados; não foi contatado ninguém |
| [`bopjesvla/tiny-static-map`](https://github.com/bopjesvla/tiny-static-map) | Outro projeto público do autor | Usa tiles OSM para imagem estática; não é o pipeline mundial procurado |

Para extração OSM, uma seleção inicial de nós seria `osmium tags-filter planet.osm.pbf n/place=city,town,village,hamlet,isolated_dwelling -o places.osm.pbf`. Esse comando é um ponto de partida, **não foi executado** e só cobre nós: uma solução completa precisa avaliar também localidades representadas por geometrias de área/relações. Consultar o planeta inteiro em uma instância pública de Overpass não é a estratégia recomendada para uma geração repetível.

## Uso dos arquivos já gerados

Abra `index.html` para comparar as versões ou sirva a pasta localmente:

```bash
cd tiny-world-expanded
python3 -m http.server 8000
```

Visite `http://localhost:8000/?mode=regional` para a base completa por região; `?mode=cities500` para o arquivo único menor e `?mode=all` para o arquivo único completo. A página usa Leaflet local. O servidor local não precisa de conexão à internet.

Integração da versão de 226 mil:

```html
<link rel="stylesheet" href="vendor/leaflet.css">
<script src="vendor/leaflet.js"></script>
<script src="dist/tiny-world-cities500.js"></script>
<div id="map" style="height:100vh"></div>
<script>
  const map = L.map('map').setView([-15.78, -47.92], 5);
  new L.GridLayer.TinyWorld({maxZoom:19}).addTo(map);
</script>
```

Para a versão regional, troque o terceiro script por `dist/regional/tiny-world-regional.js` e distribua a pasta `dist/regional/regions` inteira ao lado dele. Inclua apenas uma versão TinyWorld por página. Para uma aplicação web remota funcionar após desconectar, é necessário armazenar também os arquivos regionais que serão usados, por exemplo por instalação/cache prévio; o carregamento sob demanda, sozinho, não torna regiões nunca baixadas disponíveis offline. O pacote local entregue já contém todas as regiões.

## Reprodução

Requer Python 3 recente e arquivos fonte; não requer Node/npm para gerar o mapa. O build completo levou cerca de três minutos nesta máquina e ocupou vários GB de memória. Esse tempo não é uma promessa para outras máquinas.

```bash
curl -fL https://download.geonames.org/export/dump/cities500.zip -o data/cities500.zip
python3 build.py --source data/cities500.zip --output dist/tiny-world-cities500.js

curl -fL https://download.geonames.org/export/dump/allCountries.zip -o data/allCountries.zip
python3 build.py --source data/allCountries.zip --output dist/tiny-world-all-populated.js
python3 regional.py --source dist/tiny-world-all-populated.js --output dist/regional
```

`--min-population 10000` e `--limit 100000` permitem gerar seleções intermediárias. O limite padrão é zero, significando sem corte. Nos relatórios, contagens por país e categoria se referem à seleção antes de um eventual `--limit`.

As fontes GeoNames mudam diariamente. Os relatórios contêm SHA-256 dos ZIPs utilizados. O mapa base está fixado no commit `c79b4df9626dd0c05c937a96dc836c8af151517d`. Com os mesmos arquivos, o conteúdo dos mapas é determinístico; o tempo medido no relatório pode variar.

O pacote offline inclui os mapas prontos e o código de geração. Os ZIPs brutos GeoNames não estão incluídos; os comandos acima permitem baixá-los novamente. Esses downloads futuros podem ter conteúdo diferente do snapshot utilizado.

## Validação e limites

`verify-browser.cjs` abre o mapa em Chromium por servidor local, bloqueia requisições à internet e verifica desenho de rótulos em seis áreas. Paraibuna é desenhada pelas versões ampliadas e não aparece no original no mesmo enquadramento. `browser-results.json` registra tempos, heap JavaScript, nomes desenhados e erros. Os números dependem da máquina, cache e execução; heap JavaScript não é memória total do processo.

Na execução comparativa inicial: abertura do original em 0,75 s; 226 mil em 1,00 s; cinco milhões em arquivo único em 12,10 s; cinco milhões regional em 0,66 s. Após navegar pelas seis áreas, o heap JavaScript foi aproximadamente 6 MB, 40 MB, 712 MB e 18 MB, respectivamente. As versões completa única e regional desenharam as mesmas contagens de nomes em cada uma das seis áreas testadas. Não houve erros JavaScript ou requisições à internet. Os resultados podem variar em novas execuções.

Uma verificação independente percorreu todos os arquivos regionais e comparou cada array com o bundle completo: igualdade confirmada, total de 5.001.074 registros. O resultado está em `data-integrity.json`.

O layout é próprio, não uma reprodução do algoritmo privado do autor. A validação é amostral e não uma inspeção de cinco milhões de nomes. A versão regional requer testes adicionais de cache/instalação se incorporada a um produto offline existente. O gerador e o demo são uma entrega funcional para avaliação e integração.

## Fontes e licenças

- [README tiny-world-map](https://github.com/tinyworldmap/tiny-world-map/blob/gh-pages/README.md)
- [Histórico publicado](https://github.com/tinyworldmap/tiny-world-map/commits/gh-pages/)
- [Issue #7: gerador não aberto](https://github.com/tinyworldmap/tiny-world-map/issues/7#issuecomment-2069272853)
- [Issue #12: projeção e inclusão de cidades](https://github.com/tinyworldmap/tiny-world-map/issues/12#issuecomment-2727407837)
- [GeoNames: downloads](https://download.geonames.org/export/dump/), [formato e seleções](https://download.geonames.org/export/dump/readme.txt), [códigos de categorias](https://www.geonames.org/export/codes.html)

Base tiny-world-map/OSM: ODbL, preservada em `vendor/TINY-WORLD-LICENSE`. Dados adicionais GeoNames: CC BY 4.0; atribuição incluída no mapa. Leaflet: BSD-2-Clause, preservada em `vendor/LEAFLET-LICENSE`. O código novo deste pacote (`build.py`, `regional.py`, `tile-index.js`, `regional-loader.js`, demo e verificação) está disponível sob MIT; veja `LICENSE`. Redistribuir o mapa exige preservar atribuições e observar as licenças dos dados.
