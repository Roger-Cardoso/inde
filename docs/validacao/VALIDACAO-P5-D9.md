# Validação P5-D9 — salvamento somente em arquivo único

Data: 10/12/2026. Branch `feature/inde-p5-single-file`, base Git `e357e11` e
frentes locais anteriores preservadas. O usuário autorizou o lote combinado
e a retirada do antigo salvamento por diretório. Sem commit/push ou execução
remota de CI nesta entrega. [Contrato](../arquitetura/ARQUIVO-UNICO-P5-D9.md) e
[roteiro](../roteiros/ARQUIVO-UNICO-P5-D9.md).

## Resultado conferido

| Conjunto | Resultado |
| --- | --- |
| Compilação completa, GCC / Release, avisos estritos | Concluída |
| Suíte CTest nativa completa, incluindo instalação temporária e widgets | **86/86 aprovados**, 378,19 s |
| Novo alvo de importação e inventário, incluído nos 86 | **32 verificações internas aprovadas** |
| Núcleo independente com Clang ASan/UBSan/LeakSanitizer | **5/5 aprovados**, 27,09 s |
| Bateria de sessão/confirmação/operações/preparação no editor real | **50/50 casos aprovados** na execução de entrega |
| Novo percurso de arquivo único por teclado/mouse | **14 verificações aprovadas**, com os seletores modais |
| Regressão adicional de Comic no `.inde` | **8 verificações aprovadas** |
| Lançador normal atualizado | Salvar/encerrar por teclado e integridade final aprovados |
| Regressão nativa de objetos, vinculada ao arquivo salvo | **4/4 aprovados**, 32,638 s |
| Exclusão no planejamento, com gerenciador de janelas privado | **3/3 aprovados**, 12,584 s |
| Escrita, fluidez e reordenação por entrada real, com leitura do arquivo salvo | **3/3 aprovados**, 221,797 s |
| Publicação: serviço, números, exclusão de dados privados e recusas | **4/4 aprovados**, 2,502 s; quatro variantes de recusa |
| Proveniência matemática | **1/1 aprovado**, 245 fontes fixadas |
| Proveniência | Três bases compactadas e 758 arquivos integrados conferidos |

Os 32 controles internos não são somados novamente como testes independentes.
Os cinco testes instrumentados sobrepõem parte dos testes nativos; a prova não
instrumenta todo GTK ou todos os serviços. O teste de GitHub incluído no CTest
usa loopback, sem publicar no GitHub. Os 14 controles do novo percurso incluem
confirmações em diferentes momentos da mesma sessão, inclusive reabertura;
não são 14 funcionalidades independentes.

A rodada completa de 86 testes precedeu os últimos ajustes exclusivos de
seletores/observação gráfica. Esses ajustes foram recompilados e exercitados
pelos 50 casos de entrega, pelo novo percurso de 14 controles, pelo percurso
Comic e pelo lançador normal, conservados separadamente. Não se apresenta uma
execução remota da CI nem uma reexecução dos 86 depois desses ajustes de UI.
Os hosts de diagnóstico antigos foram adaptados posteriormente ao ciclo de
arquivo único e recompilados; suas regressões finais constam em linhas próprias.

## Retirada do modelo antigo

No overlay compilado, Novo/Ctrl+N, Abrir/Ctrl+O, Salvar/Ctrl+S e Salvar cópia
encaminham ao ciclo nativo do arquivo único. As funções de criação/abertura
legadas e o fallback de `save_as` por pasta foram retirados do controlador.
O gerador determinístico aplica esse contrato sem editar fontes congeladas.

Uma pasta recebida no argumento inicial ou em Recentes pede um arquivo novo
para importação. Cancelar conserva a pasta e não a vincula ao escritor.
Os aliases públicos Comic/importação entram na janela unificada. O lançador
principal abre a tela inicial; a demo de arquivo único abre o arquivo no
aplicativo, sem registrar uma pasta depois do encerramento como salvamento.

