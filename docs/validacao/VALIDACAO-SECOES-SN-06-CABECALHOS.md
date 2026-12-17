# SN-06 — hierarquia, cabeçalhos sem escrita e criação

11 de dezembro de 2026, Bahia. Checkout `obj01-audit`, branch
`feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`.
Entrega incremental sem commit ou envio remoto. Nenhum projeto autoral foi
migrado ou editado. As entregas anteriores foram preservadas.

## Investigação dos dois relatos

O caso de Alt+↑ foi reproduzido antes da correção com uma raiz, um pai sem prosa
direta e uma filha que contém os blocos. O teste falhou com
`Alt Up skipped the parent with no direct prose`. A escolha do parágrafo
anterior como destino pulava o pai intermediário. O planejamento agora admite
essa posição estrutural, sem precisar fabricar um parágrafo ou mudar a prosa.

Uma cópia de demonstração usada pelo usuário foi consultada por SQLite em
modo somente de leitura. Não foi aberta para edição, migrada ou incluída nas
evidências. Os metadados mostraram uma seção vazia fechada e outra seção na
mesma posição inicial, com identidades e horários de criação distintos. Havia
também evidência ambígua que precisa permanecer sob revisão. Isso não permite
atribuir a duplicação a um duplo disparo do atalho.

Uma campanha independente na SN-05 preservada testou criação rápida de irmãs
e filhas seguida de digitação imediata, além de manter Ctrl+Enter pressionado.
As 12 verificações dessa campanha passaram; não reproduziram criação espontânea
de seções adicionais. A sequência original exata continua não identificada.

A falta de campo próprio foi corrigida: o cabeçalho sem parágrafo recebe uma
entrada que endereça a seção pelo ID. O primeiro texto ou Enter estabelece o
parágrafo real. Duas irmãs coincidentes continuam editáveis separadamente,
e a digitação nessa entrada conserva a seção escolhida, sem criar outra para
receber o texto. O pai sem prosa pode receber escrita antes da filha, mantendo
as identidades dos blocos que já existiam.

## Validação e tentativas

| Verificação local | Resultado |
| --- | --- |
| Base integrada preservada | `verificar_base.py --integrado`: ok |
| Núcleo de Seções Narrativas | 172 verificações passaram |
| Suíte nativa completa, Xvfb e D-Bus privados | 87/87 passaram, 377,98 s na rodada final |
| Hierarquia e entrada nos cabeçalhos, teclado real | 23 verificações passaram |
| Regressão de teclado anterior | 35 verificações passaram |
| Regressão anterior de escrita e estrutura | 37 verificações passaram |
| Publicação e privacidade | 15 verificações passaram |
| Hierarquia no pacote extraído em caminho com espaços | 23 verificações passaram |
| Teclado no pacote extraído | 35 verificações passaram |
| Distribuição: manifesto, recursos, escrita e arquivo íntegro | 6 verificações passaram; 8.294 arquivos conferidos |

A primeira rodada da entrada nova detectou letras invertidas ao digitar muito
rapidamente: o cursor vazio local sobrescrevia o cursor canônico. A sincronização
foi corrigida e a campanha repetida passou. Esse log incompleto é preservado;
não conta como aprovação. Os testes de limite final, colagem multilinha e pai
e filha vazios no mesmo ponto também orientaram os ajustes do núcleo.

Os testes reais observam o estado por uma sonda somente de leitura; as ações
são eventos de mouse e teclado por xdotool. Incluem promoção ao pai, desfazer,
digitação rápida, contagem de seções, pertencimento, IDs de parágrafos, salvar,
encerrar e reabrir. A regressão anterior de teclado e as 37 verificações de
escrita, herança, divisão, união e restauração foram executadas novamente.

Os resultados finais e hashes ficam em
`evidencias-secoes-sn06-cabecalhos/manifesto.json`. Conferência:

```sh
python3 tests/project_file/verify_sections_header_evidence.py
```

## Entrega e limites

Pasta pronta: `build-nativo/distribuicao/INDE-SN06-20261211`.
Arquivo final: `build-nativo/distribuicao/INDE-linux-x86_64-secoes-sn06-20261211.tar.gz`.
SHA-256: `5bef02cb2c5fe4129de8f1f8e96f906b54af4b4858ab02938ce3d0f3659bfb9e`.
O hash do ELF extraído corresponde ao build nativo, e o modelo extraído
corresponde ao arquivo fictício preparado pelo núcleo. A conferência de uso
real no pacote terminou sem críticos GTK nos logs de criação e reabertura.

A primeira montagem foi interrompida para completar as regras de Backspace e
Delete do campo novo. O arquivo parcial foi preservado com sufixo `.incompleto`
e não constitui entrega. A versão final passa novamente pela regressão e pelo
empacotamento completo, incluindo a conferência do executável extraído.

O pacote inclui o ELF já compilado, os recursos e um modelo fictício. A entrada
`Abrir-INDE-Seções` cria cópia e perfil separados; o fluxo normal continua por
`bin/inde`. Os documentos **Pai sem texto próprio** e **Cabeçalho vazio — irmãs**
servem para reproduzir os dois casos corrigidos.

A CI foi ampliada, mas não executada no GitHub nesta rodada. Não há mudança de
schema, limpeza de projetos reais ou alteração de `main`. A origem exata da
duplicação intermitente ainda não foi demonstrada. Não se declara resolvida
por uma deduplicação automática; o corte resolve o salto de hierarquia e a
ausência de um destino de escrita explícito nos cabeçalhos vazios.

Não foi feita campanha exaustiva de IME, todas as combinações de objetos,
reorganização com todas as formas de marcação parcial ou outra distribuição
Linux. A rodada usa o build Release, sem nova campanha de sanitizadores.
Evidências ambíguas preexistentes não são certificadas silenciosamente.
