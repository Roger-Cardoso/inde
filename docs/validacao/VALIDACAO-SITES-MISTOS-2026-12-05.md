# Validação focal — navegação, novels e comics na publicação

2026-12-05. Checkout `obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Alterações anteriores preservadas. A rodada global permanece adiada; os 50 testes aqui são uma rodada focal do sistema de publicação, com dados fictícios.

## Falha da Obra com texto curto

A leitura do repositório remoto identificou `publicado/catalogo.json` com uma Obra, um capítulo, duas palavras e URL `/biblioteca/obra-1/`. `configuracao-site.json` declara origem `https://www.literatura.roger.cardoso.nom.br` e caminho base `/biblioteca`; CNAME repete esse domínio. O workflow envia `publicado/` como raiz do artefato Pages, sem criar uma pasta `biblioteca` dentro dele.

O conflito explica por que a home, que busca o catálogo relativamente, lista a Obra e o link absoluto dela procura uma pasta inexistente. A base HTML também encaminha os dados e o capítulo ao prefixo errado. Evidência sanitizada com os hashes Git dos arquivos: `evidencias-sites-mistos-2026-12-05/diagnostico-publicado.json`. Fontes: [catálogo remoto](https://github.com/Roger-Cardoso/Literature/blob/main/publicado/catalogo.json), [configuração](https://github.com/Roger-Cardoso/Literature/blob/main/publicado/configuracao-site.json), [workflow](https://github.com/Roger-Cardoso/Literature/blob/main/.github/workflows/inde-pages.yml) e [documentação oficial de domínios Pages](https://docs.github.com/en/pages/configuring-a-custom-domain-for-your-github-pages-site/about-custom-domains-and-github-pages).

A consulta HTTP direta ao domínio não pôde ser concluída: o ambiente não resolveu seu DNS. Não foi inferido o estado dos registros DNS nem o resultado da última implantação a partir disso. A causa dos caminhos foi demonstrada nos arquivos e reproduzida com site fictício: home lista a Obra; montar na raiz um pacote que aponta para um prefixo ausente produz 404 no clique. O mesmo exemplo, com texto de três palavras e montagem coerente, abre Obra e capítulo normalmente. Comprimento do texto e quantidade de Obras não foram a causa reproduzida.

Foi acrescentada validação do endereço de Pages no serviço, no gerador e nas entradas compatíveis. O formulário tem Ajustar caminho para GitHub Pages; no domínio próprio ele propõe a raiz, e no Pages padrão preserva o nome e as maiúsculas do repositório. O formulário precisa ser salvo e uma nova geração revisada antes do envio. O Projeto autoral e a publicação real não foram alterados nesta tarefa.

## Modelo com dois leitores

O fluxo anterior produzia um site comic separado e o catálogo incluía somente Edições de texto. Agora a aba Catálogo do Site permite selecionar também comics salvos. Novels e comics com a mesma identidade de Obra formam um único cartão e uma página com os dois caminhos. Uma Obra somente comic também funciona, sem exigir um Documento ou capítulo fictício. Os leitores conservam seus controles próprios e oferecem retorno à Obra/biblioteca.

A fonte incorporada foi incluída na conferência e revelou outra restrição: o contrato Pages não aceitava TTF/OTF, embora o comic pudesse exportá-las. O contrato nativo e o compatível Python agora as aceitam sob o mesmo manifesto e conferência de hashes. Não houve relaxamento para arquivos de autoria, bancos ou caminhos privados.

## Cinquenta testes

A [matriz nominal](MATRIZ-SITES-50-2026-12-05.md) contém 15 casos de modelo, 20 de geração/pacote e 15 percursos no Chrome real. Resultado final `rodada-02/resultado-50.json`: **50/50 passaram**, com fonte real no comic. Inclui seleção, revisão, conflitos, retirada/restauração, reabertura, Salvar como, transporte `.inde`, catálogo vazio, duas Obras, Obra mista, Obra somente comic, prefixos, dados adulterados, ZIP, hashes, leitura curta, progresso, preferências, foco, celular, transcrição com árabe e sons, modos de comic e retorno entre os leitores.

O roteiro do navegador usa CDP, ações DOM e eventos de teclado, em servidor HTTP somente local e perfil novo. As tentativas iniciais e as correções do próprio roteiro estão preservadas e descritas na matriz. Não se contam as repetições como testes adicionais. A última rodada não registrou exceções de página ou recursos públicos indisponíveis.

## Conferências complementares

- GTK real em display isolado: selecionar comic, impedir saída com rascunho, descartar, corrigir prefixo no formulário, salvar e gerar as duas mídias. Passou com `G_DEBUG=fatal-criticals`, sem Gtk-CRITICAL. Avisos DRI3 são do display virtual. As ações são emitidas nos widgets do gerenciador real.
- Regressões existentes de catálogo e composição por objetos: 15 testes passaram.
- Regressão existente de comic: 10 testes passaram.
- GitHub fictício local: oito testes passaram em 51,394 s, incluindo comparação e envio de novel, comic e fonte TTF, nova comparação sem mudanças e retirada revisada, preservando README e autoria fora de `publicado/`. Também foram conferidos login, renovação, cancelamento, negação, expiração, branch alterada/protegida, pacote adulterado, árvore vazia e resposta de confirmação perdida. O teste novo inicialmente comparou todo o exterior como imutável, incluindo o workflow cuja criação havia sido revisada; a expectativa foi corrigida para preservar os arquivos anteriores e admitir o workflow revisado. A regressão completa terminou aprovada.
- Pacote extraído: 144 arquivos do manifesto conferidos; publicador instalado gerou novel e comic com fonte, a partir de outro diretório e HOME privado, com somente `zip` no PATH. Não precisou de Codex, Node, Git, gh ou Wrangler para gerar o Site.

## Candidato e demonstração

Pacote: `build-nativo/distribuicao/INDE-linux-x86_64-sites-mistos-20261205.tar.gz`. SHA-256 `87b46b9a0b9a0db60d585ee53818415c1ba9c1f60c5e96aa5feb31bbea2ac2a2`. Candidatos anteriores preservados. O gate obrigatório de desktop/instalação passou na montagem. Recibo e resultado do publicador instalado estão nas evidências.

Demo: `python3 scripts/demos/abrir-site-misto.py`. Abre um `.inde` fictício com uma Obra nas duas mídias e outra disponível em comic fora da seleção. No INDE, abra Publicação e a aba Catálogo do Site. `--site` abre diretamente a prévia local dos dois leitores e mantém o servidor no terminal; Ctrl+C encerra. `--preparar` gera a demonstração sem abrir janelas; esse preparo foi conferido.

Não houve push real, alteração de DNS, mensagens de comentários ou credenciais, commit de fontes ou modificação de Projetos autorais. A correção disponível no INDE precisa de nova preparação e revisão antes de atualizar o site já publicado. Aceite humano, outro computador/OS e rodada global continuam pendentes.
