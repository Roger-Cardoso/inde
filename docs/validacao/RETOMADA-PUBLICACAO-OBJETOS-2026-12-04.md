# Checkpoint: publicação de composição por objetos

Correção concluída em 4 de dezembro de 2026. Checkout `/home/roger/Documents/Projects/GitHub/INDE/obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Árvore com alterações anteriores preservadas; sem commit, publicação remota ou rodada global.

## Estado

A preparação não bloqueia genericamente Documentos compostos. `snapshot_model` recebe a raiz do Projeto e usa uma captura somente leitura da composição confirmada. A projeção pública versionada acompanha o texto e participa da revisão/hash da fonte. O gerador produz texto formatado/semântico, PNG com legenda e alternativa, tabela, equação rasterizada nativamente e resultados de fórmulas. A ordem de leitura permanece no DOM; o CSS traduz arranjos visuais e pares e volta à leitura em coluna em telas estreitas. Itens retirados e fontes de fórmulas permanecem privados. Mudanças visíveis não confirmadas continuam exigindo salvar.

Fontes principais: `object_composite_pilot.*`, `snapshot_model.*`, `publication_service.cpp`, `object_publication.*`, `literary_projection.cpp`, `literary_site.cpp`, `object_math_native.*`. A entrada Python delega composições ao gerador nativo, e a ponte somente textual recusa omiti-las. O aviso da interface foi atualizado.

## Artefatos e conferência

- Aplicativo e ponte atuais em `build-nativo/inde-especial` e `inde_web_bridge`.
- Novo candidato: `build-nativo/distribuicao/INDE-linux-x86_64-publicacao-objetos-20261204.tar.gz`; SHA-256 `e454b954c9053e3dda3db131b043ac319b5250df6da929c5e11e9cc079d11f79`.
- Demo pronta: `docs/validacao/evidencias-publicacao-objetos-2026-12-04/demo-validada/Farol-objetos.inde`. O Site gerado está em `demo-validada/geracao/site`.
- Lançador: `python3 scripts/demos/abrir-publicacao-objetos.py`, que cria outra amostra fictícia em pasta nova.
- Testes: sete novos, doze regressões, prova nativa de captura/alteração/undo/preservação e transporte pelo arquivo único; página GTK compartilhada preparou/gerou/reabriu com `G_DEBUG=fatal-criticals`.
- Pacote extraído: 143 hashes internos conferidos; gerador nativo com HOME privado, sem display, PATH só com zip, gerou a composição com os recursos matemáticos instalados.

Ver [relatório](VALIDACAO-PUBLICACAO-OBJETOS-2026-12-04.md), [contrato](../arquitetura/PUBLICACAO-COMPOSICAO-OBJETOS.md) e [demo](evidencias-publicacao-objetos-2026-12-04/DEMO.md). O manifesto deste corte é `evidencias-publicacao-objetos-2026-12-04/manifesto.json`. Os manifestos/compactados anteriores são históricos e não se atualizam com a recompilação.

O candidato mantém bibliotecas do sistema externas, base Ubuntu 24.04/glibc 2.39 e OAuth privado. Fórmulas são estáticas no leitor, e equações são PNG com fonte alternativa, sem MathML. Permanecem os limites editoriais e de tamanho da preparação. Não houve passe humano de navegador, instalação em outro sistema operacional, adoção/atualização do serviço real de Literatura ou rodada global.
