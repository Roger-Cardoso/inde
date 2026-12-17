# SN-07 — vazio próprio ao mover o último bloco

11 de dezembro de 2026, Bahia. Checkout `obj01-audit`, branch
`feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`.
Entrega incremental, sem commit ou envio remoto. Projetos autorais, `main` e
entregas anteriores preservados. Sem mudança de schema ou migração.

## Problema e regra corrigida

O teste anterior à correção falhou com
`Moving the last root block did not leave a new empty paragraph`.
O movimento esvaziava o alcance da seção junto ao próximo bloco, deixando a
fronteira suscetível a capturar esse vizinho. Ao subir, a vaga estrutural
também podia ser posicionada antes do vizinho trocado, em vez de depois dele.

Agora, retirar o último bloco próprio reserva um **parágrafo vazio real e
novo** na origem. A regra vale para seções e subseções, ao subir ou descer,
inclusive quando o bloco retirado já era vazio. O bloco movido conserva ID,
texto, estilos, referências e cursor; os vizinhos conservam seu pertencimento.
Um desfazer reverte movimento e reserva juntos; refazer recupera o mesmo ID
reservado. Mover novamente um órfão no fim não cria preenchimentos extras.

Não há preenchimento em massa ao abrir projetos. Um pai que já continha só
subseções continua válido. A reserva é consequência do movimento aceito que
esvaziou a origem; a entrada explícita da SN-06 continua atendendo cabeçalhos
preexistentes sem parágrafo próprio.

## Validação local

| Verificação | Resultado |
| --- | --- |
| Base integrada preservada | `verificar_base.py --integrado`: ok |
| Núcleo de Seções Narrativas | 235 verificações passaram |
| Suíte nativa completa, Xvfb e D-Bus privados | 87/87 passaram; 385,72 s |
| Reserva do último bloco, teclado real | 24 verificações passaram |
| Regressão de teclado | 35 verificações passaram |
| Hierarquia e entrada nos cabeçalhos | 23 verificações passaram |
| Regressão de escrita e estrutura | 37 verificações passaram |
| Publicação e privacidade | 15 verificações passaram |
| Reserva no executável extraído em caminho com espaços | 24 verificações passaram |
| Regressão de teclado no executável extraído | 35 verificações passaram |
| Distribuição: manifesto, recursos, edição, salvar e encerrar | 6 verificações passaram; 8.294 arquivos conferidos |

Os testes do núcleo incluem raiz/subseção × subir/descer, seleção no bloco
movido, caracteres Unicode, IDs, estilos, referências nomeadas e alternativas
no bloco de origem e no vizinho. O vazio novo fica fora das alternativas dos
blocos existentes. Incluem também saída sucessiva de um bloco vazio da filha
para o pai e para a raiz do documento, com identidades independentes.

As campanhas gráficas usam mouse e teclado reais por xdotool, com uma sonda
somente de leitura. Verificam o campo vazio utilizável, o contexto do cursor,
o vizinho fora da seção, undo/redo, salvar, encerrar e reabrir mantendo os IDs.
São arquivos fictícios e perfis privados. Nenhuma janela do usuário é encerrada.

## Entrega e conferência

Pasta pronta: `build-nativo/distribuicao/INDE-SN07-20261211`.
Arquivo: `build-nativo/distribuicao/INDE-linux-x86_64-secoes-sn07-20261211.tar.gz`.
SHA-256 do arquivo: `493276fcf6b45cedaa23a085f888f88fabad9013c15110b8bce758af575874ff`.
O manifesto de evidências registra hashes das fontes, resultados e entrega.
O hash do ELF extraído corresponde ao build nativo, e o modelo extraído
corresponde ao arquivo fictício preparado pelo núcleo. As mensagens de perda
do D-Bus/X11 ao finalizar as sessões privadas são de encerramento do ambiente;
os processos do aplicativo encerraram normalmente, sem críticos GTK nos logs
de criação e reabertura da campanha de reserva.

```sh
python3 tests/project_file/verify_sections_refill_evidence.py
```

O roteiro de uso está em `docs/roteiros/SECOES-NARRATIVAS-SN-07.md` e no pacote.
Os documentos **Último bloco — seção**, **Último bloco — subseção** e
**Último bloco — vazio** demonstram a regra. `Abrir-INDE-Seções` executa o
programa nativo já compilado com cópia fictícia e perfil separados; `bin/inde`
é a entrada normal para retomar uma cópia ou abrir outro arquivo.

## Limites

A CI foi ampliada com a campanha de reserva, mas não executada remotamente.
A validação usa Release no Linux local; não inclui nova campanha de
sanitizadores, IME, outra distribuição ou todas as combinações de objetos e
marcações parciais. A causa exata da duplicação intermitente discutida na
SN-06 continua sem reprodução conclusiva e não é declarada resolvida aqui.
O histórico das evidências anteriores permanece preservado; hashes de fontes
registrados em cortes antigos descrevem aqueles cortes, não as fontes atuais.
