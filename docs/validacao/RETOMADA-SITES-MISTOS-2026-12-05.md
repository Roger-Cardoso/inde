# Retomada — Sites, novel e comic

Data 2026-12-05. Checkout `/home/roger/Documents/Projects/GitHub/INDE/obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Muitas alterações anteriores preservadas. Sem commit de fontes ou push real nesta entrega. Rodada global adiada.

## Diagnóstico real em leitura

Foram lidos os arquivos públicos de `Roger-Cardoso/Literature` pela conexão GitHub. O catálogo aponta `/biblioteca/obra-1/`, e a base HTML da Obra e do capítulo aponta `/biblioteca/obra-92b65009-0e65-4eef-8d2e-0ca753a03113/`. Configuração e CNAME usam `www.literatura.roger.cardoso.nom.br`; o workflow publica `publicado/` como raiz. O prefixo `/biblioteca` não corresponde à raiz do artefato do domínio próprio. Reprodução fictícia no Chrome confirmou home acessível e clique na Obra com 404 quando montagem e prefixo divergem. Texto curto com montagem coerente abre normalmente.

O HTTP público não foi confirmado: resolução DNS indisponível no ambiente. Não alterar registros DNS ou alegar que o site já foi corrigido. Nenhum envio real foi aprovado para esta correção. Os hashes Git dos arquivos observados estão no diagnóstico sanitizado das evidências.

## Implementação vigente

- `cpp/publication_service.*`: `Site.comics` opcional, seleção explícita, revisão e validação de endereço Pages; `pages_base_path` e `validate_pages_location`.
- `cpp/publication_catalog_ui.cpp` e `cpp/publication_ui.*`: escolha dos comics ao lado das Edições, salvar/descartar e botão Ajustar caminho para GitHub Pages. O ajuste muda o formulário; depois salvar e preparar novamente.
- `cpp/comic_model.*` e `cpp/comic_service.cpp`: retrato público sem referências privadas de cópia ou arte não usada, proteção da retirada de comic selecionado, validade da preparação.
- `cpp/literary_projection.*` e `cpp/literary_site.cpp`: catálogo versão 3 com comics, agrupamento pela mesma Obra, leitor comic em `<obra>/comic/<slug>/`, transcrição e retornos. Obras somente comic dispensam Documentos. Catálogos sem comics mantêm versões 1/2.
- `recursos/home.html` e `recursos/modelos/index-obra.html`: biblioteca e página com as mídias disponíveis; ocultação de opções de novel para comic exclusivo.
- `cpp/pages_transport.cpp` e `motor/pacote_pages.py`: TTF/OTF sob o contrato de arquivos públicos e hashes, permitindo fonte real do comic no envio. `cpp/comic_package.cpp` e `publicacao.py` validam a combinação de endereço Pages nas entradas compatíveis.

Extensão de publicação continua schema 3; schema autoral continua 37. Edições de novel e comics pertencem à mesma Obra por identidade; não há sincronização automática de adaptação, capítulos ou progresso. Comentários da Obra ficam na página comum; não há comentários por quadro nesta entrega.

## Evidência

Relatório `docs/validacao/VALIDACAO-SITES-MISTOS-2026-12-05.md`, matriz nominal `docs/validacao/MATRIZ-SITES-50-2026-12-05.md` e evidências `docs/validacao/evidencias-sites-mistos-2026-12-05/`.

Rodada 02: 50/50 casos distintos, sendo 15 nativos, 20 de pacote e 15 em Chrome. Os testes usam `cpp/site_publication_tests.cpp` e `tests/site/run_50.py`/`browser_flows.mjs`. Roteiro GTK complementar `tests/site/check_gtk.py` + `cpp/site_ui_smoke.cpp` passou para escolha/descarte, correção de endereço, salvamento e geração, sem Gtk-CRITICAL. Passaram ainda 15 regressões de catálogo/objetos, dez de comic e oito de GitHub fictício (51,394 s), incluindo envio/remoção de fonte e duas mídias com preservação dos arquivos externos ao pacote. Nenhuma conta real foi usada para escrita.

`tests/site/check_installed.py` conferiu os 144 arquivos e a geração mista no pacote extraído, com HOME privado, fora do checkout e somente zip no PATH. Binários instalados iguais aos do build. Candidato `build-nativo/distribuicao/INDE-linux-x86_64-sites-mistos-20261205.tar.gz`, SHA-256 `87b46b9a0b9a0db60d585ee53818415c1ba9c1f60c5e96aa5feb31bbea2ac2a2`. Gate obrigatório de desktop/instalação aprovado. Candidatos anteriores preservados.

## Uso e limites

Demo `python3 scripts/demos/abrir-site-misto.py` abre `.inde` fictício novo; `--site` abre prévia web; `--preparar` cria sem janelas e foi conferido. `--pasta` deve indicar uma pasta nova. Nenhum serviço real é instalado. Node/Chrome são ferramentas dos testes, sem dependência no publicador instalado.

Para o site autoral existente: abrir o Projeto escolhido, ajustar o endereço na aba Site, salvar, preparar o catálogo e comparar o envio. Antes de qualquer publicação real, mostrar a revisão concreta e obter confirmação pontual. Não publicar a demonstração em Literature. Não alterar Projetos autorais, comentários ou credenciais para fazer a demonstração funcionar. Aceite humano, outro OS/computador e rodada global continuam pendentes. Comandos gráficos/D-Bus/sockets fora da área permitida exigem aprovação pontual.
