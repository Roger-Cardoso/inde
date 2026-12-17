# Correção GitHub — branch existente sem arquivos

Data: 2026-12-04. Checkout `obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Continuação da conexão GitHub nativa. Rodada global adiada.

## Sintoma e causa confirmada

O usuário apagou os arquivos do antigo site em `Roger-Cardoso/Literature`, mantendo o repositório. O INDE mostrou “Repositório, branch ou recurso indisponível. Confira a seleção de repositórios da GitHub App.”

A leitura real pelo próprio cliente nativo confirmou:

- `main` existe e aponta para `bfd9eaf80d978c776a1029fcbf4b232d80ffd068`.
- O commit aponta para a árvore vazia SHA-1 `4b825dc642cb6eb9a060e54bf8d69288fbee4904`.
- O endpoint GET da árvore retorna 404; repositório, ref e commit são acessíveis.
- A conta continua com acesso de escrita; a leitura de Actions funciona; Pages continua configurado como workflow.

O transporte pressupunha que toda árvore de um commit poderia ser listada pelo endpoint Trees. O 404 foi traduzido pela mensagem genérica, sugerindo indevidamente um problema de seleção da App. A fixture inicial tinha árvore vazia representada como 200, e os seis testes anteriores não cobriam uma branch existente com todos os arquivos removidos.

## Correção

`cpp/pages_transport.cpp` reconhece a identidade da árvore Git vazia canônica depois de ler ref e commit. Só nesse caso usa uma lista vazia de arquivos, sem depender da resposta de Trees. A comparação informa que a branch está sem arquivos e que o histórico será preservado.

Na primeira criação de árvore desse envio, omite `base_tree` e envia os arquivos revisados; o novo commit continua usando o HEAD atual como pai e a atualização da ref continua com `force=false`. Nas árvores subsequentes do mesmo envio, a base não vazia volta a ser usada. Um 404 de qualquer árvore não vazia continua recusando comparação e envio antes de novas escritas. Não há fallback genérico que possa interpretar conteúdo desconhecido como ausência de arquivos.

A [documentação oficial de Git Trees](https://docs.github.com/en/rest/git/trees) permite criar árvore sem `base_tree`, composta somente pelas entradas fornecidas. O comportamento específico do GET para a árvore vazia acima foi observado ao vivo nesta conta; não é uma inferência baseada apenas na documentação.

## Verificação

- Novo teste reproduziu antes da correção exatamente a mensagem enviada pelo usuário (`empty-tree-before.log`).
- Gate de sete testes nativos aprovado, 38,01 s: mantém a cobertura anterior e acrescenta branch esvaziada, revisão sem escrita, todas as mudanças como criações, envio local, primeiro POST sem base vazia e recusa de 404 posterior em árvore não vazia.
- Asserção adicional verifica que o commit novo tem exatamente o commit de exclusão como pai; aprovada em execução focal de 5,58 s.
- Comparação real pelo bridge corrigido, usando uma amostra fictícia local e apenas GET em Literature, aprovada: 40 criações propostas. Nenhum envio executado. Essa amostra é instrumento técnico, não conteúdo escolhido pelo autor para publicação.
- Compilação do bridge aprovada. Os dois testes obrigatórios de desktop e instalação passaram na montagem do novo candidato.
- Novo pacote extraído e verificado: 144 hashes internos, HOME/D-Bus privados, binário instalado real, geração do catálogo e retorno/reabertura aprovados. PATH somente com Python, xdg-open e zip. Nenhum acesso real a provedores nessa conferência do pacote.

## Candidato atualizado e uso

`build-nativo/distribuicao/INDE-linux-x86_64-github-arvore-vazia-20261204.tar.gz`, 144 arquivos. SHA-256 `bc05cbf1bbd56df34d0611654dc61d74b8234a8200cfe4bc0476e902481611db`. O pacote anterior permanece preservado.

No checkout, o bridge compilado já contém a correção. Refaça **Comparar com GitHub**; não reutilize uma revisão anterior. Quem usa o pacote extraído deve abrir o candidato atualizado. Não é necessário recriar o repositório, adicionar README nem autorizar novamente a conta para resolver este caso.

Não foi realizado push real, alteração de Pages, restauração de arquivos antigos ou modificação dos comentários. O próximo envio deve usar o Site escolhido pelo autor e sua comparação/confirmação próprias. Rodada global e qualificação em outra máquina permanecem pendentes.

Evidências em `evidencias-github-nativo-2026-12-04/`: `empty-tree-real-review.json`, logs `empty-tree-*`, recibo e manifesto atualizado. O probe real detalhado continua no diretório privado ignorado `real/`.
