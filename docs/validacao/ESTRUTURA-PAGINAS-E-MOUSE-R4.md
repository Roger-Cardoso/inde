# Estrutura das páginas e navegação pelo mouse — IR-01 r4

Correção autorizada em 17/12/2026, no checkout `obj01-audit`, sobre a entrega r3. Mantém a ordem das oito áreas, a memória por projeto e os instrumentos locais diretamente visíveis. Não modifica schema, dados autorais ou operações de publicação.

## Comportamento implementado

- F2 e clique da roda abrem e fecham o mesmo navegador. O gesto é tratado na captura, antes dos controles de texto, para não colar a seleção primária nem deslocar o cursor. Girar a roda continua emitindo rolagem. As guardas existentes para operações de arquivo, formulários modais e composição de entrada permanecem.
- Barras locais da Biblioteca, editor, Manuscrito, Revisão e Cronologia passam a distribuir os controles em linhas conforme a largura disponível. Os controles e seus callbacks são os mesmos; ações ocultas não deixam células vazias. Rótulos e campos relacionados na Cronologia permanecem agrupados.
- O painel de manuscrito no editor limita a largura visual dos nomes longos, preservando o valor integral e a seleção. O painel de propriedades usa largura inicial de 240 px, para caber ao lado da navegação e da folha na janela compacta. O título do documento e as quatro abas continuam acessíveis.
- Publicação mantém suas seis abas com rolagem própria. Comentários, Serviços e GitHub deixam de impor o tamanho mínimo de todo o conteúdo à janela. Site e Edição usam campos com rótulos acima, em duas colunas, com espaçamento uniforme.
- O Comic conserva biblioteca, superfície e inspetor separados por divisórias ajustáveis; as larguras iniciais dão mais espaço à superfície. A biblioteca de calendários agrupa suas ações, reduzindo os botões esticados em linhas inteiras.

## Levantamento e verificação

As evidências ficam em `entregas/Implementacao-e-Reparo-IR01/`. O levantamento anterior registrou as páginas principais a 1280×800 e 960×700. Em Publicação, a janela solicitada a 960×700 crescia para **960×1125** nas três primeiras abas e **960×1079** nas outras três (`estrutura-antes-960/pages.json`).

A primeira tentativa a 1280×800 foi interrompida antes da segunda largura; a rodada separada a 960×700 terminou. As capturas parciais não são apresentadas como passe integral. A primeira rodada com as correções detectou uma barra do Planejamento ainda alinhada à esquerda: ela recebia apenas a largura mínima de uma coluna e invadia o conteúdo seguinte. O helper agora solicita toda a largura disponível. No Planejamento, a barra compacta original é preservada: seus quatro comandos cabem diretamente, sem acrescentar um contêiner que aumente a altura mínima. O Comic também conserva a barra horizontal compacta.

A regressão nativa `tests/project_file/test_native_page_structure.py` verifica as dimensões da janela, os controles locais, as quatro abas do editor, a largura do painel, consulta e retorno somente pelo mouse, rolagem e acesso aos formulários. Usa projetos fictícios, perfil isolado, entrada real e observação somente de leitura, com falhas e capturas preservadas. A regressão de navegação existente acrescenta abertura/fechamento pela roda e ausência de colagem/mudança de seleção.

A conferência dos formulários também reproduziu um encerramento indevido ao fechar Ajuda: a resposta agendava a destruição do mesmo `OverlayDialog` duas vezes. O callback duplicado foi removido; a janela segue o ciclo de vida automático do host. A ajuda agora explica os dois atalhos e o acesso direto aos instrumentos. A mensagem de cronologia vazia deixa de receber a abreviação reservada aos nomes dos itens.

A validação técnica não equivale a aceite humano de toda a interface. Os dois tamanhos de janela e os formulários percorridos delimitam a prova; uso prolongado, outros desktops, IMEs e escalas de tela continuam sendo verificações próprias. Os limites funcionais R07/R16/R17 da entrega original permanecem.

## Resultados finais

| Verificação | Resultado e evidência |
| --- | --- |
| Compilação Release | Concluída; logs incrementais `compilacao-estrutura-r4-*.log`, com o fechamento em `compilacao-estrutura-r4-ajuda.log`. |
| Estrutura e interação | **107 verificações aprovadas**, em `estrutura-r4d/result.json`. São 18 páginas principais e quatro abas de editor em cada largura, mais cinco formulários, consulta/retorno pelo mouse e rolagem. |
| Navegação e continuidade | **35 verificações aprovadas**, em `gui-r4-entrega/result.json`: seleção, roda, F2, vínculo, instrumentos, fórmulas, busca, mapa, temas, salvamento, reinício e separação por projeto. |
| Lançador do candidato | Abertura efetiva da demonstração, menu e encerramento com código zero; `conferencia-lancador-r4.log`. |
| Fontes e geradores | `git diff --check` e compilação sintática dos geradores e testes Python passaram. |
| Demais gates | A rodada ampla e os sanitizadores do núcleo pertencem à entrega anterior. Não foram declarados como nova execução desta correção de interface. Aceite humano e outros desktops permanecem distintos. |

As janelas respeitaram **1280×800 e 960×700** no percurso final. As seis abas de Publicação permaneceram dentro das dimensões solicitadas. As superfícies de composição conservam a rolagem própria para objetos e disposições mais largos que a área disponível. As capturas e os estados do observador estão em `estrutura-r4d/`.

O teste de formulários passou pela volta ao editor depois de fechar Ajuda e pelo encerramento limpo. Os ensaios anteriores, incluindo a reprodução do encerramento indevido e as tentativas de ajuste, permanecem registrados; não são contados como passes. Não houve alteração de schema, commit, publicação, implantação ou instalação global.

## Executável e demonstração

A cópia extraída atualizada permanece em `entregas/Implementacao-e-Reparo-IR01/INDE-linux-x86_64-candidato/`. Abra `Abrir-INDE-Implementacao-e-Reparo`; os modelos fictícios e o perfil isolado seguem o roteiro IR-01. O executável compilado, o da demonstração e o do manifesto têm o mesmo SHA-256.

Pacote: **INDE-linux-x86_64-IR01-20261217-r4.tar.gz**. Os **8.300 arquivos** declarados foram conferidos; a leitura independente do compactado confirmou os hashes. Perfis de teste e credenciais estão excluídos. Recibo: `verificacao-pacote-r4.json`; resumo: `ENTREGA.json`.

SHA-256 do pacote: `1310e79ab142ea6c0e994043a4ed2035d27285ce357f508b7a2d5f41ed0aea70`.

SHA-256 do executável: `02365459750004712990264844bb2faf19fb3413f2b681ace9d5128eeff6fd97`.