Diretórios privados, preparação de demos/testes e APIs de domínio continuam
como infraestrutura interna. Este lote não pretende remover materializações
ou apagar pastas autorais existentes. A retirada corresponde à opção de
salvamento/edição nos fluxos normais do editor.

## Importação e áreas de recuperação

O novo teste de domínio e as regressões existentes verificam:

- cancelamento antes da captura e durante a validação nativa, sem publicar;
- recusa de área de trabalho dentro da origem e de destino já existente;
- recusa de árvore editorial inválida, apesar de chaves estrangeiras válidas;
- igualdade dos hashes da origem depois de importar e de editar/salvar o novo
  arquivo; recursos e texto conservados; escritor vinculado à cópia privada;
- mudança concorrente de arquivo comum durante a validação detectada antes de
  publicar, e callback que altera a revisão/hash do candidato recusado;
- área atual, anteriores, não registradas, links e registro com área ausente
  distinguidos sem seguir links nem reparar/apagar dados;
- metadados e conteúdo preservados após consulta/cancelamento, inclusive com
  registro inválido.

O limite de inspeção e a guarda de overflow foram conferidos no código. Não
foram criadas áreas com mais de vinte mil componentes ou arquivos esparsos
para forçar esses dois extremos nesta rodada.

O percurso gráfico importa uma pasta fictícia pelo argumento inicial, consulta
uma recuperação anterior e a importa para outro arquivo, confere os hashes da
origem e da recuperação, cria/abre arquivos pelos atalhos padrão, salva cópia,
cancela o seletor de importação, encerra e reabre. A área anterior usada nessa
prova é uma cópia fictícia fechada, criada pelo teste em seu próprio perfil.

Os seletores de projeto são modais e começam na pasta do arquivo externo
quando existe um projeto ativo. O percurso confere a modalidade, o campo de
caminho/foco e a conclusão real. A observação do arquivo selecionado é somente
leitura; não substitui a ação do autor por chamadas de resposta do seletor.

## Tentativas anteriores preservadas

As tentativas iniciais ficam identificadas nas evidências:

- A primeira compilação recusou dois retornos `nodiscard` ignorados no novo
  teste. O teste passou a adotar esses Documentos; a compilação estrita foi
  retomada e depois concluída para todos os alvos.
- A primeira instrumentação falhou porque LeakSanitizer não podia inspecionar
  seus processos no ambiente restrito. A execução com esse acesso permitido
  conservou ASan, UBSan e detecção de vazamentos e aprovou os cinco testes.
- A bateria inicial registrou 37 casos aprovados, dois com falha e 11 não
  executados. Um comando Novo chegava antes de terminar a abertura anterior;
  a restauração também podia ser conferida antes de terminar. Os drivers agora
  esperam a abertura, a etapa real e o estado publicado.
- A seleção de um estado do histórico passou a ser conferida pelo ID observado
  antes de confirmar. Retomar o estado atual continua exigindo ausência de uma
  revisão duplicada. Houve ainda uma execução encerrada por SIGTERM, sem
  resultado final; ela não é contada como aprovada.
- O novo percurso de arquivo único aprovou inicialmente 14 controles, mas
  tentativas seguintes retiveram o seletor de abertura na lista de Recentes.
  O caminho correto estava observado, porém o diálogo não concluía. Capturas
  e logs foram preservados. A modalidade sozinha não eliminou a reprodução.
  Os seletores passaram a usar a pasta do arquivo externo e o driver confirmou
  caminho/foco por teclado; o percurso completo então passou. Não se atribui
  esse comportamento a uma causa interna específica do GTK sem outra prova.
- A observação do seletor inicialmente usou uma função C marcada como
  obsoleta e foi recusada por `-Werror`. Foi substituída pelo wrapper C++ usado
  pelo aplicativo; nenhum aviso de compilação foi desabilitado.
- Os antigos hosts gráficos de objetos e planejamento esperavam um diretório
  diretamente editável e salvamento síncrono. Agora empacotam somente suas
  fixtures novas, aguardam a adoção e as tarefas reais, encerram normalmente e
  conferem o arquivo confirmado. Os testes Python de escrita também leem o
  arquivo salvo; o caminho por diretório fica limitado a binários históricos
  explicitamente selecionados para comparação.
