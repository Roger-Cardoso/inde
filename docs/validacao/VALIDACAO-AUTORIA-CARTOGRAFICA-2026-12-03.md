# Autoria cartográfica — validação pontual de 3 de dezembro de 2026

Escopo: concluir a passagem do recorte do atlas para uma região editável no Projeto, criar regiões novas e transferir regiões entre Projetos. A rodada global permanece adiada. Esta entrega é implementação e validação técnica local; não representa aceite humano nem publicação.

## Comportamento entregue

- **Mapas → Nova região…** cria um referencial local vazio com nome e dimensões explícitos. **Novo elemento…** cria um ponto, linha ou área inicial, com nome e vínculo narrativo opcional escolhido pelo autor. A edição usa arraste, coordenadas, inserção/remoção de vértices e o histórico de traçado existente.
- **Mapa real → Criar região deste recorte…** prepara a geometria visível, respeitando enquadramento, nível de detalhe, camadas e filtros. Cancelar não grava região. Confirmar cria referência imutável, região de trabalho e inserção, na mesma transação. A vista do atlas é preservada na passagem para a composição. **Ver região** calcula seu enquadramento pela geometria, também no antimeridiano.
- **Transferir região…** guarda um pacote `.inde-regiao`; **Importar região…**, no destino, exige revisão e confirmação. A região e suas feições recebem novas identidades. Referência comparável, nomes, coordenadas, origem e inserção selecionada acompanham o pacote. A região selecionada no editor **Região vetorial** também pode ser transferida; a importação ocorre na composição.
- Vínculos narrativos do pacote exigem decisão explícita de importar sem vinculá-los às entidades do outro Projeto. Nenhuma entidade é criada ou associada por inferência. Os identificadores anteriores permanecem anotados para consulta.
- Os seletores de importação e transferência têm a janela do INDE como pai, são modais e acompanham a vida do botão que os abriu. A troca de Projeto ou uma revisão cartográfica desatualizada invalida a preparação.

O [contrato de autoria](../arquitetura/CARTOGRAFIA-AUTORIA-REGIOES.md) descreve formato, precisão decimal, proveniência, remapeamento, compatibilidade e limites. A [demonstração utilizável](evidencias-autoria-cartografica-2026-12-03/DEMO.md) fornece os dois Projetos fictícios e o lançador.

## Ensaios nativos

Build `Release`, C++20, com `-Werror`, do aplicativo e dos alvos pontuais. O executável `inde_region_authoring_tests` recebeu uma pasta nova e o acervo real de seis camadas. O ensaio final tem 14 grupos:

| Grupo | Resultado verificado |
| --- | --- |
| Recorte exato | Retângulo visível, anel interno, rótulo sem caminhos e ocultação por zoom. |
| Antimeridiano | Preservação de elementos nas duas margens. |
| Enquadramento | Câmera calculada pela geometria, Mercator e esfera, incluindo antimeridiano. |
| Orçamento do recorte | Recusa integral acima de 1.000 feições; sem truncamento. |
| Pacote | Preparação sem escrita, ida e volta exata de coordenadas, recusa de adulteração e JSON profundo. |
| Origem e concorrência | Referência imutável, derivação editável e recusa de revisão antiga. |
| Compatibilidade | Migração transacional da extensão cartográfica e leitura das regiões anteriores. |
| Criação | Região vazia; novo elemento com vínculo narrativo explicitamente escolhido. |
| Transferência | Decisão de vínculos exigida, rollback integral, novos IDs e geometria/nome/origem preservados. |
| Referência transferida | Retrato comparável e feições de origem conservados. |
| Editor regional | Adaptação das regiões já cadastradas, preservando unidades e nomes. |
| Orçamento acumulado | Criação e edição não podem ultrapassar 150.000 vértices; recusa não altera revisão/epoch. |
| Acervo real | Recorte de Salvador preparado das seis camadas e adotado como região editável. |
| Persistência | Salvar, fechar e reabrir os dois Projetos; integridade SQLite e chaves estrangeiras. |

Comandos, a partir da raiz:

```bash
cmake --build build-nativo --target inde-especial inde_region_authoring_tests inde_earth_render_tests -j2
build-nativo/inde_region_authoring_tests PASTA_NOVA --atlas /home/roger/Documents/Projects/mapa
build-nativo/inde_earth_render_tests
```

Evidência final: [build](evidencias-autoria-cartografica-2026-12-03/build-camera.log), [14 grupos](evidencias-autoria-cartografica-2026-12-03/native-camera.log) e [regressão do renderizador do atlas](evidencias-autoria-cartografica-2026-12-03/earth-render-final-result.json). Os alvos foram executados diretamente; não foi disparado CTest global.

## Conferência gráfica

O roteiro `tests/project_file/check_cartographic_authoring.py` usa eventos reais de teclado e ponteiro no display `:0`. O observador captura controles, foco, seletores e estado da composição; não chama os handlers para fabricar alterações. As verificações de banco são consultas SQLite em modo de leitura. Os Projetos são cópias fictícias e usam perfil, dados, cache e área privada separados. O acervo é somente consultado.

A sessão usa X11/Cairo, seletor nativo local e `G_DEBUG=fatal-criticals`. O percurso confere:

