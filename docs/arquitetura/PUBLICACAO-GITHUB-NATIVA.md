# Publicação GitHub nativa pelo INDE

O painel GitHub integra a autorização do computador, seleção de repositório e branch e vínculo do destino ao Site. A comparação e o envio continuam no Catálogo do Site. Fonte, seleção editorial e configuração do Site pertencem ao Projeto; autorização pertence ao computador. O uso local do Projeto e a geração de pacotes continuam disponíveis sem uma conta GitHub.

## Autorização

`github_client` usa libsoup e o cofre Secret Service compartilhado com o gerenciador de serviços. A configuração distribuída contém somente Client ID e slug públicos. O fluxo de dispositivo abre a página oficial, mostra o código e permite cancelar a espera. Respeita os intervalos de polling, `authorization_pending`, `slow_down`, expiração e recusa. O código de dispositivo e os tokens não entram nos argumentos de processos, Projeto, Site público ou logs.

Access e refresh tokens ficam em `github.oauth`, sob o namespace privado do perfil. A renovação confere a identidade da conta antes de substituir a sessão. Device Flow não exige Client Secret na emissão nem na renovação. Desconectar remove a sessão deste computador; não revoga a instalação remota da App. A autorização remota pode ser revista nas configurações do GitHub.

A interface carrega apenas os repositórios acessíveis pelas instalações da App e pela conta conectada, com paginação e deduplicação. A seleção confere acesso de escrita e existência da branch. Destino, repositório, branch e, quando solicitado, endereço Pages padrão são salvos no Site com revisão otimista. Alterar o destino invalida a preparação e a comparação anteriores. A sessão não é transportada quando o Projeto muda de computador.

## Comparação e envio

O transporte chama a API Git nativamente: blobs, trees, commit com o HEAD revisado como pai e atualização de ref com `force=false`. Não invoca `gh`, `git`, Node, Wrangler, MCP ou Codex. O compactador `zip` continua sendo dependência da preparação do pacote.

A comparação lê a árvore completa, recusa resposta truncada e confere o manifesto e todos os hashes locais. Se o commit confirmado aponta para a árvore Git vazia canônica, o transporte reconhece que a branch existe e está sem arquivos, mesmo que o endpoint Trees retorne 404. Nesse caso lista uma publicação inicial e cria a primeira árvore do envio sem `base_tree`, mantendo o commit atual como pai. Outros 404 continuam sendo erros; não se interpreta uma árvore desconhecida como vazia. O plano registra HEAD, árvore, destino, hash do conteúdo público e cada criação, alteração e remoção. Somente o prefixo `publicado/` e o workflow nativo conhecido podem ser alterados. Um prefixo remoto existente sem manifesto reconhecido é recusado. Arquivos antigos dentro de uma publicação gerenciada podem ser removidos, sempre listados na comparação. Arquivos fora desse prefixo são preservados, exceto o workflow explicitamente incluído no plano.

Se houver `.github/workflows/pages.yml` com a marca `literature-studio-snapshot-v1`, o transporte reutiliza esse fluxo. Caso contrário propõe `.github/workflows/inde-pages.yml`, com a marca `inde-pages-native-v1`, branch selecionada e artefato `publicado/`. Não sobrescreve um `inde-pages.yml` de origem desconhecida. Outros workflows são preservados e apontados para revisão de convivência. O novo workflow usa checkout, configure-pages, upload-pages-artifact e deploy-pages oficiais. O nome do pacote inclui `github.run_id` e `github.run_attempt`; upload e deploy usam o mesmo nome. Assim, repetir um job não deixa a implantação ambígua quando existem pacotes de tentativas anteriores.

Enviar exige confirmar o plano atual. Antes de escrever, o transporte refaz a comparação e exige igualdade. Confere HEAD e conteúdo novamente durante o envio; uma corrida na branch exige nova revisão. Se a resposta da atualização da ref for perdida, consulta o HEAD para distinguir sucesso já aplicado. Um erro após criar blobs/trees pode deixar objetos Git sem referência; não significa alteração da branch. A implantação é consultada pelo commit e workflow registrados no recibo.

