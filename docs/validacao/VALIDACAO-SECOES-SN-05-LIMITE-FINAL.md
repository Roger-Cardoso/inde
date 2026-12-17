# SN-05 — saída de seção no limite final da leitura

Data: 11 de dezembro de 2026, Bahia. Checkout `obj01-audit`, branch
`feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`.
Trabalho incremental sem commit ou envio remoto. Demonstrações e perfis
fictícios separados; entregas SN-02, SN-03 e SN-04 preservadas.

## Reprodução e mudança

O teste anterior à correção falha com
`Alt Down at end of document failed to leave exactly one narrative scope`.
A implementação retornava ao detectar o último bloco antes de considerar
qualquer mudança de escopo; o motor também descartava operações cuja ordem
física não mudasse, mesmo recebendo um plano explícito de limites narrativos.

No limite final, Alt+↓ agora deixa um escopo por vez, até a raiz do documento.
Não exige um vizinho órfão ou uma seção irmã. Os alcances são ajustados pelo
mesmo planejamento da reordenação existente. O bloco conserva seu texto,
identidade, ordem física e seleção. Se ficar vazia, a seção permanece com
fim fechado. Depois da saída completa, novo Alt+↓ não altera o documento.

A regressão inclui três níveis até o fim, reintegração com Backspace, raiz com
bloco único Unicode e seleção, referência nomeada e estilo intactos, parágrafo
final vazio, seção começando dentro do parágrafo final, desfazer/refazer e
snapshot de recuperação. O teste gráfico também salva e reabre o bloco órfão.

## Evidências

| Verificação local | Resultado |
| --- | --- |
| Base integrada preservada | `verificar_base.py --integrado`: ok |
| Núcleo de Seções Narrativas | 153 verificações passaram |
| Suíte nativa completa sob Xvfb e D-Bus privados | 87/87 passaram, 399,09 s |
| Teclado real no editor compilado | 35 verificações passaram |
| Repetição no pacote extraído em caminho com espaços | 35 verificações passaram |
| Publicação e privacidade dos contextos | 15 verificações passaram |
| Distribuição relocável, recursos, edição, salvar e reabrir | 6 verificações passaram; 8.294 arquivos conferidos |

Os resultados finais, logs e hashes ficam em
`evidencias-secoes-sn05-limite-final/manifesto.json`. O verificador exige
os resultados concluídos do núcleo, suíte CTest e entrada real, incluindo a
repetição no pacote extraído em um caminho com espaços:

```sh
python3 tests/project_file/verify_sections_terminal_evidence.py
```

O primeiro teste gráfico parou antes de abrir o documento: com as novas
fixtures, o cartão aguardado ficou abaixo da janela inicial. O driver passou
a redimensionar a janela antes de exigir que esse cartão pudesse receber
clique. Essa tentativa incompleta é preservada como evidência e não conta
como uma execução aprovada. A segunda execução passou pela saída dos três
níveis, mas revelou que a fixture de bloco único ainda estava sem seu conteúdo
persistido no executável de teste usado. A recompilação definitiva da fixture
foi conferida também por leitura SQLite antes da nova rodada. Essas tentativas
não são contadas como passe completo. O estado do aplicativo foi apenas observado;
as ações de edição são eventos reais de teclado e mouse por xdotool.

## Entrega e limites

Pasta pronta: `build-nativo/distribuicao/INDE-SN05-20261211`.
Arquivo: `build-nativo/distribuicao/INDE-linux-x86_64-secoes-sn05-20261211.tar.gz`.
SHA-256: `76099da18d385cb1e71d2c8596e67938245f99bfc36c53664cb51f8c6cd9702a`.
O ELF do pacote corresponde ao binário testado no build, e o modelo entregue
corresponde ao arquivo fictício conferido no núcleo; hashes verificados.

A pasta pronta usa `Abrir-INDE-Seções`, que prepara uma cópia fictícia e um
perfil novo e abre o executável já compilado. O fluxo normal usa `bin/inde`.
O roteiro contém o documento **Limite final — seções** para testar a saída
progressiva e **Limite final — bloco único** para o agrupamento que fica vazio.

Não há migração de schema ou de projetos reais. `main` e os projetos autorais
não foram alterados. A CI incorpora o caso novo, mas não foi disparada no
GitHub nesta rodada. Alt+↑ no primeiro bloco mantém seu comportamento anterior.
Não foi realizada campanha exaustiva de IME, todas as combinações de objetos,
concorrência entre documentos ou instalação em outra distribuição Linux.
