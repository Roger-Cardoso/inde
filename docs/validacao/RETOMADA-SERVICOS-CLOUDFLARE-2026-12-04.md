# Checkpoint: gerenciador nativo de serviços

Primeira entrega concluída em 4 de dezembro de 2026. Checkout `/home/roger/Documents/Projects/GitHub/INDE/obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`, com muitas alterações anteriores preservadas. Não houve commit ou publicação do aplicativo. A rodada global continua adiada.

## Estado entregue

Em **Publicação → Edição e Catálogo do Site → Serviços**, o INDE conecta a conta Cloudflare por OAuth próprio, prepara e confirma instalação, localiza serviço existente e reconecta o computador. O runtime é C++/GTK, libsoup e Secret Service. O módulo do Worker e as quatro migrações são incluídos na instalação. Não há dependência de Codex, MCP, Node ou Wrangler no runtime do gerenciador.

Código: `cpp/service_credentials.*`, `service_http.*`, `service_manager.*`, `services_ui.*`, `services_studio.cpp`, integração em `publication_ui.*`, resolução de credenciais em `comments_client.cpp`, `comments_ui.cpp` e `pages_transport.cpp`. O serviço usa `servicos/comentarios/src/worker.mjs` e `migrations/0004_moderator_devices.sql`, incluindo configuração pública reconhecível e credenciais individuais por hash.

## OAuth

Client ID público registrado pelo usuário: `0b58489db3d5581f44a2c41dbb5947e4`. Configuração em `recursos/servicos/cloudflare-oauth.json`. Callback `http://127.0.0.1:18391/callback`, Authorization Code + PKCE S256, sem segredo do cliente. Grants authorization_code e refresh_token.

Escopos: account-settings.read, user-details.read, workers-scripts.admin, d1.write, challenge-widgets.write e offline_access. A criação exige Workers Admin no produto; Editor atende a Workers existentes. O gerenciador recusa instalação com autorização insuficiente antes de criar recursos. O cliente OAuth permanece privado; não promover a público implicitamente.

Credenciais reais ficam no cofre do desktop. Os dois perfis isolados de validação estão em `docs/validacao/evidencias-servicos-cloudflare-2026-12-04/gtk-oauth-real-3/perfil` e `gtk-real-reconnect/perfil`. Os metadados privados desses perfis não entram no manifesto. Abrir o aplicativo em outro perfil ou computador deve obter sua própria autorização, sem copiar tokens desses ensaios.

## Recursos reais de teste autorizados

- Conta `808967f73ec805cd40ae5a89c04ff486`.
- Worker `inde-comments-test-20261204`.
- API `https://inde-comments-test-20261204.literature-comments.workers.dev`.
- Site fictício `https://farol.inde.invalid`.
- D1 `inde-679d4f4aed0429059f8a5f06`, UUID `bf956daf-22eb-481c-acda-984d39f19b60`.
- Widget, chave pública `0x4AAAAAAGfwMBUgU0LQoK02`.
- Implantação `cde992fd-5ff7-4ff7-920b-2a7c5c5f613a`, versão `d4b572e5-dade-4cc2-90b0-fb0b5e467d50`, 100%.
- Plano aprovado: `evidencias-servicos-cloudflare-2026-12-04/real-install-plan.json`; SHA-256 canônico INDE `314328ef06c8a328bcac7aaa3aeabb1d11be8e2e61d97a791eb56190371d2288`.
- Recibos públicos: `real-install-plan.json.receipt.json` e `real-reconnect-receipt.json` na mesma pasta.

A instalação foi realizada pelo próprio gerenciador nativo, com a autorização no cofre. O perfil limpo fez OAuth, descobriu o serviço, cadastrou credencial diferente e abriu a moderação. O D1 confirma quatro migrações, duas credenciais ativas e zero comentários. Os recursos de teste ficaram mantidos. Não os tratar como serviço do Site de Literatura nem apagá-los sem identificar os recursos exatos e o destino pretendido.

