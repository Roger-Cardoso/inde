# Gerenciador nativo de serviços — validação de 4 de dezembro de 2026

A primeira entrega integra **Serviços** à janela de publicação. O INDE autentica a conta Cloudflare com OAuth próprio, instala o serviço, associa sua API e chave pública ao Site e reconecta outro computador com credencial individual. A execução nativa usa C++/GTK, libsoup e Secret Service; não chama Codex, MCP, Node ou Wrangler. A rodada global continua adiada.

## Escopo implementado

- Autorização por navegador com PKCE S256, estado aleatório, callback em loopback, cancelamento, renovação e desconexão da conta.
- Cofre do desktop para OAuth, proteção e moderação; metadados privados por serviço e compatibilidade com a credencial legada.
- Plano confirmado por hash, recursos identificados, recibo por etapa e recuperação de falhas, inclusive perda da resposta após criar D1 ou Turnstile.
- D1, quatro migrações, Turnstile, upload multipart do Worker, rota workers.dev e agendamento.
- Credenciais individuais revogáveis, configuração pública reconhecível no D1 e descoberta por conta/origem/bindings.
- Atualização de serviço anterior com backup privado, migrações ausentes e herança dos segredos.
- Integração com a configuração do Site e com os consumidores existentes de moderação e sincronização.

## Ensaios locais

O emulador do plano de controle fica exclusivamente em loopback. O Worker e o SQLite executados são reais; apenas o provedor e a validação Turnstile são simulados e identificados na demo.

| Conferência | Resultado |
| --- | --- |
| Worker | 21 testes passaram, incluindo revisão concorrente, credenciais ativas/revogadas, recusa de hash usado como token e compatibilidade legada |
| Implantador anterior | Sete testes passaram após incluir a quarta migração |
| Gerenciador nativo | Instalação, reconexão, revogação, preservação do segundo computador e atualização de serviço anterior passaram |
| Autorização insuficiente | Editor é recusado antes de criar D1/Turnstile; o fluxo pede permissão de criação |
| Falhas provocadas | Respostas perdidas de D1 e widget e falha no upload retomaram sem duplicar recursos |
| Backup anterior | Exportação privada restaurada em SQLite na memória, com mensagem e três migrações anteriores presentes |
| Dependências de execução | Os processos do gerenciador rodaram com `PATH=/nonexistent` no ensaio nativo |
| GTK | Abertura, PKCE, cancelamento de plano, confirmação, configuração do Site, moderação, desconexão Cloudflare e moderação subsequente passaram |
| Persistência no Projeto | Evento de conexão pronta associado ao Site pela janela real; configuração recuperada em outra abertura do Projeto fictício |
| Cliente de moderação existente | Saúde, decisões, revisão, busca, exportação privada e exclusão passaram com HTTP nativo e PATH vazio |
| Gravação privada | Arquivo 600, permissões da pasta existente preservadas e symlink recusado |
| Publicação existente | Testes nativos de serviço e catálogo passaram em fixtures novas |
| Distribuível em staging | Configuração OAuth pública, módulo e quatro migrações presentes, sem segredo do cliente |

O ensaio de persistência injeta explicitamente o evento de serviço pronto para conferir a ligação entre painel e Projeto. Ele não é apresentado como instalação remota pela janela principal. O percurso gráfico completo usa o mesmo painel no demonstrador nativo.

## Autenticação e validação reais

O usuário cadastrou o Client ID público `0b58489db3d5581f44a2c41dbb5947e4`. A autorização própria do INDE concluiu, foi gravada no cofre e carregou a conta. Uma reabertura carregou a sessão salva sem novo consentimento. O cliente nativo descobriu `literature-comments` e consultou suas três migrações por leitura.

O cliente permanece privado. A autorização para usuários externos à conta responsável depende de promover o cliente OAuth com os requisitos oficiais de identidade e domínio; isso não foi feito nesta rodada.

O usuário aprovou um plano separado para testar criação real, SHA-256 `314328ef06c8a328bcac7aaa3aeabb1d11be8e2e61d97a791eb56190371d2288`. O gerenciador nativo aplicou esse plano com a autorização no cofre:

| Recurso de teste | Identificador |
| --- | --- |
| Conta | `808967f73ec805cd40ae5a89c04ff486` |
| Worker | `inde-comments-test-20261204` |
| API | `https://inde-comments-test-20261204.literature-comments.workers.dev` |
| Site fictício autorizado | `https://farol.inde.invalid` |
| D1 | `inde-679d4f4aed0429059f8a5f06` — `bf956daf-22eb-481c-acda-984d39f19b60` |
| Turnstile, chave pública | `0x4AAAAAAGfwMBUgU0LQoK02` |
| Versão ativa | `d4b572e5-dade-4cc2-90b0-fb0b5e467d50` |
| Implantação | `cde992fd-5ff7-4ff7-920b-2a7c5c5f613a`, 100% |

Após a instalação, um perfil novo, sem credenciais locais, autorizou o mesmo cliente, descobriu esse serviço e cadastrou outra credencial no cofre. A moderação conectou ao endpoint real e carregou a fila vazia. O fechamento final enviou `WM_DELETE_WINDOW` somente à janela observada. O D1 confirmou quatro migrações, duas credenciais ativas e zero comentários. A chave pública foi recuperada da configuração do serviço, sem recuperar segredos do Worker.

Os recursos de teste foram mantidos e estão identificados no recibo. Não há Site fictício publicado em `.invalid`; portanto, esta rodada não apresenta um desafio Turnstile real resolvido por leitor em uma página publicada. O backend de produção continua validando Turnstile normalmente, sem o stub utilizado no fixture.

## Preservação e tentativas intermediárias

O serviço `literature-comments` permaneceu na implantação `69d871ba-6fe2-48b4-a531-d06b2069f5c7`, versão `69d41be0-3083-4c4e-9308-6e357ef43e84`. Seu D1 conservou contagem de mensagens, sequência máxima e revisão máxima observadas antes do ensaio. Nenhuma mensagem real foi criada, moderada, exportada ou excluída. Não houve publicação Pages, commit ou rodada global.

As tentativas intermediárias estão preservadas:

- O primeiro ensaio do cofre isolou uma falha ao descarregar libsecret após registrar tipos GObject. A biblioteca agora permanece residente; gravação, leitura e remoção sintéticas passaram. Três chaves sintéticas deixadas pelas tentativas interrompidas foram removidas após conferir aplicação, prefixo e valor exato. Credenciais de OAuth e serviço não foram removidas.
- O cadastro inicial não permitia todos os escopos solicitados. Os IDs de permissão foram conferidos; a autorização passou após alinhar o cliente.
- Workers Editor permitiu leitura e atualização, mas a criação do Worker recebeu 403. D1 e Turnstile já tinham sido criados. O diagnóstico inicial que atribuía essa recusa ao Turnstile foi corrigido: a recusa era no upload de um Worker novo. Após habilitar Workers Admin e renovar o consentimento, a mesma instalação retomou e concluiu. O gerenciador passou a verificar a permissão antes de criar recursos.
- O primeiro roteiro de fechamento usou um atalho global e pode ter fechado o navegador em vez do INDE. As autorizações foram recebidas, mas essas tentativas não contam como passe de fechamento. O roteiro final usa mensagem direcionada à janela; a retomada e a reconexão passaram com encerramento normal.
- Xvfb informou ausência de DRI3 em ensaios isolados. O renderizador Cairo foi utilizado. Não houve Gtk-CRITICAL no percurso final.

## Evidências e limites

Pasta: `evidencias-servicos-cloudflare-2026-12-04/`. Os principais registros são `native-final-verified/resultado.json`, `gtk-demo-final/resultado.json`, `gtk-oauth-retomada/resultado.json`, `gtk-real-reconnect/resultado.json`, `project-ui.json`, `native-cloudflare-readonly.json`, `native-real-final.json`, `real-install-plan.json.receipt.json`, `remote-readback.json`, `install-stage.json` e o manifesto da entrega. Perfis privados não integram o manifesto.

Ver [demo utilizável](evidencias-servicos-cloudflare-2026-12-04/DEMO.md) e [contrato, componentes e limites](../arquitetura/GERENCIADOR-SERVICOS-PUBLICACAO.md). A validação cobriu Linux/GTK e perfis limpos no desktop existente; não equivale a uma instalação em sistema operacional novo, à portabilidade Windows ou ao aceite humano de ergonomia.
