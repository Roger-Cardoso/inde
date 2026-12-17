# Validação — Seções Narrativas SN-02, estrutura e entrega nativa

10 de dezembro de 2026. Checkout `obj01-audit`, branch
`feature/inde-p5-single-file`, HEAD base
`e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Alterações locais incrementais sobre
a árvore de trabalho já existente; não é um commit limpo ou uma release pública.

## Resultado implementado

O próximo corte fecha divisão e união de seções com prévia no editor nativo.
Preserva os cabeçalhos compactos SN-01, os campos na mesma linha, herança por
edição e a mesma folha em todas as especialidades. Os novos comandos estão no
menu de botão direito do cabeçalho. A edição de contexto continua no cabeçalho.

“Dividir no cursor…” produz duas irmãs sem modificar a prosa ou as identidades
dos parágrafos. Requer início de parágrafo dentro da seção e não atravessa um
filho. O autor escolhe conservar contexto nas duas partes ou fazer a segunda
herdar do pai. Filhos à direita são reatribuídos conservando suas identidades.
Objetos próprios podem ficar na primeira ou ser atribuídos, em conjunto, à
segunda. A geometria e a ordem dos objetos não mudam.

“Unir à próxima seção…” requer duas irmãs consecutivas, resolvidas e não vazias.
A prévia oferece conservar a segunda como passagem interna, mantendo seu
contexto, ou retirar seu agrupamento e promover filhos/objetos à primeira.
Campos locais dos filhos permanecem. Relações explícitas protegem a identidade
que seria retirada. Texto fora das duas seções não é incorporado silenciosamente.

A prévia mostra os valores e as mudanças contextuais nos filhos. Cancelar não
edita. Confirmar exige o mesmo documento/época/revisão da prévia e usa a transação
normal, com desfazer/refazer, salvamento e recuperação existentes. O contrato
completo está em `docs/arquitetura/SECOES-NARRATIVAS-SN-02-ESTRUTURA.md`.

## Resultados locais finais

| Verificação | Resultado |
|---|---:|
| Compilação Release nativa completa e ajuste final da interface | Aprovados |
| Suíte nativa completa, com Xvfb e D-Bus privados | 87/87, 512,62 s |
| Verificações focais de Seções Narrativas | 95 aprovadas |
| Percurso gráfico da folha comum, por entrada real | 37 aprovadas |
| Publicação/projeção e privacidade | 15 aprovadas |
| Verificações obrigatórias desktop/install na montagem | 2/2 |
| Distribuição extraída e deslocada, por entrada real | 6 aprovadas |
| Arquivos da distribuição conferidos pelo manifesto | 8.294 |
| Base integrada congelada, schema 37 | 758 arquivos conferidos |

Os conjuntos se sobrepõem: o teste focal também integra a suíte nativa e gera
os dados fictícios do percurso gráfico. Não se devem somar esses números como
se fossem casos independentes. A rodada final da suíte usou o executável após
a troca da seleção de política por duas opções visíveis.

O núcleo cobre políticas de contexto, Unicode, identidade de filhos/parágrafos,
pertencimento de objetos, retirada protegida por relações, recusa de cortes
inválidos, irmãs intermediárias, texto fora do alcance, snapshot de recuperação
e restauração exata por desfazer/refazer.

O percurso gráfico cobre a escrita e os cabeçalhos SN-01, seções vazias,
herança por edição, objetos dentro/fora da jurisdição, divisão e cancelamento,
desfazer/refazer, ambas as políticas de união, salvamento e leitura posterior
do arquivo único, promoção dos filhos, restauração de seção antiga e dois
encerramentos normais, sem críticos GTK nos logs dos aplicativos.

## Entrega efetivamente aberta

Pasta pronta: `build-nativo/distribuicao/INDE-SN02-20261210`.
Entrada: `Abrir-INDE-Seções`. ELF compilado: `bin/inde-especial`.
Entrada normal: `bin/inde`, que prepara recursos e perfil.
Arquivo para transporte:
`build-nativo/distribuicao/INDE-linux-x86_64-secoes-sn02-20261210.tar.gz`.

A demonstração não compila nada. Copia `DEMONSTRACAO.inde` para uma nova pasta
`testes/secoes-…` e usa perfil próprio. Para retomar a mesma cópia, abra seu
`Projeto.inde` pela entrada normal. O modelo fictício permanece intacto.
`ROTEIRO.md` acompanha a distribuição.

A prova abriu a entrada de demonstração, encerrou normalmente, conferiu a cópia
e o perfil isolados e abriu novamente pela entrada instalada com observador.
Em um caminho com espaços, usou o comando estrutural e a prévia, cancelou,
escreveu no Rascunho livre, criou automaticamente a seção, salvou e encerrou.
O arquivo foi reaberto por transporte, o texto conferido no SQLite e
`PRAGMA integrity_check` retornou `ok`. O teste conferiu todos os 8.294 hashes
antes de abrir. Depois a pasta foi apenas renomeada para o caminho de entrega.

SHA-256 do ELF:

```text
644f77caa9cd1e82a9c00c178629f2bba099a202143808525206c84751557914
```

SHA-256 do arquivo compactado, 682.744.241 bytes:

```text
ea752e5387dccb06beee9dbf4c82f98800f35b74b51b88cae68725427a8374a2
```

É um candidato Linux x86_64 para o ambiente registrado em `BIBLIOTECAS.json`.
As bibliotecas de sistema não estão embutidas. A qualificação em outra
distribuição/computador e o aceite humano não foram realizados. O marcador
`global_round: deferred` é o estado padrão de qualificação da distribuição do
empacotador; a suíte nativa local desta rodada está registrada acima.

## Tentativas e correções durante a validação

A primeira tentativa da suíte foi iniciada sem display privado e sob restrições
que impediram o emulador HTTP local. Houve falhas de ambiente nos testes de
Comic UI e GitHub, e a sessão terminou antes do fim; não foi uma rodada completa.
A repetição com Xvfb, D-Bus e loopback local concluiu os 87 testes com sucesso.

Na primeira tentativa gráfica, selecionar a segunda política por End/Return no
ComboBox não mudou a escolha. Não foi demonstrada falha da operação no núcleo.
A interface passou a apresentar ambas as políticas visivelmente, com escolhas
mutuamente exclusivas, e a automação passou a clicar na alternativa desejada.

Na segunda tentativa, a injeção rápida de teclado produziu “Salo” em vez de
“Salão” sob carga. A espera pelo texto exato expirou antes da confirmação.
O intervalo de injeção foi aumentado para 40 ms e esse cenário usa “Jardim”.
Não foi concluído como defeito de persistência. O manuscrito Unicode continua
no percurso e o núcleo verifica suas posições. A terceira tentativa gráfica
concluiu as 37 verificações. Os registros das tentativas foram preservados.

## Fronteiras e lacunas

Não foram implementadas faixas independentes que cruzam seções, movimentação
avançada com alternativas contextuais, corte através de um filho, união de
seções vazias nem integrações estruturadas com Tempo/Mapas/entidades. Texto livre
continua permanente. A divisão de objetos próprios é uma escolha de conjunto;
não infere uma distribuição individual pela ordem visual. Essa escolha foi
coberta no núcleo, sem um percurso gráfico específico para todas as combinações
de objetos, composição e históricos distintos.

O snapshot de recuperação é coberto; não houve nova campanha de falhas de disco
ou de interrupção em todos os pontos das novas operações. Não houve rodada nova
de sanitizers nem teste de IME em todos os layouts de teclado. Os críticos GTK
dos aplicativos foram tratados como fatais nos percursos; avisos de portal,
PipeWire e desligamento do display privado constam nos logs e não equivalem a
falha dos testes ou dos encerramentos dos aplicativos.

Nenhum projeto autoral foi aberto, migrado ou regravado. Nenhuma tabela/schema
novo foi introduzido neste corte. A `main` permaneceu sem alterações desta
rodada; o modo preexistente de `Preparar-ponte.sh` no checkout oficial foi
preservado. Não houve commit, push, implantação, registro do candidato no desktop
pessoal nem execução remota da CI. O workflow existente executa o driver gráfico
atualizado quando for disparado; isso não é prova de uma execução remota.

## Reprodução e evidências

```sh
cmake --build build-nativo --parallel 2
build-nativo/inde_narrative_sections_tests /tmp/novo-sn02-core
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  env GDK_BACKEND=x11 GSK_RENDERER=cairo GTK_A11Y=none \
  ctest --test-dir build-nativo --output-on-failure
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  python3 tests/project_file/test_native_sections.py /tmp/novo-sn02-gtk
python3 tests/semantic/check_projection.py /tmp/novo-sn02-publicacao
python3 tests/project_file/verify_sections_structure_evidence.py
```

Use destinos novos: os geradores recusam sobrescrever evidências anteriores.
`tests/project_file/test_sections_package.py` documenta e executa a conferência
da distribuição com o caminho do pacote e uma pasta nova de saída.

O manifesto em `docs/validacao/evidencias-secoes-sn02-estrutura/manifesto.json`
liga fontes relevantes, relatórios, logs, resultados, imagens, ELF e arquivo
compactado por SHA-256. A base congelada conserva o hash
`554623abec5d7c3c175dab2aa6bbabc8a95abd6e3d98a27191cea0260a4965c4`.
Os manifestos dos cortes anteriores permanecem históricos; seus hashes de
fontes não devem ser apresentados como hashes das fontes após este incremento.