O Worker de Literatura existente permaneceu na versão `69d41be0-3083-4c4e-9308-6e357ef43e84` e no D1 `0f0a49b3-b823-43de-a469-8d9c4283d394`. Nenhuma mensagem real foi alterada. Não atualizar esse serviço automaticamente ao retomar.

## Conferência e uso

- [Relatório completo](VALIDACAO-SERVICOS-CLOUDFLARE-2026-12-04.md).
- [Contrato e limites](../arquitetura/GERENCIADOR-SERVICOS-PUBLICACAO.md).
- [Demo utilizável](evidencias-servicos-cloudflare-2026-12-04/DEMO.md), lançador `python3 scripts/demos/abrir-servicos-cloudflare.py`.
- Aplicativo compilado: `./Abrir-INDE-especial.sh`; gerenciador em Serviços na publicação.

Validado: compilação Release, 21 testes do Worker, sete do implantador, fluxos nativos com PATH vazio, perda de resposta e retomada, backup anterior restaurado em memória, revogação isolada, GTK, persistência no Site de Projeto fictício, cofre real, OAuth real, instalação real e reconexão real em perfil limpo. Ver manifesto e resultados finais. A simulação do plano de controle é explicitamente separada dos ensaios reais.

Limites conhecidos: Linux/GTK/Secret Service; cliente OAuth privado; backup HTTP atual limitado a 5 MB; seleção adicional necessária para domínio customizado com workers.dev desativado, contas grandes e primeira adoção de legado com widgets ambíguos. O Site `.invalid` não foi publicado e não serve de prova de um desafio Turnstile resolvido em página pública. Aceite humano, instalação em outro sistema operacional e rodada global não foram promovidos a concluídos.

## Continuação: candidato Linux e diagnóstico local

Concluído o corte de portabilidade no mesmo dia. Incluídos botão **Verificar ambiente**, comando instalado `inde --verificar-servicos` e checagem local antes de abrir OAuth. O diagnóstico não precisa de display, não inicia/desbloqueia o cofre, não consulta chaves, não cria perfil e não acessa a Cloudflare.

Candidato atual: `build-nativo/distribuicao/INDE-linux-x86_64-servicos-20261204-r2.tar.gz`, SHA-256 `0ba26cacb2e846c90fd982dcefdb39ced7dc0ddb50d4067da978f39fce978e66`. Inclui lançador, binário e recursos, manifesto de 143 arquivos e requisitos declarados. Bibliotecas do sistema não estão embutidas. A montagem é x86_64, Ubuntu 24.04/glibc 2.39; o cliente OAuth continua privado. A geração do Site depende de `zip`.

O candidato extraído passou com HOME e barramento D-Bus privados, PATH somente com Python, xdg-open e zip, geração de catálogo fictício e retorno/reabertura na sessão real do aplicativo. Detecção de cofre ausente/presente e migração removida passaram. O gate obrigatório de desktop e instalação passou. Nova conferência GTK do gerenciador e regressão nativa também passaram. O teste não equivale a sistema operacional novo ou outra máquina.

Ver [relatório do corte](VALIDACAO-PORTABILIDADE-SERVICOS-2026-12-04.md) e [guia de uso](../guias/SERVICOS-CLOUDFLARE-NO-LINUX.md). Fontes/binários mudaram; o manifesto inicial é histórico e o complementar é `evidencias-servicos-cloudflare-2026-12-04/manifesto-portabilidade.json`. Nenhuma chamada remota, atualização de serviço, publicação Pages, commit ou rodada global foi feita nesta continuação. A próxima validação de portabilidade deve usar o candidato em outra máquina compatível e sua própria autorização, sem transportar os perfis de ensaio. A promoção do cliente OAuth e a adoção do serviço real de Literatura continuam ações separadas.

Posteriormente, o [corte de publicação por objetos](RETOMADA-PUBLICACAO-OBJETOS-2026-12-04.md) corrigiu o bloqueio de preparação e produziu um candidato novo, `INDE-linux-x86_64-publicacao-objetos-20261204.tar.gz`. O arquivo `servicos-...-r2` deste checkpoint permanece histórico e não contém essa correção. O gerenciador e os recursos remotos não foram alterados por esse corte.
