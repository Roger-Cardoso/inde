# Catálogo de novels e comics da mesma Obra

O catálogo do Site possui duas seleções explícitas: `Site.catalog` escolhe uma Edição de novel por Obra e `Site.comics` escolhe os comics salvos deste Projeto. Cadastrar um comic não o publica. A interface reúne as duas escolhas na aba Catálogo do Site; salvar, descartar e preparar continuam passando pelo gerenciador nativo.

O campo opcional `comics` não é gravado quando vazio, mantendo a leitura de Sites anteriores. A extensão de publicação permanece no schema 3 e o schema autoral no 37. Um catálogo com comics usa o protocolo `inde.web.catalog` versão 3, para que consumidores antigos recusem a mídia que não conhecem. Catálogos de texto preservam as versões 1/2. O ponto de entrada Python encaminha a versão 3 ao publicador C++.

Na preparação, cada comic selecionado é conferido pelo ID e pela Obra proprietária. O retrato contém sua versão pública: texto, quadros e recursos usados, incluindo fontes de cobertura de idioma. Referências de cópia a Documentos e imagens sem uso são retiradas. Revisão do comic selecionado, seleção ou Site alterados invalidam o retrato; editar um comic fora da seleção não o invalida. Retirar um comic em uso exige removê-lo primeiro do catálogo. Salvar como e transporte `.inde` preservam os vínculos; credenciais não participam.

O publicador agrupa por identidade nativa da Obra, mesmo quando sua Edição de novel tem identidade pública importada. Uma mesma Obra recebe um cartão, uma página e os dois tipos de leitura. Os comics ficam em `<endereço-da-obra>/comic/<slug-do-comic>/`, com leitor, transcrição e recursos próprios. A página lista as versões de comic e o capítulo inicial da novel. O comic oferece retorno à Obra e à novel, quando disponível. Uma Obra sem novel recebe uma página estável `comic-<id-da-obra>` e não exige Documento, estrutura ou capítulo fictício.

Uma Obra somente comic não oferece download de novel nem controles de progresso de texto. A biblioteca identifica Novel, Comic ou Novel + Comic. Comentários da Obra continuam na página compartilhada; esta entrega não cria discussões por quadro ou sincronização automática entre adaptações.

O pacote inclui as duas mídias no ZIP e no manifesto de envio para Pages. TTF e OTF foram incluídas no contrato de arquivos públicos, além de WOFF/WOFF2. A revisão e o envio continuam conferindo hashes e a branch observada; retirar uma versão gera remoções revisáveis na próxima publicação, sem apagar arquivos fora da área pública gerenciada.

## Endereços do GitHub Pages

O instalador de Pages existente publica o conteúdo de `publicado/` como raiz do artefato. Com CNAME próprio para esse Site, o caminho base deve ficar vazio. No endereço padrão `<conta>.github.io`, o Site de Projeto usa o nome do repositório com a caixa original; um repositório `<conta>.github.io` usa a raiz. Publicação local ou em pacote mantém suporte a prefixos escolhidos para outros servidores.

`pages_base_path` calcula a combinação esperada. O botão Ajustar caminho para GitHub Pages aplica a proposta ao formulário; o autor salva e prepara novamente. A validação impede salvar/preparar/gerar um destino GitHub com combinação incompatível. Sites existentes são lidos sem alteração automática; é possível abrir o formulário e corrigir o caminho. Isso evita que a prévia, que monta o prefixo solicitado, esconda um erro que surgiria na raiz real do artefato Pages.

Validação: [relatório focal](../validacao/VALIDACAO-SITES-MISTOS-2026-12-05.md) e [matriz de 50 testes](../validacao/MATRIZ-SITES-50-2026-12-05.md).
