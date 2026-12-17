# Autoria e transferência de regiões cartográficas

Implementação local de 3 de dezembro de 2026. A rodada global permanece adiada.

## Entradas na interface

Em **Mapas**, a barra comum oferece **Nova região…**, **Importar região…** e **Transferir região…**. No atlas, **Criar região deste recorte…** prepara a região a partir do enquadramento carregado e dos filtros ativos. Preparar e cancelar não gravam a região no Projeto.

As regiões novas e os recortes usam a **Composição cartográfica**. Esse modelo aceita geometrias sem vínculo narrativo e conserva uma referência imutável para comparação. O editor **Região vetorial** continua acessível; sua região selecionada também pode ser transferida pela barra comum. A importação desse pacote ocorre na composição.

**Nova região** pede nome e dimensões de um referencial local vazio, de 1 a 2.000 km por eixo. **Novo elemento…** pede nome, tipo e um vínculo opcional com uma entidade existente. Gera um ponto, uma linha ou uma área inicial para edição por coordenadas e vértices. A criação cartográfica não cria entidades narrativas automaticamente.

## Recorte do atlas

O recorte usa o retângulo visível do canvas e os registros já carregados pelo leitor do atlas. Respeita camada, nível de detalhe, filtro de bioma e ADM2. Linhas e áreas são recortadas; anéis internos são preservados e coordenadas atravessando o antimeridiano são tratadas no referencial da vista. Rótulos sem caminho usam o centro geográfico registrado pela fonte.

A confirmação grava, na mesma transação, uma referência congelada, uma região de trabalho independente, seu retrato de origem e a inserção no mundo de regiões do Projeto. A região de trabalho pode ser editada e comparada com a referência. O acervo continua sendo lido sem alteração. Fontes e hashes dos manifestos das seis camadas acompanham a proveniência; o pacote não depende do caminho absoluto do acervo.

São mantidos nomes, identificadores externos, classes semânticas e coordenadas. Biomas, ecorregiões, lagos, curvas de nível, curvas de profundidade e rótulos têm tipos próprios. Cor e valor originais ficam nas notas. A composição usa sua própria apresentação, portanto não promete reprodução idêntica da imagem do atlas.

## Pacote `.inde-regiao`

**Transferir região** guarda um arquivo JSON autocontido. O autor abre o Projeto de destino, escolhe **Importar região**, revisa a preparação e confirma **Criar região no Projeto**. A transferência produz uma cópia independente; não remove a região do Projeto de origem.

O envelope tem `format: "inde-region"`, `version: 1`, `sha256` e `content`. O conteúdo inclui identidade do Projeto de origem, região com feições e geometrias, referência e retrato comparável quando presentes, centro/zoom e ancoragem/orientação/escala da inserção selecionada. Números geométricos usam strings decimais com precisão de ida e volta. O hash confere a integridade do conteúdo; não é assinatura de autoria.

Toda importação gera novas identidades de região, feições e inserção. A referência recebe novas identidades e as relações com sua derivação são remapeadas. Revisão e identidades anteriores permanecem na proveniência. Não há deduplicação automática de regiões repetidamente importadas.

Quando o pacote contém vínculos narrativos, a confirmação exige a decisão explícita de trazer nomes e geometria sem vincular às entidades do outro Projeto. Identificadores anteriores ficam anotados para consulta. Não se inferem equivalências entre entidades de Projetos distintos. O mundo completo, o terreno procedural e o histórico de desfazer não fazem parte do pacote.

## Persistência e compatibilidade

As escritas conferem a identidade do Projeto, a revisão da região e/ou o epoch do catálogo. Uma preparação desatualizada é recusada. A adoção usa transação SQLite e faz rollback integral em caso de erro. **Salvar** confirma as alterações no arquivo único `.inde`; fechar e reabrir deve conservar a região e o traçado.

O schema autoral permanece em 37. A extensão cartográfica aceita versões 1 e 2. Os tipos antigos continuam com os mesmos códigos 0–7; os novos usam 8–13. A extensão passa para 2 apenas ao gravar um novo tipo. Leitores antigos que aceitam somente a versão 1 devem recusar essa extensão, em vez de interpretar um tipo novo como antigo.

Limites deliberados: arquivo de até 32 MiB, JSON com profundidade máxima 64, até 100 regiões no catálogo incluindo referências, 1.000 feições e 150.000 vértices por região, 40.000 vértices e 256 partes por feição. Recortes vazios ou acima dos limites são recusados com orientação para aproximar ou reduzir camadas; não há truncamento silencioso. A cobertura e a precisão são as do acervo carregado, inclusive sua simplificação por nível de detalhe.

## Evidência e demonstração

O [registro de validação](../validacao/VALIDACAO-AUTORIA-CARTOGRAFICA-2026-12-03.md) separa ensaios nativos, percurso gráfico, tentativas intermediárias e limites. A [demonstração](../validacao/evidencias-autoria-cartografica-2026-12-03/DEMO.md) usa dois Projetos fictícios e os mesmos caminhos de interface do aplicativo.
