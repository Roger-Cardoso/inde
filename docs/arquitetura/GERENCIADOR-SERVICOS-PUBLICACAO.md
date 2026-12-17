# Gerenciador de serviços de publicação

Primeira entrega de 4 de dezembro de 2026. O operador conecta sua própria conta Cloudflare pelo INDE. Codex, MCP, Node e Wrangler não participam do fluxo de execução nativo. A demo local usa Node somente para emular o provedor, explicitamente identificado na janela.

## Entradas e responsabilidades

**Publicação → Edição e Catálogo do Site → Serviços** apresenta conexão OAuth, contas, preparação de instalação, descoberta de serviço existente, confirmação/cancelamento do plano e revogação da credencial deste computador. Um Site ativo e salvo, com origem HTTPS, é necessário para instalar ou associar. A conexão pronta preenche a API e a chave pública e ativa comentários no Site, por atualização com controle de revisão. A geração e a publicação continuam explícitas.

`ServicesPanel` compartilha o gerenciador com o executável demonstrador `inde_services_studio`. A interface trabalha fora da thread GTK; o retorno usa Dispatcher e o navegador usa o ambiente original do desktop. A janela não abandona uma operação ou um plano em confirmação sem cancelamento.

O botão **Verificar ambiente** e o comando instalado `inde --verificar-servicos` executam a mesma checagem local. O comando é atendido antes da inicialização GTK e funciona sem display. A checagem lê os arquivos públicos do pacote e consulta o registro do barramento de sessão para reconhecer um provedor Secret Service ativo ou ativável, sem iniciá-lo, desbloqueá-lo ou consultar chaves. A presença de `xdg-open` não comprova o navegador padrão. O login recusa requisitos locais ausentes antes de abrir a autorização. O lançador instalado não cria um perfil apenas para esse diagnóstico.

O candidato relocável e seus requisitos estão descritos no [guia de outra instalação Linux](../guias/SERVICOS-CLOUDFLARE-NO-LINUX.md). O montador exige o gate desktop existente, usa `DESTDIR` e inclui recursos, manifesto e declaração das dependências do sistema. A geração do Site continua dependendo de `zip`; o gerenciador nativo não exige esse programa para instalar ou reconectar o serviço.

## Autenticação e estado privado

- `Configuration`: Client ID público do INDE incluído no distribuível; endpoints oficiais fixos em produção.
- `Manager`: Authorization Code + PKCE S256, nonce de estado, retorno apenas em loopback, duração limitada, cancelamento e renovação do token. Retornos com estado alheio são recusados. Nenhum segredo do cliente é embutido no executável.
- `Vault`: Secret Service/libsecret do desktop. Valores de OAuth, proteção e moderação ficam no cofre. O módulo libsecret permanece residente, pois GObject conserva seus nomes de tipos e callbacks.
- O perfil contém planos, recibos, backups privados e referências ao cofre, por serviço. O caminho considera XDG; credenciais não entram no Projeto ou na saída pública.
- Painel de moderação e sincronizador resolvem a credencial pela origem da API. O arquivo legado continua como alternativa de compatibilidade quando não há conexão gerenciada.
- O adaptador fictício exige configuração explícita em `INDE_SERVICES_DEMO_CONFIG`, restrita a loopback. Seu armazenamento por arquivos 600 é exclusivo da demo e não constitui o cofre de produção.

OAuth usa os escopos `account-settings.read`, `user-details.read`, `workers-scripts.admin`, `d1.write`, `challenge-widgets.write` e `offline_access`. O Client ID informado pelo responsável é `0b58489db3d5581f44a2c41dbb5947e4`. O cliente permanece privado nesta entrega; autorização de usuários de outras contas depende da preparação e publicação do cliente OAuth pelo responsável. O callback registrado é `http://127.0.0.1:18391/callback`.

## Instalação e retomada

Antes de criar recursos, o gerenciador confere a presença de Workers Admin (ou da permissão legada de escrita) na autorização concedida. Workers Editor serve para atualizar recursos existentes, mas não cria Workers novos.

