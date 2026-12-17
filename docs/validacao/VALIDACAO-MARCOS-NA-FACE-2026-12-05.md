# Validação focal — arrasto dos marcos na face do trecho

Data 2026-12-05. Checkout `obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Continuação dos percursos e da Projeção narrativa. Alterações anteriores preservadas; somente Projetos fictícios. Rodada global adiada.

## Edição direta na face

A entrega anterior ligou os marcos aos filhos e à ordem, mas ainda derivava as posições de um perfil sem permitir arrastar cada marco. Agora o usuário seleciona o pai e arrasta os marcos diretamente na face, sem desenvolver/abrir o interior.

- Reto: só movimento horizontal; é possível variar o espaçamento e deslocar os extremos para dentro da face.
- Quebrado: movimento horizontal e vertical; segmentos retos com junções angulosas.
- Curvo: movimento horizontal e vertical; transições cúbicas suaves entre marcos.

O ID do filho continua sendo a identidade do marco. O arrasto não cria/exclui filhos nem troca sua ordem. O deslocamento horizontal para nos vizinhos; a ordem pode ser alterada explicitamente no editor existente. Os limites mantêm o marco na face. Ao trocar para reto e voltar, as alturas editadas são preservadas. Escape restaura a prévia; Ctrl+Z/Ctrl+Shift+Z desfazem/refazem a disposição. Arrastar o cabeçalho move o pai e arrastar seu canto redimensiona a face, mantendo as posições relativas dos marcos.

## Overlay simplificado

Foram removidos da construção do overlay, incluindo seus widgets e atribuições de valores: posição horizontal, posição vertical, extensão horizontal, altura visual e perfil do traçado. Permanecem legenda visual, cor e aparência. O canvas informa que o trecho, seu canto e seus marcos são os alvos de manipulação direta.

A remoção foi conferida em cada troca de forma pela janela real: os rótulos dos campos antigos não aparecem no overlay. Os controles antigos permanecem apenas nos dados para leitura compatível de desenhos legados sem coordenadas individuais; não são um editor oculto.

## Persistência, revisão e reversão

`ContextualVisualItem.route_points` guarda posições normalizadas por filho e por pai. A extensão SQLite `contextual_visual_points` usa chaves para o elemento visual e a participação filha, com exclusão em cascata e referências diferidas. Não acrescenta uma versão ao schema autoral 37. Sua criação precede a captura da primeira operação de edição, de modo que o primeiro arrasto também possa ser desfeito.

As coordenadas participam da revisão do pai e do orçamento agregado. O salvamento do gesto confere ainda a revisão do interior observada antes do arrasto, recusando mudanças concorrentes. Não há inferência de relações, tempo ou classificação. A consulta anterior ao primeiro salvamento não instala a tabela. A geometria é independente em cada representação pai, e as referências não incluem identidade duplicada de Projeto, permitindo a cópia existente de identidade no Salvar como.

## Testes do modelo e transporte

`inde_route_geometry_tests` passou para restrições dos eixos, espaçamento, limite entre vizinhos, identidade, gravação, reversão da primeira edição, revisão obsoleta do interior, ID de neto/filho estrangeiro, limites da face, reordenação, remoção de filho com restauração das posições, reabertura e Salvar como. A leitura sem instalação da extensão também foi conferida.

`tests.test_route_geometry` converteu o Projeto editado para arquivo único e o reabriu, em caminhos com espaços e Unicode. As linhas de coordenadas foram iguais e `PRAGMA foreign_key_check` não encontrou pendências.

Seis CTest focais passaram, em 15,59 s: route_geometry, visual_planning, contextual_visual, contextual_modules, contextual_planning e planning_removal. Não foi executada a rodada global.

## Percurso GTK

`gtk-01`: aplicativo principal real em Xvfb 1600×1200, X11/Cairo, perfil isolado e `G_DEBUG=fatal-criticals`.

1. Abrir a aparência e conferir a ausência dos cinco grupos de campos.
2. No reto, arrastar horizontalmente com desvio vertical e conferir que só X mudou; arrasto puramente vertical não grava mudança.
3. Desfazer/refazer, mover o extremo, cancelar gesto por Escape e tentar atravessar um vizinho.
4. No quebrado e no curvo, arrastar nos dois eixos, com as linhas correspondentes.
5. Trocar para reto e voltar, preservando as alturas do desenho curvo.
6. Mover e redimensionar o pai pelo canvas, conservando as coordenadas relativas.
7. Aproximar e arrastar novamente, mantendo sete marcos e os mesmos IDs.
8. Encerrar normalmente, sem `CRITICAL`.

Uma segunda abertura do mesmo Projeto conferiu as linhas persistidas no SQLite e as posições mostradas pelo canvas. A saída foi normal e sem `CRITICAL`. Resultados: `gtk-01/resultado-face.json` e `gtk-01/resultado-reabertura-face.json`. O aviso xfwm4/llvmpipe pertence ao display virtual.

## Candidato e demonstração

Candidato atualizado: `build-nativo/distribuicao/INDE-linux-x86_64-marcos-na-face-20261205.tar.gz`, 144 arquivos. SHA-256 `757dc4265f51f6e890ba8f18254f91602002136cff57c7bfa1643dcdf3edc3f9`. Os candidatos anteriores permanecem preservados. Gate obrigatório de desktop e instalação aprovado na montagem.

A conferência do pacote extraído passou: 144 arquivos do manifesto, binário instalado real, HOME e D-Bus privados, geração do catálogo público e retorno/reabertura do editor. O diagnóstico reconheceu ausência/presença do provedor de credenciais e pacote incompleto sem acessar a Cloudflare. Resultado: `installed/resultado.json`. Esse ensaio de instalação não substitui o arrasto focal, executado no binário de desenvolvimento, nem representa teste em outro sistema operacional.

Demo utilizável: `python3 scripts/demos/abrir-planejamento-percursos.py`. Selecione o pai “Sete pistas”, escolha a aparência e arraste os marcos na face. Os dados são fictícios e a pasta nova é informada no terminal. O roteiro automático focal usa `--conferir-marcos`.

Evidências em `evidencias-marcos-na-face-2026-12-05/`, incluindo capturas, resultados, logs, recibo e manifesto. Perfis e amostras derivadas ficam ignorados pelo Git. Não houve alteração de Projetos autorais, publicação, commit ou acesso a GitHub/Cloudflare reais. Instalação em outro computador/OS e aceite humano não são inferidos destes testes. A rodada global continua adiada.
