# Validação pontual: comentários pelo Studio

Em 3 de dezembro de 2026, a moderação nativa foi implementada, validada localmente e conectada ao Worker remoto atualizado. A implantação foi concluída pelo MCP oficial após reiniciar o Codex. A rodada global e o aceite humano de ergonomia continuam abertos.

## Entrega local

A janela de publicação ganhou o painel de comentários, compartilhado com o executável `inde_comments_studio`. O cliente C++ usa a credencial privada local, confere sua origem e permissões e mantém o token fora dos argumentos de processo. Há filtros por estado e discussão, busca, paginação, leitura do texto, aprovação, ocultação, retorno a pendente, spoiler, exclusão com confirmação e exportação privada.

O Worker aceita decisões condicionadas à revisão lida e responde com conflito quando a mensagem mudou. A revisão avança mesmo quando duas decisões ocorrem no mesmo milissegundo. A interface exige o indicador de capacidade `moderation_revision` no serviço. Credenciais e cópias privadas não integram o pacote público Pages.

## Verificações concluídas

| Verificação | Resultado e evidência |
| --- | --- |
| Compilação Release do aplicativo e Studio | Passou: `evidencias-comentarios-studio-2026-12-03/build-validado-result.json` |
| Worker | 20 testes passaram: `worker-final.log` e `worker-final-result.json` |
| Cliente nativo contra Worker com SQLite | Passou: `client-native.log` e `client-native-result.json` |
| Implantador | Sete testes locais: plano sem segredos, hashes, destino, permissões e retomada após falha parcial com preservação do backup |
| Percurso gráfico em `:0` | Passou: `gtk-validado/resultado.json`, oito checkpoints e `gtk-validado/studio.log` sem avisos |
| Empacotamento remoto em dry-run | Wrangler validou o candidato e os bindings; bundle em `empacotamento-worker/`. Não enviou o Worker |

O percurso gráfico usou serviço local com o código real do Worker, SQLite persistente e mensagens sintéticas. Apenas a validação Turnstile foi substituída no fixture loopback. Verificou mensagem pendente privada, aprovação visível ao leitor, spoiler herdado por resposta, ocultação da conversa, retorno a pendente, cancelamento de exclusão, exportação de três mensagens em arquivo 600, exclusão confirmada de pai e resposta e busca no servidor. O fechamento final ocorreu sem os diagnósticos GTK observados nas tentativas intermediárias.

As tentativas intermediárias permanecem na pasta de evidências. Uma janela Picture-in-Picture interceptou cliques no primeiro posicionamento; o ensaio passou a mover somente o Studio. A desmontagem da janela foi corrigida para retirar o filho enquanto os controles estão vivos. A busca por Enter foi adiada para o próximo ciclo GTK com transferência de foco antes da desativação dos campos. O ensaio final cobre essas correções.

## Implantação remota concluída

Antes da atualização, o serviço existente respondeu saudável e o acesso administrativo por leitura funcionou, mas ainda não anunciava `moderation_revision`. Após reiniciar o Codex, o MCP reconheceu a conta e permitiu conferir Worker, bindings, permissões e D1. As três migrações já estavam aplicadas, com schema correspondente ao candidato. Não foi necessário executar SQL de migração.

As tentativas anteriores de login Wrangler expiraram ou terminaram em timeout. A pedido do usuário, foram instaladas 24 skills oficiais e registrado o MCP Cloudflare. O OAuth concluiu com sucesso e a reabertura do Codex carregou as ferramentas. A implantação usou o MCP, sem extrair tokens ou executar o fluxo remoto do implantador Wrangler.

Antes do envio, o D1 foi exportado para `/home/roger/.config/literature/literature-comments-antes-inde-mcp-20261203.sql`, fora do checkout, com permissão 0600. O backup de 4.815 bytes foi restaurado em SQLite na memória; schema, migrações e contagem de mensagens foram conferidos. Seu SHA-256 é `ea5e647467ba28ebf8f95211c41f54dc9f2b5402b62a40af475a7b015159b9e2`. O registro público contém somente metadados, em `backup-mcp.json`.

O candidato do plano `834da58debc29edb75f9e0c1f216454a69fdf0c8607f7a9497b771b537b58e3c` foi enviado em 3 de dezembro, às 21:50:02 UTC. Versão ativa: `69d41be0-3083-4c4e-9308-6e357ef43e84`; implantação: `69d871ba-6fe2-48b4-a531-d06b2069f5c7`; tráfego: 100%. A versão anterior `16088809-3ca5-4784-bea0-f159e0b7ebb2` está registrada para referência de recuperação. Rollback de código não restaura dados do D1.

Os três segredos foram herdados com resolução estrita, sem ler ou substituir seus valores. D1, origem do Site, data de compatibilidade, agendamento e acesso workers.dev permaneceram correspondentes à configuração conferida. O código baixado após o envio contém exatamente o módulo do candidato, SHA-256 `f0573c85bd14cdc5b0fb25fce0614f50b6081d98f13ce21051091df438956bf2`.

| Conferência remota | Resultado |
| --- | --- |
| `/v1/health` | HTTP 200, `ready: true`, `moderation_revision: true` |
| Administração com credencial existente | Leitura autorizada |
| Administração sem credencial | HTTP 401 |
| Origem pública autorizada | CORS corresponde a `https://literatura.roger.cardoso.nom.br` |
| Preflight administrativo | HTTP 204 |
| Origem alheia de teste | HTTP 403, sem liberação CORS |
| Código recuperado da Cloudflare | Módulo exato do candidato encontrado |
| Studio GTK no display `:0` | Conectou ao serviço real, carregou fila pendente vazia e fechou com código 0, sem avisos GTK |

O ensaio GTK remoto clicou apenas no caminho da credencial e em **Conectar moderação**, encerrando a janela em seguida. As observações temporárias não foram preservadas, evitando registrar conteúdo de leitores. Não houve decisão de moderação, envio, exclusão ou exportação de mensagens reais pela interface. As decisões completas continuam demonstradas pelo fixture local. As consultas de conferência do D1 mantiveram contagem, sequência máxima e revisão máxima das mensagens.

Evidências remotas na pasta `evidencias-comentarios-studio-2026-12-03/`: `preflight-mcp.json`, `backup-mcp.json`, `upload-mcp.json`, `readback-mcp.json`, `source-readback-mcp.json`, `remote-verified.json`, `implantacao/recibo-mcp.json` e `gtk-remoto-leitura/resultado.json`. A [demo local](evidencias-comentarios-studio-2026-12-03/DEMO.md) permanece utilizável sem acesso à conta Cloudflare. Não houve publicação Pages, sincronização implícita do catálogo ou rodada global nesta retomada.