O plano congela conta, origem, nome do Worker e hashes do módulo e das quatro migrações. A confirmação exige o hash do plano salvo e a correspondência do pacote. O recibo avança por etapas, sem armazenar valores secretos:

1. Conferir ou preparar o subdomínio workers.dev da conta.
2. Criar D1 com identidade própria do plano. Uma solicitação e sua recuperação são registradas para tratar perda da resposta.
3. Aplicar somente as migrações ainda ausentes e registrar cada uma.
4. Criar Turnstile para o domínio escolhido. A recuperação usa o identificador próprio do plano, preservando o recurso criado quando sua resposta foi perdida.
5. Enviar o Worker com os bindings e segredos, habilitar sua rota e configurar o agendamento.
6. Cadastrar a credencial deste computador, verificar saúde e leitura administrativa e guardar somente sua referência no perfil.

Operações interrompidas conservam os recursos já criados. Não há remoção automática de bancos ou widgets. O plano pendente é recuperado pela mesma conta, Site e nome do serviço. Se os arquivos do pacote mudarem antes da retomada, a operação é recusada para revisão. Os recursos remotos devem ser conferidos antes de descartar uma instalação parcial.

## Reconexão e serviço anterior

A descoberta confere origem e banco pelos bindings da conta e verifica a identidade do serviço em `/v1/health`. Um serviço com suporte às credenciais individuais recebe apenas uma nova credencial para aquele computador. A identidade do serviço deriva de conta, Worker e D1; o identificador da instalação é independente.

Um serviço anterior exige plano de atualização explícito. O gerenciador exporta o D1 para arquivo privado, registra seu hash e a implantação anterior, aplica as migrações ausentes e envia o módulo preservando os bindings secretos por herança estrita. A credencial compartilhada anterior continua compatível. Rollback do código não restaura dados do D1.

A migração `0004_moderator_devices.sql` cria a tabela de credenciais por instalação e uma tabela de configuração pública do serviço. A chave pública do Turnstile fica nessa configuração para ser reconhecida em um perfil limpo, sem depender de recuperar o segredo do Worker. O token é aleatório, fica no cofre e tem somente seu hash registrado no D1. Revogar um computador não troca a credencial das demais instalações. Desconectar a conta Cloudflare remove sua autorização local, preservando a credencial cotidiana de moderação.

## Limites desta entrega

- A interface e o armazenamento de senhas têm implementação Linux/GTK/Secret Service. Outros sistemas exigem adaptador de cofre e distribuição próprios.
- O cliente OAuth privado atende aos membros da conta que o cadastrou. A promoção pública e sua verificação de domínio não foram feitas implicitamente.
- A instalação real precisa de internet, conta com permissões e recursos Cloudflare disponíveis. Nenhum plano pago é ativado pelo gerenciador.
- A descoberta usa os nomes e bindings da conta; serviços com domínio customizado e workers.dev desativado exigem evolução da seleção do endpoint.
- Respostas HTTP, inclusive o download atual do backup, têm limite de 5 MB. Um backup maior interrompe a atualização antes da migração; download por streaming fica para evolução desse limite.
- A lista inicial de contas usa até 50 entradas; na primeira adoção de um serviço anterior, a proteção é procurada entre até 1.000 widgets. Se mais de um corresponder ao domínio e o serviço não tiver a configuração pública registrada, a operação é recusada para conferência. Contas grandes exigem paginação adicional e seleção explícita de widget.
- A rodada global e a publicação do aplicativo continuam separadas da demonstração e das verificações pontuais.

## Fontes oficiais

- [Cadastro e requisitos de clientes OAuth](https://developers.cloudflare.com/fundamentals/oauth/create-an-oauth-client/).
- [Endpoints OAuth](https://developers.cloudflare.com/fundamentals/oauth/integrate-with-cloudflare/).
- [Upload multipart de Workers](https://developers.cloudflare.com/workers/configuration/multipart-upload-metadata/).
- [Gerenciamento de Turnstile pela API](https://developers.cloudflare.com/turnstile/get-started/widget-management/api/).
- [Armazenamento de senhas por libsecret](https://gnome.pages.gitlab.gnome.org/libsecret/func.password_storev_sync.html).
