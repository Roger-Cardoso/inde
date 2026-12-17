# Validação P5-D8 — ciclo gráfico do arquivo único e Comic

Data: 10/12/2026. Branch `feature/inde-p5-single-file`, base Git `e357e11`,
com alterações locais preexistentes de desktop/D4–D7 e outras frentes.
Continuidade autorizada por “prossiga”. Sem commit, push ou execução remota de
CI neste corte. [Contrato](../arquitetura/ARQUIVO-UNICO-P5-D8.md) e
[roteiro](../roteiros/ARQUIVO-UNICO-P5-D8.md).

## Resultado efetivo

| Conjunto | Resultado |
| --- | --- |
| Aplicativo e alvos afetados, GCC / Release | Compilação concluída |
| Núcleo independente de armazenamento | **5/5 testes CTest**, 14,73 s |
| Integração nativa de arquivo/transporte/sessão/tarefa/objetos/recuperação/Comic/metadados/abertura | **13/13 testes CTest**, 68,58 s |
| Instalação e reconhecimento em perfis temporários, mais recibos/widgets de Comic | **3/3 testes CTest**, 46,66 s |
| Bateria por entrada real de teclado/mouse em GTK | **50/50 casos**, nenhum caso pendente na execução final |
| Novo percurso Comic no `.inde` | **8/8 verificações**, com avisos conhecidos registrados |
| Lançador normal, sem observador | Salvar/encerrar pelo teclado e integridade final aprovados |
| Reexecução do teste de widgets após nome/rótulo do campo | Aprovada separadamente; não somada como teste novo |
| Fontes compactadas originais e integrado extraído | Três bases e 758 arquivos integrados conferidos |

Os cinco testes do núcleo independente se sobrepõem a testes da integração.
As verificações internas e os campos dos JSONs não são somados novamente aos
cinquenta casos. A bateria tem 12 casos de sessão, 10 de confirmação, 17 de
operações e 11 de preparação, cujos checkpoints são obrigatórios e ordenados.
Os JSONs conservam verificações auxiliares adicionais de cada cenário.

A integração de desktop usa perfis e prefixos de instalação temporários.
Não instala associações nem muda o aplicativo padrão na sessão pessoal.
Os testes gráficos usam Xvfb e D-Bus privados; não controlam janelas pessoais.
Uma tentativa inicial dentro do ambiente restrito recusou a criação do socket
D-Bus. A execução isolada com acesso aos sockets privados foi permitida e
concluída. O bloqueio anterior de ausência de Xvfb em D4–D7 não se repetiu.

## O que a prova nova cobre

| Corte anterior | Prova agora executada |
| --- | --- |
| D4, Comic no trabalhador | Teste dos widgets reais e percurso por teclado/mouse, com cancelamento antes/depois do COMMIT privado, publicação, interrupção e retomada |
| D5, contexto/manifesto | Etapa de metadados alcançada com janela responsiva; cancelamento conserva arquivo e texto; demais operações atravessam a preparação real |
| D6, domínio nativo preparado | Abertura/criação/cópia/troca e restauração, conferência de vínculo anterior, cancelamento permitido antes da publicação, cancelamento selado depois dela e saída pendente durante carga |
| D7, recibo textual | Desfazer até o Documento persistido, chegar à etapa de recuperação, cancelar sem confirmar e repetir conferindo avanço do recibo privado |

O teste adicional de Comic compara o livro completo serializado do banco
privado com o livro reconstruído dos blocos incorporados ao `.inde`. Confere
também a fala apresentada depois de recuperar e depois de encerrar/reabrir.
O cancelamento externo posterior ao COMMIT privado conserva a revisão do
Comic; a próxima tentativa publica esse conteúdo sem gerar outra revisão
nativa do livro. A interrupção é um SIGKILL deliberado num processo fictício.

## Falhas das primeiras tentativas e correções

As primeiras tentativas ficam preservadas, sem serem apresentadas como verdes:

- O primeiro percurso de Comic não localizava um TextView genérico que não
  era exposto pelo observador. O campo recebeu nome estável e rótulo de
  acessibilidade. O observador lê o buffer desse campo; as mudanças continuam
  sendo feitas por teclado/mouse.
