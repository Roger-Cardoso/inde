# Retomada — mapas internos obrigatórios e leitor semântico

Data 2026-12-05. Checkout `/home/roger/Documents/Projects/GitHub/INDE/obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Alterações anteriores preservadas. Sem commit de fontes, push real, atualização de site autoral ou alteração de credenciais. Rodada global adiada.

## Bases reais

Recursos físicos em `recursos/cartografia-referencia/mapas/tiny-world-{expanded,boundaries,biomes,depths,relief,hydro}`. Foram copiados os recursos de execução e os documentos/licenças pertinentes de `/home/roger/Documents/Projects/mapa`, sem modificar a origem. Os manifestos originais são fixados no catálogo; 8.091 blocos de execução, 1.177.218.827 bytes, todos conferidos pelo SHA-256. O catálogo usa `bundled_required` e `data_root: mapas`, sem caminho absoluto da máquina.

`cpp/cmake/Cartography.cmake` exige a presença das bases na configuração e instalação, cria a referência de desenvolvimento para os recursos internos e instala o verificador de montagem via `CartographyVerify.cmake.in`. `scripts/manutencao/verificar-cartografia-interna.py` oferece conferência completa. A regra existente de instalação de recursos inclui fisicamente os mapas no pacote.

`cpp/cartography/earth_reference.*` resolve o acervo a partir dos recursos internos, ignora a antiga preferência de raiz externa e não oferece mais Localizar acervo real. Câmera e camadas continuam persistidas. `earth_archive.cpp` informa instalação incompleta quando faltam bases. A demo de autoria cartográfica usa o atlas interno; o roteiro antigo de diálogos foi ajustado para conferir a abertura sem seletor.

As bases não são transportadas em cada Projeto ou no Site literário. `publicacao.engine_revision` exclui cartografia do hash do motor web; o teste de portabilidade da ferramenta de publicação copia somente os recursos que ela usa. Isso evita reler/copiar mais de um gigabyte sem relação com a geração do Site. A instalação completa do INDE mantém as seis bases.

## Semântica

O editor Python original exporta HTML; o INDE atual guarda anotações tipadas, campos, escopo e âncoras Unicode. Fontes comparadas e hashes em `referencias-prototipo.json`. Os fontes antigos não foram alterados. Antes havia uma tradução parcial para falas, pensamentos e perspectiva de Documento; outros campos e relações eram recusados.

Principais mudanças:

- `cpp/literary_projection.cpp`: tradução de narração, descrição, diálogo completo, pensamento, ocorrência de entidade, perspectiva de Documento/intervalo e relações explícitas de resposta/referência/retomada. Fragmentação preserva sobreposição, parágrafos, formatação, IDs e contagem de palavras. Âncoras ambíguas, tipos/campos desconhecidos e entidades não selecionadas continuam recusando a geração.
- `cpp/publication_service.cpp`, `publication_ui.cpp`, `literary_projection.hpp` e `literary_site.cpp`: entidades públicas selecionadas de outros tipos, como lugares, mantendo nomes e descrições sob seleção explícita. Personagens conservam seu catálogo próprio.
- `recursos/js-global/semantica.js`: auxílios opcionais de falas/pensamentos, perspectiva, fichas de entidades, navegação das relações e identificação de modos. Preferências no navegador. Diálogo com Escape e retorno de foco. A perspectiva por trecho consulta retângulos visíveis e a cadeia de declarações, sem escolher uma verdade quando há sobreposição.
- `leitor-autocontido.html` e `literary_site.cpp`: mesmo runtime incorporado no download, sem dependência externa. Versão linear preserva texto/marcações, mantendo a experiência simples.
- `publicacao.py`: retratos com semântica nativa atual são encaminhados ao gerador C++; não passam pelo adaptador antigo limitado.

Notas editoriais, sugestões, pareceres, pistas/antecipações e contextos/associações de planejamento permanecem privados. Notas de perspectiva/ocorrência e metadados temporais não são atributos ocultos na página. Não há exportação automática de todo o dicionário, cronologia ou grafo do Projeto. Aliases antigos e os registros HTML de entidades/glossário continuam aceitos pelos leitores correspondentes.

## Evidência e candidato

Relatório: `docs/validacao/VALIDACAO-MAPAS-SEMANTICA-2026-12-05.md`. Contrato: `docs/arquitetura/CARTOGRAFIA-INTERNA-E-LEITURA-SEMANTICA.md`. Evidências: `docs/validacao/evidencias-mapas-semantica-2026-12-05/`.

Passaram a integridade completa das bases, renderização real das seis camadas, recusa de instalação incompleta e abertura GTK com preferência externa antiga inválida, sem seletor e sem Gtk-CRITICAL. Para a semântica, passaram 14 verificações de modelo/geração e 15 percursos em Chrome, incluindo celular e HTML autocontido. Passaram ainda 40 regressões existentes em 32,644 s. Tentativas iniciais, falhas encontradas e correções estão conservadas no relatório.

O gate obrigatório de distribuição passou: desktop 3,51 s, instalação 92,54 s, total 96,06 s. A instalação recebeu limite de 180 s, pois o antigo limite de 60 s não comportava a cópia completa das bases. Nenhuma conferência foi removida.

Candidato: `build-nativo/distribuicao/INDE-linux-x86_64-mapas-semantica-20261205.tar.gz`, cerca de 651 MiB, 8.291 arquivos no manifesto. SHA-256 `5a7734eb6a88c3d612e96624e844cc3bc6f5050646ffd9884eaf8b6655e9c1f1`. Candidatos anteriores preservados. A conferência extraída passou: hashes dos 8.291 arquivos, seis camadas do acervo instalado, gerador semântico instalado, HOME privado e somente zip no PATH, fora do checkout. O helper de atlas usa o mesmo motor do build com os dados extraídos; a UI GTK foi testada separadamente. Os binários extraídos coincidiram com os do build. Resultado em `installed/resultado.json`.

## Experimentar e continuar

`python3 scripts/demos/abrir-leitura-semantica.py --site` abre o leitor fictício; sem `--site`, abre o `.inde` para autoria. `--preparar` foi conferido sem janelas. No leitor, Auxílios → Auxílios de leitura permite ativar os recursos. No editor/Publicação, selecione explicitamente as entidades públicas da Edição, salve e prepare novamente.

Para receber o novo leitor em um site já publicado, regenerar o catálogo com esta versão e revisar o envio pelo INDE. Não publicar a demonstração em Literature. Uma publicação real continua exigindo revisão concreta e confirmação pontual; nenhuma foi feita nesta tarefa. Não iniciar rodada global, migrar Projetos autorais ou transformar ausência de aceite humano em aprovação. Comandos gráficos fora da área permitida exigem aprovação pontual.