- A primeira repetição do planejamento sem gerenciador de janelas falhou com
  uma asserção de monitor GDK na abertura de menu. A execução em Xvfb/D-Bus com
  gerenciador de janelas privado aprovou os três testes. A CI usa esse runner;
  críticos não foram desabilitados.
- A regressão de publicação inicialmente esperava a palavra `retirados`. O
  projetor nativo já agrupava essa recusa com as ligações da Edição na mensagem
  `As fontes não correspondem à Edição selecionada`. O teste passou a aceitar
  os diagnósticos dos dois caminhos existentes e conferir também ligações
  incompatíveis de Site, Obra e Estrutura, sempre sem criar saída. Nenhuma regra
  de produção da publicação foi alterada para satisfazer essa expectativa.

A bateria modal intermediária aprovou 50/50 antes do último ajuste de pasta
inicial. A execução de entrega repetiu os cinquenta casos com esse ajuste e
também passou. Tentativas parciais não são somadas para fabricar uma rodada
completa. Os resultados finais têm seus próprios diretórios e checkpoints.

## Compatibilidade, limites e preservação

A importação atual aceita o manifesto formato 2 e a base nativa schema 37.
Edições anteriores/desconhecidas, WAL e auxiliares incompatíveis são recusados
com a origem preservada. Não foi implementada migração in-place ou conversão
automática de projetos autorais. A cópia importada conserva o UUID do projeto
e recebe outro armazenamento; não cria uma nova identidade independente.

Envelope INDE-P5-1, perfis integral/blocos, cotas e retenção continuam. A
validação nativa anterior à publicação confere o domínio carregado pelo
proprietário; não certifica todas as invariantes de cada extensão ou dados
hostis. O inventário não autoriza descarte nem atesta o conteúdo de uma área.

O aviso GTK não fatal `Can't handle >16bit keyvals` continua registrado nas
provas de entrada. O teste Comic recusa críticos e outros avisos GTK e conserva
as linhas conhecidas. Os testes não certificam todos os IMEs/teclados, perda
elétrica, todos os sistemas de arquivos, latência universal ou uso prolongado.

A regressão de reordenação preservou 200/200 visualizações de parágrafos, mas
observou 1.022–1.212 ms ao mover com 200 parágrafos. Remover um parágrafo vazio
nesse volume observou 524–634 ms e a sequência de remoções chegou a 730 ms.
Esses tempos incluem entrada X11 e polling do observador, sob carga de testes;
não medem somente pintura nem demonstram fluidez satisfatória. Os JSONs de
fluidez/reordenação foram conservados. A correção de desempenho permanece
aberta, apesar da integridade e do encerramento aprovados.

Captura/cópia GTK, reconstrução/renderização, reabertura excepcional incerta,
escala, granularidade semântica, dependências externas, retenção/coleta e
E3–E7 continuam abertos. As áreas preservadas não foram coletadas. Os ensaios
usam somente projetos/perfis fictícios. Main conserva o HEAD anterior e sua
alteração preexistente em `Preparar-ponte.sh`; obras reais não foram abertas.

## Conferência

A configuração de CI foi ampliada para compilar o alvo de importação, executar
o percurso de arquivo único e as regressões adaptadas de objetos, planejamento,
escrita e publicação, conservando seus artefatos. Esta revisão local
não foi enviada nem executada na CI remota. As frentes anteriores permanecem
locais e não foram incluídas implicitamente num commit deste lote.

[Evidências e manifesto](evidencias-p5-d9/) incluem compilação, rodada CTest
detalhada, instrumentação, percursos gráficos, hashes das fontes e auditoria
das bases. [Tabela dos 50 casos de entrega](evidencias-p5-d9/gtk-entrega/resultado.md).
Para conferir as fontes e os resultados preservados:

```sh
python3 tests/project_file/verify_file_only_evidence.py
```

Aceite humano, promoção a main e distribuição permanecem distintos desta prova.