- A leitura imediata do clipboard após Ctrl+C podia acontecer antes do evento
  GTK. A conferência da apresentação passou a usar o buffer somente de leitura
  do observador depois de uma observação nova, sem usar o clipboard como prova.
- Uma primeira bateria coincidiu com a relinkagem do executável, impedindo
  iniciar um de seus novos processos. A bateria final foi executada depois
  da compilação, com o executável estável.
- O driver de operações podia observar a janela ociosa antes de Ctrl+S iniciar
  a tarefa. Ele agora espera uma etapa real dos objetos, libera a tarefa e
  só depois confere revisão/conteúdo. A revisão esperada e a paginação de 108
  estados continuam sendo exigidas.
- O driver de preparação tinha a mesma corrida na confirmação sem alterações.
  Esse percurso agora espera a etapa real. A tecla seguida de desfazer usa
  uma sequência de entrada sem esperar uma observação intermediária que
  permita ao autosave mudar a precondição. Os checkpoints de recuperação,
  cancelamento e recibo continuam obrigatórios.

A primeira bateria registrou 29 casos aprovados, dois marcados como falha e
19 não executados; três cenários foram interrompidos. O cenário interrompido
ao iniciar um processo ficou sem observação nova para classificar o caso.
A execução final aprovou os cinquenta casos em sua ordem completa. A evidência
da primeira tentativa não é substituída pela final.

## Avisos e limites

O GTK emitiu `Can't handle >16bit keyvals`: 885 linhas no primeiro processo do
percurso de Comic, também observadas nos drivers existentes. Os sete controles
funcionais do novo percurso passaram antes da checagem adicional de avisos.
Uma tentativa com tabela Compose própria não eliminou a ocorrência e não é
apresentada como correção. Uma sondagem com avisos fatais, sem a mesma entrada
interativa, não capturou o aviso antes do timeout; não se atribui uma causa
específica a partir dessa sondagem.

O teste final registra todas essas linhas em `comic-avisos.json`, recusa outro
aviso GTK e recusa erros críticos GTK/GDK/GObject. As oito verificações finais
passaram; isto significa ausência de críticos e de avisos GTK desconhecidos
nesse percurso, não ausência de avisos ou certificação de métodos de entrada.
O aviso de keyvals continua pendente de diagnóstico específico.

O progresso do loop durante gates/reservas comprova que ele continua recebendo
eventos nessas fronteiras. Não mede percentis de latência natural nem certifica
100 ms, tamanho máximo, perda elétrica ou todos os sistemas de arquivos.
Captura/cópia GTK, reconstrução/renderização, escala, reabertura excepcional
incerta, gestão das áreas preservadas, dependências externas, granularidade
semântica e E3–E7 continuam abertos. Não houve nova execução de sanitizers nem
da suíte geral histórica de 103 casos neste corte.

## Proveniência e reprodução

As mudanças desta retomada abrangem o rótulo/nome do campo Comic, observação
de seu buffer, sincronização de dois drivers, novo driver Comic, configuração
de CI e documentação/evidências. O registro inicial de arquivos modificados
e os hashes anteriores estão em `baseline.json` e `status-inicial.txt`.
As alterações anteriores de D4–D7 e das outras frentes permanecem locais.

Main conserva HEAD `d41a5c9b9809ca7d40beb6ff10f22f1a5b451e0b` e a alteração
preexistente em `Preparar-ponte.sh`. Não foram abertas obras reais ou migrados
schemas/projetos autorais. Os manifestos históricos A–D7 não foram reescritos.

A CI foi configurada para o novo percurso e para reter seus artefatos. Não há
resultado remoto desta revisão local; os seis trabalhos aprovados em D3
continuam vinculados ao código histórico daquela execução.

Consulte [as cinquenta aprovações](evidencias-p5-retomada-20261210/gtk-final/resultado.md)
e [as evidências preservadas](evidencias-p5-retomada-20261210/). O manifesto
identifica fontes e resultados locais por SHA-256. Para conferir:

```sh
python3 tests/project_file/verify_consolidation_evidence.py
```

A validação técnica não substitui aceite humano, promoção a main ou release.
