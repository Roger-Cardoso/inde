# Validação de Seções Narrativas — SN-01

Registro da entrega anterior. A apresentação foi revista após a correção do
autor: veja a [validação da correção visual](VALIDACAO-SECOES-SN-01-VISUAL.md).
O manifesto deste registro descreve o snapshot anterior; as fontes atuais
seguem o novo registro, preservando as evidências históricas.

Data: 10/12/2026, Bahia. Implementação local em `obj01-audit`, branch
`feature/inde-p5-single-file`, HEAD base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`.
Frentes locais preexistentes preservadas. Sem commit, push, publicação remota,
obra autoral aberta ou migração de schema. Nome e intenção vêm das conversas
recuperadas e do registro do Dot fornecido pelo autor sobre Cardoso/Jr.

## Resultado e alcance

| Conjunto local | Resultado |
| --- | --- |
| Compilação completa Release | Aprovada |
| Regressão CTest nativa | 87/87, 353,28 s |
| Núcleo focal final | 34 verificações aprovadas |
| Percurso gráfico final | 18 verificações aprovadas na rodada completa final |
| Projeção/publicação e privacidade | 15 verificações aprovadas |
| Fontes congeladas | Três compactados e 758 arquivos integrados conferidos |
| Regeneração determinística do overlay | Conferida; sem editar a base congelada |

O novo núcleo faz parte da regressão nativa, portanto os números não são
somados como testes independentes. A prova gráfica é um percurso composto,
com controles de resultado em uma sessão e reabertura, não uma certificação
integral de todas as combinações de interface.

A rodada de 87 antecedeu os últimos ajustes focais de mensagem/validação,
recusa de fonte futura e guardas da lista em composição/vista filtrada. O núcleo
final foi recompilado com avisos estritos e passou em 34 controles. O percurso
gráfico final foi executado com a compilação final. Não houve nova rodada de
ASan/UBSan/LSan neste corte nem execução remota da CI. O teste GitHub da suíte
usa loopback, sem publicar no GitHub.

## Núcleo e persistência

Os controles verificam criação vazia, escrita em seu interior, três níveis,
herança independente, origem por campo, retorno por posição, alteração no
superior, preservação da redação ao herdar, retomada do texto livre, snapshot,
desfazer/refazer, árvore inválida, pai ausente, ciclo, fonte futura recusada sem
downgrade, retirada com duas políticas, saída explícita, Unicode, apagamento
com registro órfão preservado e reordenação de parágrafos dentro do superior.

A prova usa SQLite nativo e depois confirma/reabre um arquivo único por
FileSession/ProjectService. Não usa uma persistência paralela de demonstração.
A anotação reutiliza os codecs e os mecanismos de história/recuperação do
Documento. Isso não certifica perda elétrica em todos os sistemas de arquivos
ou cada interrupção possível durante uma operação de seção.

## Interface real

O driver cria fixture/perfil novos, usa Xvfb/D-Bus/xfwm4 privados, envia mouse e
teclado X11 e consulta um observador de leitura. Não conclui formulários por
sinais GTK ou API de resposta. Confere validação do formulário, criação antes
de escrever, contexto aninhado, retomada, edição da herança com redação guardada,
retirada do agrupamento e desfazer, menu contextual, troca para Texto, texto
confirmado no arquivo, reabertura e dois encerramentos normais. Capturas do
formulário e da especialidade foram inspecionadas.

O aviso não fatal conhecido `Can't handle >16bit keyvals` permanece nos logs.
O driver recusa Gtk/Gdk/GLib-GObject críticos. Acesso gráfico exigiu execução
local permitida para sockets X11/D-Bus; não foi usado o desktop autoral :0.

## Publicação

A fixture semântica real inclui seção ativa com valores contendo `SEGREDO-`,
seção vazia e seção retirada. A tradução pública omite essas anotações e suas
âncoras privadas. Seus nomes não viram cabeçalhos/cenas. A prova busca segredos
em todos os arquivos públicos, mantém texto/contagem de palavras, confere a
fixture com os três casos e mantém as recusas sem saída parcial e a reabertura.
Retirar agrupamento conserva registro arquivado privado e âncora, preservando
referências e a classificação de privacidade.

## Tentativas e correções conservadas

- Configuração/compilações iniciais recusaram arquivo de teste ainda ausente,
  include/assinaturas incorretos e a contagem exata de uma substituição no
  gerador. Foram corrigidos; nenhum aviso foi suprimido.
- O primeiro percurso gráfico encontrou dupla liberação do formulário: o novo
  callback descartava um OverlayDialog que já se autodescarta na resposta do
  rodapé. A liberação foi ajustada ao contrato existente. Botões internos da
  lista continuam com descarte adiado próprio; erros de formulário usam a
  retenção existente, com limpeza do aviso quando se edita o campo.
- Os drivers seguintes passaram a usar Return explícito e conferir inserção
  no cursor observado, respeitando parágrafos posteriores já existentes.
- A reabertura restaura o Documento já aberto; o driver deixou de exigir um
  botão da biblioteca nesse caso.
- Depois da retirada/desfazer, uma tentativa chegou à troca de especialidade
  antes de terminar o fechamento do menu nativo. O driver agora confere o
  fechamento observado antes de clicar e a ativação real de Texto. Outra tentativa acertou uma
  posição anterior ao assentamento do layout; os cliques agora exigem
  coordenadas estáveis em observações distintas. As provas
  parciais não são somadas para fabricar uma execução completa.

## Limites e continuação

Este corte oferece texto livre permanente, consulta, lista, realces e operações
iniciais na mesma folha. Integrações com Tempo/entidades/mapa ainda não estão na
interface. Declarações semânticas anteriores não foram convertidas em texto
livre nem incorporadas automaticamente ao resolvedor novo.

Cabeçalhos embutidos por seção, apresentação hierárquica mais elaborada,
abrangências independentes cruzadas, divisão/mesclagem, clipboard semântico e
movimentos com prévia de alternativas continuam como próximos cortes. Movimentos
que fragmentariam abrangências são recusados. Não foi implementada escolha
silenciosa de novo pai, interpretação de texto livre ou correção de prosa.

Continuam as cotas semânticas existentes, inclusive registros arquivados, e
limite de 64 pais. Não há nova certificação de escala, longa sessão, todos os
IMEs/teclados/HiDPI, projeções de objetos ou edição por builds anteriores. As
questões de fluidez já registradas no P5-D9 permanecem abertas.

Main conserva o HEAD `d41a5c9b9809ca7d40beb6ff10f22f1a5b451e0b` e sua alteração
preexistente em `Preparar-ponte.sh`. As evidências históricas P5 não foram
reescritas para combinar com esta fonte posterior.

## Reprodução

```sh
bash scripts/demos/Abrir-demo-secoes-narrativas.sh
build-nativo/inde_narrative_sections_tests
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  python3 tests/project_file/test_native_sections.py /tmp/inde-secoes-novo
python3 tests/semantic/check_projection.py /tmp/inde-secoes-publicacao-novo
python3 tests/project_file/verify_sections_evidence.py
```

Os destinos de ensaio devem ser novos. Não recompilar enquanto os drivers
estiverem iniciando o aplicativo. CI ampliada para núcleo, percurso e privacidade,
ainda sem envio/execução remotos. O manifesto confere fontes selecionadas e
artefatos conservados; aceite humano e promoção permanecem etapas distintas.

[Contrato](../arquitetura/SECOES-NARRATIVAS-SN-01.md) e
[roteiro](../roteiros/SECOES-NARRATIVAS-SN-01.md).