A consulta distingue envio, fila, andamento, cancelamento, tempo excedido, falha e publicação concluída. Em uma falha, informa que o site anterior pode continuar no ar, lista as tarefas e etapas que falharam e apresenta o registro do GitHub. A indisponibilidade desse detalhe não esconde o resultado da execução. A consulta não repete jobs nem solicita permissão adicional de Actions write.

Uma correção do workflow pode implantar o mesmo site a partir de outro commit. Para consultar essa recuperação, o transporte compara o SHA da árvore Git inteira de `publicado/` nos dois commits e procura a execução do HEAD atual. Só associa a nova execução ao conteúdo do recibo se essa árvore for idêntica. O manifesto isolado não basta; outra versão pública continua separada. Essa leitura não muda a branch nem o recibo. A sincronização de comentários mantém sua verificação própria do commit enviado.

A confirmação de envio fica acima do formulário e usa botões lado a lado, para continuar acessível quando a lista de alterações ocupa a área do Catálogo.

## Limites da primeira entrega

- Repositório e branch precisam existir, com um primeiro commit. Não cria repositório nem inicializa repositório vazio.
- A configuração inicial de Pages é feita em Settings → Pages → GitHub Actions. A API de configuração exigiria Administration write, que não foi solicitado.
- Regras da branch, políticas de Actions, plano da conta e ambiente `github-pages` continuam sendo autoridades do GitHub. A confirmação do push e o sucesso da implantação são resultados distintos.
- A App `inde-github` permanece privada nesta validação. Distribuir a outras contas requer revisar a disponibilidade da App e instalar explicitamente nos repositórios escolhidos.
- O runtime depende de bibliotecas GTK/libsoup/libsecret e Secret Service; o pacote Linux não embute as bibliotecas do sistema. Outro sistema operacional e uma máquina limpa real ainda não foram qualificados.
- A demo usa API GitHub fictícia explícita em loopback e repositórios Git reais temporários. Seu sucesso não comprova deploy no GitHub real.

## Instrumentos e roteiro

`inde_github_studio` usa o mesmo `PublicationPage` e `GitHubPanel` do aplicativo principal. O probe é ferramenta de desenvolvimento e não é distribuído. `INDE_GITHUB_DEMO_CONFIG` aceita apenas arquivo privado e endpoints HTTP em 127.0.0.1; esse modo usa cofre fictício privado e apresenta faixa de demo.

Para abrir a demonstração no checkout, execute:

```sh
python3 scripts/demos/abrir-github-publicacao.py
```

Na aba GitHub, conecte, carregue os repositórios e use `autoria/site` / `main`. Use o destino no Site. No Catálogo do Site, prepare, compare e envie a versão revisada; cancele a primeira confirmação para conferir a ausência de escrita e confirme uma segunda vez. Consulte a implantação fictícia. Desconecte e reabra o Projeto para conferir que destino e sessão são independentes. O serviço fictício permanece aberto enquanto a janela da demo existir.

O gate `inde_github_checks` executa onze testes focais, com cliente nativo em PATH sem executáveis auxiliares, API fictícia e objetos Git reais. O roteiro X11 adicional usa `xvfb-run` e fecha somente a janela de teste observada. A recuperação real de Literature, a preservação da árvore pública e a leitura da novel semântica e da comic estão registradas em [validação de 2026-12-06](../validacao/VALIDACAO-PAGES-ATUALIZACAO-2026-12-06.md).

Referências oficiais: [tokens por Device Flow](https://docs.github.com/en/apps/creating-github-apps/authenticating-with-a-github-app/generating-a-user-access-token-for-a-github-app), [renovação](https://docs.github.com/en/apps/creating-github-apps/authenticating-with-a-github-app/refreshing-user-access-tokens), [Git refs](https://docs.github.com/en/rest/git/refs), [workflows de Pages](https://docs.github.com/en/pages/getting-started-with-github-pages/using-custom-workflows-with-github-pages).
