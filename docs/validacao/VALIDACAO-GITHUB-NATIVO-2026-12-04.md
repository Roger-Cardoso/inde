# Validação focal — conexão e publicação GitHub nativas

Data: 2026-12-04. Checkout `obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Alterações locais anteriores preservadas. Rodada global adiada.

## Login e destino reais

O usuário cadastrou a GitHub App `inde-github`, forneceu o Client ID público e habilitou Device Flow. O login pelo cliente nativo do INDE reconheceu `Roger-Cardoso`. O usuário instalou a App em `Roger-Cardoso/Literature`, em vez do repositório exclusivo de teste sugerido. Todas as operações nesse destino foram de leitura.

A leitura real confirmou a branch padrão `main`, acesso de escrita da conta, Pages configurado com `build_type=workflow` e nenhuma entrada de workflow `.yml`/`.yaml` no diretório `.github/workflows` da branch. A consulta real de execuções de Actions também respondeu com sucesso depois da confirmação do usuário sobre Actions read. O objeto de permissões retornado por `/user/installations` ainda não listava `actions`; portanto o resultado registrado é o acesso efetivo ao endpoint, sem inferir atualização de todos os metadados de instalação ou acesso em repositórios privados.

Credenciais ficaram no Secret Service do perfil privado do ensaio. Código temporário, listagens completas e metadados privados ficam sob `evidencias-github-nativo-2026-12-04/real/`, ignorado pelo Git. O resumo público sanitizado não contém tokens. Não houve push, criação de branch, alteração de Pages nem implantação real. Nenhum Site autoral foi escolhido para envio nesta etapa; o próximo push real precisa partir do Site selecionado, de comparação concreta e confirmação específica.

## Transporte nativo e autenticação fictícia

Seis casos de integração cobrem login, renovação, paginação/deduplicação, desconexão, Device Flow desabilitado/recusado/expirado/cancelado/slow_down, comparação, envio, remoções gerenciadas, arquivos externos preservados, corrida no HEAD, revisão/pacote adulterados, proteção de branch, resposta perdida e Pages não configurado. O cliente e bridge executam com PATH sem `gh`, `git`, Node ou Codex. A fixture externa usa Python e Git para representar o provedor e produzir objetos Git reais locais.

A primeira execução no sandbox não conseguiu abrir sockets (`Operation not permitted`); o ensaio passou com aprovação pontual fora do sandbox. Isso não foi contado como falha funcional do INDE. O gate agora é registrado no CTest como `inde_github_native_tests` e pode ser executado pelo alvo `inde_github_checks`.

## Percurso GTK

O ensaio `gtk-03` passou em Xvfb isolado, `G_DEBUG=fatal-criticals`, usando o widget compartilhado com o aplicativo principal:

1. Conectar conta fictícia, carregar repositórios e branches e vincular o destino ao Site.
2. Preparar um catálogo com texto e composição por objetos.
3. Comparar os arquivos e o workflow proposto.
4. Cancelar a confirmação, mantendo HEAD e contagem de escritas intactos.
5. Confirmar envio, obter commit Git local real e preservar os arquivos externos anteriores.
6. Consultar a implantação fictícia pelo recibo.
7. Desconectar este computador, conferir orientação de reconexão e preservar o destino do Site.
8. Fechar e reabrir o Projeto com repo/branch persistidos.

Não houve `Gtk-CRITICAL` nem aviso de janela sem pai no log do aplicativo. Os avisos EGL/xfwm4 registrados correspondem ao display virtual. As tentativas `gtk-01` e `gtk-02` foram preservadas: a primeira encontrou uma asserção do roteiro que incluía indevidamente o workflow novo entre os arquivos que deveriam permanecer iguais; a segunda indicou a mensagem genérica após desconexão. A asserção foi corrigida e a orientação de reconexão ficou explícita no produto antes do passe final.

## Regressões e distribuição

Os 22 testes de publicação (`tests.test_publicacao_objetos` e `tests.test_publicacao`) passaram, incluindo a composição. A regressão do gerenciador Cloudflare também passou em provedor fictício: instalar, reconectar outro perfil, revogar, preservar o segundo dispositivo e restaurar backup legado em SQLite. Serviços reais Cloudflare e comentários reais não foram alterados.

A compilação principal e do bridge foi concluída. O candidato Linux e os resultados do gate de instalação são registrados no fechamento abaixo e no manifesto de evidências. Isso não representa instalação em outro computador, aceite humano ou release pública.

## Uso no INDE

Publicação → GitHub: conectar a conta, autorizar repositórios, carregar e escolher repo/branch, usar o destino no Site. Catálogo do Site: Preparar Site → Comparar com GitHub → Enviar versão revisada → Confirmar → Consultar implantação.

Em outro computador, autorize novamente. O Projeto transporta o destino, não a sessão. O cadastro privado atual da App precisa ser revisto antes de oferecer instalação a outras contas.

Detalhes e limites: `docs/arquitetura/PUBLICACAO-GITHUB-NATIVA.md`. Demo utilizável: `python3 scripts/demos/abrir-github-publicacao.py`. A demo não acessa o GitHub real.


## Fechamento do candidato

- `inde_github_checks`: seis casos, gate CTest aprovado em 34,81 segundos na execução final.
- Gate obrigatório de instalação: `inde_project_file_desktop_tests` e `inde_project_file_install_tests` aprovados.
- Pacote: `build-nativo/distribuicao/INDE-linux-x86_64-github-nativo-20261204.tar.gz`, 144 arquivos no manifesto interno. SHA-256: `9398252e62edd8e67cf7bce145552289e243f544be46be8755a8a7e7aa4847fe`.
- Pacote extraído em caminho com espaços, manifesto verificado, Client ID/slug GitHub públicos presentes sem segredos, HOME e D-Bus privados. Cofre ausente detectado; cofre privado detectado; recurso de comentários removido na extração temporária foi corretamente identificado como pacote incompleto e restaurado.
- Binário instalado real abriu o Projeto fictício, preparou catálogo público, retornou ao editor e reabriu. PATH continha somente Python, xdg-open e zip. Log sem `CRITICAL`. A configuração incluída do GitHub e a construção do painel compartilhado foram conferidas; o fluxo GitHub instalado não recebeu nova autorização real nesse perfil descartável.
- Não houve instalação em outra máquina ou sistema operacional, push real ou execução real de Actions. Não houve atualização de fontes no remoto, registro no desktop pessoal, alteração de Cloudflare ou de comentários reais.

Evidências: `evidencias-github-nativo-2026-12-04/`, incluindo `gtk-03/resultado.json`, capturas, `native-github-gate.log`, `native-github-cases.log`, `publication-regression.log`, `cloudflare-regression/resultado.json`, `installed/resultado.json`, `real-readonly-summary.json`, recibo e manifesto. Perfis, provider privado e projetos fictícios derivados ficam ignorados pelo Git; são regeneráveis pelo launcher da demo.


## Correção posterior na mesma data: todos os arquivos removidos

O erro encontrado pelo usuário em Literature foi isolado no endpoint Trees para uma árvore vazia, com branch e commit preservados. A entrega inicial não cobria esse caso. O transporte e a fixture foram corrigidos; sete testes focais passaram e uma comparação real somente de leitura confirmou a correção. O candidato vigente passa a ser `INDE-linux-x86_64-github-arvore-vazia-20261204.tar.gz`; o anterior permanece como evidência histórica. Detalhes em [Validação de árvore vazia](VALIDACAO-GITHUB-ARVORE-VAZIA-2026-12-04.md).
