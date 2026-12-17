# Preparação e geração de Site com composição por objetos

Corte pontual em 4 de dezembro de 2026, checkout `obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. A árvore já continha alterações de outras frentes; foram preservadas. Não houve commit, envio remoto ou rodada global.

## Causa e correção

`Service::capture` recusava qualquer composição que não passasse pela prova `plain_text_compatible`. A prova admitia apenas a folha textual simples, sem figuras, tabelas, equações, fórmulas, apresentação ou divergência entre ordens. O erro era deliberado para impedir a geração de um Site incompleto, mas faltava o tradutor do conteúdo composto.

O novo `Session::publication_snapshot` abre a composição somente para leitura e produz uma projeção de ocorrências ativas e confirmadas. `snapshot_model` associa essa projeção ao Documento, tanto na preparação da sessão quanto na captura de cópias. Edição e catálogo recebem `objects`, com protocolo próprio versionado, e o hash da fonte passa a considerar essa projeção.

O gerador C++ traduz os objetos para HTML e recursos incorporados. A entrada Python delega retratos compostos ao gerador nativo; o adaptador exclusivamente textual os recusa sem omitir objetos. A interface orienta a salvar Documento e composição antes de preparar.

O [contrato completo](../arquitetura/PUBLICACAO-COMPOSICAO-OBJETOS.md) registra autoridade, leitura, arranjo, privacidade e limites.

## Verificações concluídas

| Percurso | Resultado |
| --- | --- |
| Compilação Release | Aplicativo principal, ponte, serviço de publicação, catálogo, fixture de objetos e página GTK compilados. |
| Suíte nova | Sete testes Python, apoiados por fixture C++ que cria um Projeto e objetos reais. |
| Regressões existentes | Doze testes de sessão de publicação e catálogo passaram; total final de 19 testes. |
| Captura nativa | Composição não confirmada recusada; composição salva aceita; preparo e consulta de atualidade preservam Documento e SQLite de objetos. |
| Proveniência | Outro Projeto é recusado; mudar equação invalida a preparação antes e depois de salvar; desfazer recupera a projeção anterior. |
| Edição e catálogo | Ambos gerados com texto formatado, marcação de fala, tabela, figura, equação e resultados de fórmulas na frase e na célula. |
| Transporte | Projeto convertido para arquivo único por blocos, reaberto em outra pasta e novamente preparado e gerado com os objetos. |
| Leitura | DOM segue a ordem autoral; grade usa ordem visual independente, par 35/65 e intervalo de 24 px. CSS fornece fluxo por ordem de leitura em tela estreita. |
| Recursos | Figura e equação em PNG incorporado, com alternativa textual. A imagem da equação foi inspecionada visualmente. |
| Privacidade | Texto retirado, figura retirada e linha retirada da tabela não aparecem nos arquivos públicos ou ZIP. Programas de fórmula, bancos e retratos locais não acompanham o pacote público. |
| Falhas de entrada | Hash de imagem incorreto, aparência inválida, equação com comando proibido, ordem duplicada e intervalo textual fora da fonte recusados antes de criar Site/ZIP. Arquivo anterior sentinela preservado. |
| Leitura offline | Edição linear e leitor autocontido recebem a composição, o estilo e as imagens incorporadas. |
| GTK | Probe da página real `PublicationPage` preparou, gerou e reabriu o catálogo composto, com `G_DEBUG=fatal-criticals`, em Xvfb. Não foi um passe humano de mouse nem uma rodada de toda a janela principal. |
| Candidato extraído | Gerador instalado fora do checkout, HOME privado, sem display e PATH somente com `zip`, produziu os objetos e usou os recursos matemáticos instalados. |

O ensaio GTK encerrou normalmente e não produziu `Gtk-CRITICAL`. Seu log conserva avisos de DRI3 indisponível em Xvfb e de módulo IBus ausente no ambiente do executável de teste. Eles não impediram preparação, geração ou reabertura; não são apresentados como log totalmente vazio.

A estrutura HTML, os recursos e as regras de ordem/grade foram conferidos por testes; o corte não inclui uma avaliação humana de layout no navegador nem um ensaio de responsividade por navegador.

## Evidências

Pasta `evidencias-publicacao-objetos-2026-12-04/`:

- `testes-publicacao-verificados.log`: 19 testes finais aprovados.
- `ctest-objetos.log`: teste CTest pontual da nova suíte.
- `build-final.log`: compilação do aplicativo e alvos afetados.
- `gtk-catalogo-objetos.log` e `.png`: resultado da rotina GTK compartilhada.
- `demo-validada/`: amostra utilizável, incluindo `Farol-objetos.inde` e Site gerado.
- `pacote-linux.log`: montagem com gate obrigatório de desktop e instalação.
- `pacote-extraido/resultado.json`: conferência do gerador extraído com somente `zip` no PATH.
- `manifesto.json` e `resultado.json`: hashes e resumo final deste corte.

As tentativas intermediárias permanecem identificadas. A primeira geração composta encontrou um modelo linear com cabeçalho HTML implícito; a inserção do estilo foi adaptada ao `<style>` do modelo. Uma execução de testes durante a recompilação ainda carregou a versão anterior da fixture, sem a fórmula de célula; ela não conta como passe final. A suíte verificada foi executada com a fixture recompilada e aprovou a fórmula de célula. Não houve necessidade de modificar Projetos autorais.

## Candidato atualizado

Arquivo: `build-nativo/distribuicao/INDE-linux-x86_64-publicacao-objetos-20261204.tar.gz`.

SHA-256: `e454b954c9053e3dda3db131b043ac319b5250df6da929c5e11e9cc079d11f79`.

O candidato contém 143 arquivos no manifesto interno, além do próprio manifesto. Mantém os limites de distribuição do corte anterior: Linux x86_64, base Ubuntu 24.04/glibc 2.39, bibliotecas do sistema não embutidas, cliente OAuth privado. O arquivo anterior de serviços permanece preservado como histórico e não recebe a correção automaticamente.

O novo candidato passou pelo gate de desktop e instalação e pela conferência de geração composta após extração. Não foi instalado no desktop pessoal, não alterou associação de `.inde`, não foi publicado e não equivale a aceite humano ou instalação em outro sistema operacional.

## Reproduzir e experimentar

```sh
cmake --build build-nativo --target inde inde_web_bridge inde_object_publication_tests inde_publication_ui_smoke -j2
python3 -m unittest tests.test_publicacao_objetos tests.test_sessao_nativa tests.test_catalogo_nativo -v
python3 scripts/demos/abrir-publicacao-objetos.py
```

Ver [roteiro da demo](evidencias-publicacao-objetos-2026-12-04/DEMO.md). Para gerar o candidato, use o montador Linux já existente com uma saída nova. A rodada global continua adiada, e nada foi enviado à Cloudflare ou ao GitHub Pages neste corte.
