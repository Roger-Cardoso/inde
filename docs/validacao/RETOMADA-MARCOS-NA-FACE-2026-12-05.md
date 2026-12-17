# Retomada — marcos editáveis na face dos trechos

Data: 2026-12-05. Checkout `/home/roger/Documents/Projects/GitHub/INDE/obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Checkout com alterações anteriores preservadas, sem commit ou publicação nesta entrega. A rodada global permanece adiada.

## Comportamento entregue

Selecione um trecho pai com percurso; arraste os marcos diretamente na face, sem abrir o interior. Cada marco representa um filho direto na ordem de leitura. Reto permite X, quebrado e curvo permitem X/Y, com junções angulosas e suaves respectivamente. O arrasto para nos vizinhos e preserva a ordem; a troca de ordem continua no editor “Ordem dos filhos…”. Escape cancela; Ctrl+Z/Ctrl+Shift+Z desfaz/refaz. Mover pelo cabeçalho e redimensionar pelo canto preservam as posições relativas. Trocar para reto e voltar preserva as alturas anteriores.

O overlay de disposição perdeu posição horizontal/vertical, extensão horizontal, altura visual e perfil do traçado. Restam legenda, cor e aparência. Os valores antigos só dão compatibilidade de desenho aos Projetos ainda sem posições individuais.

## Onde alterar

- `cpp/integrar_planejamento_visual.py` injeta os pontos de integração na base materializada. `cpp/otimizar_base.py` aplica o hook também ao CMakeLists. Não editar a base congelada nem os arquivos gerados em `build-nativo/inde-source`.
- `cpp/base_additions/include/inde/application/contextual_routes.hpp`: cálculo, restrições e prévia do arrasto.
- `cpp/base_additions/include/inde/application/contextual_route_store.hpp` e `cpp/base_additions/src/application/contextual_route_store.cpp`: extensão SQLite, orçamento, validação e persistência.
- `cpp/base_additions/src/ui/contextual_canvas_routes.cpp`: seleção do marco e gesto no canvas.
- `cpp/visual_planning_smoke.cpp`: observação instrumental de geometria/câmera no aplicativo real; `cpp/route_geometry_tests.cpp`: teste do modelo.
- `tests/project_file/check_face_points.py`: gesto real X11 e reabertura; `tests/test_route_geometry.py`: transporte em arquivo único.

`ContextualVisualItem.route_points` é um mapa por participação filha, em coordenadas relativas de 0 a 100000. A extensão `contextual_visual_points` usa referências diferidas e cascata. É instalada antes da captura da primeira operação para permitir desfazer o primeiro arrasto; consultas não a instalam. A revisão do interior observada no início do gesto é conferida no salvamento. A geometria faz parte da revisão e do orçamento agregado, sem criar relações narrativas ou duplicar a identidade do Projeto. Schema autoral permanece 37.

## Evidência e candidato

Relatório: `docs/validacao/VALIDACAO-MARCOS-NA-FACE-2026-12-05.md`. Evidências, logs, capturas e manifesto: `docs/validacao/evidencias-marcos-na-face-2026-12-05/`.

Passaram o teste do modelo, transporte/reabertura `.inde`, seis CTest focais, GTK com arrasto em três formas, Escape/desfazer/refazer, vizinhos, zoom, movimento/redimensionamento do pai e reabertura com coordenadas preservadas. GTK foi executado com `G_DEBUG=fatal-criticals`, sem CRITICAL. A extração do pacote, seus 144 arquivos e o aplicativo instalado também passaram no perfil isolado. O teste do pacote cobre instalação, catálogo e retorno ao editor; o gesto focal foi testado no binário de desenvolvimento. Não houve rodada global, sanitizers, outro OS ou aceite humano nesta entrega.

Candidato: `build-nativo/distribuicao/INDE-linux-x86_64-marcos-na-face-20261205.tar.gz`.
SHA-256: `757dc4265f51f6e890ba8f18254f91602002136cff57c7bfa1643dcdf3edc3f9`.

## Experimentar

Execute `python3 scripts/demos/abrir-planejamento-percursos.py`; abre o aplicativo principal em Projeto fictício novo. Selecione “Sete pistas” e arraste os marcos na face. O caminho da amostra é informado no terminal. `--conferir-marcos` executa o roteiro automatizado; `--pasta` deve apontar para uma pasta ainda inexistente. Comandos gráficos fora da área permitida exigem aprovação pontual. Nenhum Projeto autoral ou serviço real foi usado.
