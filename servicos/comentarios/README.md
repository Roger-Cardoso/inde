# Comentários e reações do INDE

O Worker e as migrações vêm do serviço de comentários do UniLit. O INDE consome
uma implantação existente pela origem HTTPS informada na aba **Site**. Cada
instalação usa sua própria base D1 e a origem pública do Site.

O painel **Comentários** da janela de publicação usa o cliente nativo C++/GTK.
Oferece filtros, busca, paginação, aprovação, ocultação, retorno a pendente,
spoiler, exclusão confirmada e exportação privada. O mesmo painel pode ser aberto
no demonstrador `build-nativo/inde_comments_studio`. Veja a
[demo local](../../docs/validacao/evidencias-comentarios-studio-2026-12-03/DEMO.md).

O ponto de entrada é `src/worker.mjs`. Aplique as quatro migrações em ordem ao
banco ligado como `DB`. Configure `SITE_ORIGIN` com a origem HTTPS do Site.
O Worker usa os segredos `ADMIN_TOKEN`, `IP_HASH_SECRET` e
`TURNSTILE_SECRET_KEY`. O INDE recebe somente a chave pública do Turnstile e
a URL do Worker na configuração do Site.

A sincronização do catálogo usa a credencial local já adotada pelo Studio em
`~/.config/literature/comments-admin.json`, com os campos `api_url` e
`admin_token`. Para atualizar as discussões, prepare e envie o catálogo, confirme
a implantação na aba **Catálogo do Site** e use **Sincronizar discussões**. O
manifesto usado nessa ação vem da geração pública correspondente ao recibo.

## Implantação no serviço existente

`implantar.py preparar --pasta PASTA_NOVA` prepara Worker, migrações e
configuração pública a partir da credencial privada existente. O plano contém
hashes e destino, sem segredos. `implantar.py aplicar --pasta PASTA
--plano-sha256 HASH` exige o hash exato, confere artefatos e destino, registra a
implantação anterior e exporta backup privado do D1 antes das migrações. Requer
Wrangler autenticado. O backup fica fora do checkout, junto da credencial.

As decisões nativas enviam a revisão da mensagem; PATCH e DELETE recusam uma
revisão desatualizada. O painel exige `/health` com `ready: true` e
`moderation_revision: true`. A cópia privada recebe permissão 600 e não integra
o pacote Pages. Não colocar credenciais ou backups de mensagens no repositório.

Em 3 de dezembro, a implementação e os ensaios locais passaram. Após reiniciar
o Codex, o MCP oficial implantou o candidato no Worker existente, preservando os
segredos. As três migrações já estavam aplicadas. Saúde, CORS, autenticação e
conexão GTK nativa por leitura passaram. A rodada global permanece adiada.
Ver o [relatório](../../docs/validacao/VALIDACAO-COMENTARIOS-STUDIO-2026-12-03.md)
e o [checkpoint](../../docs/validacao/RETOMADA-COMENTARIOS-CLOUDFLARE-2026-12-03.md).

## Gerenciador nativo de serviços

A aba **Serviços** instala D1, Turnstile e Worker pelas APIs nativas, usando OAuth
próprio do INDE. Ela também localiza serviços, prepara atualização com backup e
reconecta computadores com credenciais individuais. O pacote do aplicativo leva
o módulo e as quatro migrações; Codex, MCP, Node e Wrangler não são dependências
desse fluxo de execução.

A credencial de cada computador tem somente seu hash no D1. O valor fica no
Secret Service do desktop. Moderação e sincronização resolvem a conexão por API;
o arquivo privado legado continua aceito quando não há conexão gerenciada.
Workers Admin é necessário para criar um Worker; Editor atende à atualização de
um existente. O gerenciador confere essa distinção antes da instalação.

Veja o [contrato do gerenciador](../../docs/arquitetura/GERENCIADOR-SERVICOS-PUBLICACAO.md)
e a [demo utilizável](../../docs/validacao/evidencias-servicos-cloudflare-2026-12-04/DEMO.md).
O serviço existente de Literatura não foi migrado automaticamente para o novo
modelo. O teste real de 4 de dezembro usa recursos próprios com nomes fictícios.
