# Checkpoint — GitHub nativo implementado e qualificado localmente

Data 2026-12-04. Checkout `/home/roger/Documents/Projects/GitHub/INDE/obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Muitas alterações anteriores preservadas; nenhum commit/push de fontes. Rodada global permanece adiada.

## Atualização vigente — correção de árvore vazia

O usuário apagou somente os arquivos de Literature e encontrou o erro genérico de recurso indisponível. A leitura real confirmou main no commit `bfd9eaf80d978c776a1029fcbf4b232d80ffd068`, com árvore vazia canônica `4b825dc642cb6eb9a060e54bf8d69288fbee4904`; GET Trees retornou 404 apesar de branch/commit acessíveis. Corrigido `pages_transport`: somente essa árvore é tratada como vazia, a primeira criação omite base_tree e conserva o commit atual como pai. Outros 404 continuam bloqueando. Revisões antigas precisam ser refeitas.

Sete testes focais aprovados (38,01 s); prova adicional de pai do novo commit aprovada. Comparação nativa real com amostra fictícia passou e propôs 40 criações, apenas GET, sem envio. Essa comparação técnica não é autorização de publicação da amostra em Literature.

Candidato vigente: `build-nativo/distribuicao/INDE-linux-x86_64-github-arvore-vazia-20261204.tar.gz`, SHA-256 `bc05cbf1bbd56df34d0611654dc61d74b8234a8200cfe4bc0476e902481611db`. O candidato anterior é histórico. O novo pacote também passou na conferência extraída com HOME/D-Bus privados. Relatório da correção: `docs/validacao/VALIDACAO-GITHUB-ARVORE-VAZIA-2026-12-04.md`. Usar esse relatório e o manifesto atualizado para continuidade. Rodada global segue adiada.

## Estado entregue

Cliente nativo GitHub App, painel GitHub dentro da Publicação, seleção persistente de repo/branch no Site e transporte por API Git com comparação, confirmação, recibo e consulta de Actions. Runtime sem gh/git/Codex/Node/Wrangler/MCP. Tokens somente no Secret Service, namespace por perfil. Desconectar é local. Configuração distribuída contém Client ID público `Iv23liyEujqvtF7SokAx` e slug `inde-github`. App privada; precisa rever disponibilidade para outras contas.

Principais arquivos: `cpp/github_client.*`, `cpp/github_ui.*`, `cpp/pages_transport.cpp`, `cpp/publication_ui.*`, `cpp/service_credentials.cpp`, `cpp/github_probe.cpp`, `cpp/github_studio.cpp`, `recursos/servicos/github-app.json`. CMake inclui gate `inde_github_checks`. Demo: `python3 scripts/demos/abrir-github-publicacao.py`, com API fictícia local e objetos Git reais em repositório isolado, mesma UI do aplicativo principal.

## Comprovação

- OAuth real próprio do INDE concluído para Roger-Cardoso. Nenhum código pendente.
- App instalada pelo usuário em Roger-Cardoso/Literature. Sessão nativa leu main, acesso push, Pages build_type workflow e nenhum workflow no diretório da branch. Consulta Actions real passou após o usuário informar ter habilitado Actions read. Metadados de instalação ainda não anunciavam esse campo; não inferir cobertura de repositórios privados.
- Seis testes nativos GitHub passaram; GTK gtk-03 completo passou, inclusive cancelar sem escrita, confirmar, recibo/consulta, desconectar e reabrir com destino preservado, sem Gtk-CRITICAL.
- 22 testes de publicação passaram; regressão Cloudflare no provedor fictício passou.
- Principal e bridge compilados, dois gates de instalação aprovados, candidato Linux extraído e conferido com HOME/D-Bus privados. Isso não é máquina limpa real.

Pacote `build-nativo/distribuicao/INDE-linux-x86_64-github-nativo-20261204.tar.gz`, SHA-256 `9398252e62edd8e67cf7bce145552289e243f544be46be8755a8a7e7aa4847fe`, 144 arquivos. Relatório canônico `docs/validacao/VALIDACAO-GITHUB-NATIVO-2026-12-04.md`; contrato `docs/arquitetura/PUBLICACAO-GITHUB-NATIVA.md`; cadastro `docs/guias/CADASTRO-GITHUB-APP-INDE.md`.

## Limites e próximo envio real

Nenhum push em Literature ou outro repositório real foi realizado. Não usar o Projeto fictício em main de Literature. O usuário autorizou a implementação e forneceu o destino; nenhuma comparação concreta com conteúdo autoral foi aprovada. Para publicar de verdade, selecionar explicitamente Projeto/Site e branch, preparar o catálogo, gerar a revisão nativa em leitura e obter confirmação pontual da revisão antes de enviar. Não presumir que instalar a App autoriza substituir o site existente.

A habilitação de Pages é Settings → Pages → GitHub Actions. Não pedir Administration write sem necessidade nova. Repositório precisa de primeiro commit. O workflow proposto é `.github/workflows/inde-pages.yml`, usa `publicado/`; legado pages.yml com marca conhecida é reutilizado. Outros workflows são preservados e apontados na revisão. Branch protegida e políticas GitHub podem impedir envio/deploy.

Perfil da validação real: `docs/validacao/evidencias-github-nativo-2026-12-04/real/perfil`, ignorado. Executar somente leituras adicionais, quando necessárias, com `python3 tests/project_file/run_real_github_login.py docs/validacao/evidencias-github-nativo-2026-12-04/real --inspect --repository Roger-Cardoso/Literature`. Não imprimir cofre, tokens ou listagem privada. O resumo público sanitizado é `real-readonly-summary.json`. Não copiar sessão ao Projeto ou pacote.

Comandos gráficos, D-Bus e sockets que exigirem sair do sandbox continuam exigindo aprovação pontual. Nenhum serviço Cloudflare, mensagem real ou configuração do desktop pessoal foi alterado nesta tarefa. Rodada global, aceite humano, outro SO e instalação em outro computador permanecem pendentes.