1. Cancelamento de nova região sem alteração; recusa de nome vazio; confirmação da criação.
2. Novo elemento sem entidade, edição de coordenada, desfazer/refazer e arraste de vértice persistido.
3. Exportação de pacote autocontido pelo seletor modal com pai correto.
4. Preparação/cancelamento de recorte sem gravação; confirmação com referência congelada e região editável; preservação da câmera e uso de **Ver região**.
5. Confirmação do `.inde` de origem e encerramento normal.
6. Cancelamento do seletor e da prévia no destino sem criação; importação com nova identidade e geometria exata.
7. Recusa de pacote com vínculos até decisão explícita; nenhuma entidade criada ou vinculada no destino.
8. Confirmação do destino, encerramento, reabertura e recuperação do traçado.
9. Ausência de `CRITICAL`, `WARNING` e aviso de seletor sem pai nos logs finais.

Resultado e checkpoints: [resultado.json](evidencias-autoria-cartografica-2026-12-03/gtk-validado/resultado.json). Capturas: [recorte editável](evidencias-autoria-cartografica-2026-12-03/gtk-validado/06-recorte-editavel.png), [enquadramento da região](evidencias-autoria-cartografica-2026-12-03/gtk-validado/06b-enquadrar-regiao.png), [região recebida](evidencias-autoria-cartografica-2026-12-03/gtk-validado/07-regiao-importada.png), [decisão sobre vínculos](evidencias-autoria-cartografica-2026-12-03/gtk-validado/08-vinculos-pendentes.png) e [destino reaberto](evidencias-autoria-cartografica-2026-12-03/gtk-validado/10-destino-reaberto.png). A rodada terminou com código zero, sem os diagnósticos GTK procurados nos três logs de aplicativo.

O recorte gráfico segue as camadas ativas na sessão. A amostra nativa de Salvador cobre as seis camadas; não se afirma que todas estavam ativas no recorte gráfico. A transferência do editor regional e a comparação da origem transferida foram verificadas pelo serviço nativo, sem um percurso gráfico separado desses dois casos.

## Defeitos e tentativas intermediárias preservados

- A primeira ida e volta de JSON expôs perda de precisão quando os caminhos eram interpretados e serializados novamente pelo serializador genérico. O pacote agora transporta a codificação decimal de geometria sem essa conversão. O ensaio compara coordenadas exatamente.
- Um teste inicial comparava vetores ordenados por IDs diferentes; passou a localizar a feição da referência por `origin_id`. A correção foi no teste.
- A primeira preparação de arquivo único confundiu a pasta legada `.inde` criada pelo serviço com o destino de arquivo único. O empacotamento final usa nomes distintos `*-portatil.inde`.
- A primeira rodada GTK encontrou seleção identificada no mapa, mas sem objeto reconstruído no inspetor depois do render. O recebimento do frame agora recompõe a seleção pelo ID, inclusive para um elemento recém-criado.
- O roteiro precisou abrir o expansor de coordenadas, rolar até controles completamente visíveis e ativar o campo de caminho do seletor de abertura com Enter. São ajustes de navegação do ensaio. As tentativas interrompidas conservam logs e capturas.
- A rodada `gtk-entrega` passou antes da inspeção visual. As capturas revelaram uma câmera fixa herdada do piloto geográfico. A adoção agora conserva a vista preparada, sem um reenquadramento automático; **Ver região** e a revelação explícita calculam a câmera pela geometria. A reconferência final é `gtk-validado`, acrescida da comparação da câmera e do ensaio de antimeridiano.
- As tentativas `gtk-pronto` e `gtk-confirmado` ajustaram a consulta de teste para distinguir referência congelada e região editável de mesmo nome, e a tolerância da câmera à precisão numérica do JSON de observação. A geometria persistida continua comparada exatamente por consulta SQLite; não se afrouxou esse critério.
- A legenda fixa que citava somente as fontes do piloto brasileiro foi substituída por orientação para a proveniência e as licenças da região selecionada.

As pastas intermediárias `demo`, `demo-final`, `demo-entrega`, `gtk`, `gtk-final`, `gtk-authoring`, `gtk-completo` e `gtk-entrega` são histórico técnico, não o caminho de entrada da demonstração final.

## Estado e limites

A base permanece `feature/inde-p5-single-file`, HEAD `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`, com alterações locais anteriores preservadas. Não houve commit nem publicação. As evidências e relatórios da correção GTK anterior foram mantidos: 48 arquivos documentais e de evidência tiveram seus hashes reconferidos, sem divergências. Seus hashes de fontes são históricos, pois arquivos de cartografia e observação evoluíram neste corte. O binário final tem SHA-256 `4645843bcf5f24752b93874d4e9b1e17729ab73bfd95d6fce6401b93f621adaf`.

O schema autoral permanece em 37. A extensão cartográfica passa a 2 quando grava os novos tipos; não há alegação de compatibilidade desses novos tipos com um binário antigo. A transferência é uma cópia de região, não uma migração completa do Projeto. Não leva mundo procedural, histórico de desfazer ou associação automática de entidades.

Limites: 32 MiB por pacote, profundidade JSON 64, 100 regiões incluindo referências, 1.000 feições/150.000 vértices por região, 40.000 vértices/256 partes por feição. O atlas conserva a cobertura e a simplificação das fontes. A composição mantém semântica e geometria, com apresentação própria.

Os ensaios são pontuais. Sanitizers, instalação limpa, rodada global e aceite humano não foram promovidos a concluídos. O [manifesto desta entrega](evidencias-autoria-cartografica-2026-12-03/manifesto.json) registra código, binários, documentação e artefatos finais.
