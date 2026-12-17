# SN-04 — correções de movimento, navegação de campos e árvore

Data: 10 de dezembro de 2026, Bahia. Checkout `obj01-audit`, branch
`feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`.
Entrega incremental, sem commit ou envio remoto. As entregas anteriores foram
preservadas. Nenhum projeto autoral foi usado nos testes.

## Defeito reproduzido e correção

Um caso mínimo com quatro parágrafos e uma subseção iniciada e encerrada dentro
de parágrafos reproduziu a recusa de Alt+↑ após remover o agrupamento. O log
anterior à correção está em `evidencias-secoes-sn04-correcoes/reproducao-antes.txt`.
A âncora arquivada continuava impondo limites ativos à reordenação. O mesmo
alcance também prendia novos parágrafos produzidos por Enter no bloco afetado.

O histórico agora acompanha o movimento como evidência histórica. Não é apagado;
quando seu envelope muda de significado, a evidência fica ambígua e conserva a
impressão digital anterior. Referências explícitas permanecem protegidas. O núcleo
testa vínculo de entidade, referência entre documentos, recusa sem alteração no
serviço síncrono, remoção do uso que libera o movimento, desfazer/refazer e
recuperação. Seções estruturais com limites internos também passam a permitir
o movimento de seus blocos, conservando o contexto dos membros restantes.

Ctrl+Tab e Ctrl+Shift+Tab agora percorrem o canvas: título → POV → Tempo →
Lugar → texto e caminho inverso. O teste edita campos durante esse percurso,
confere a atualização do foco e desfaz as edições. A árvore usa a própria seção
como ramo com filhos diretos; não existe mais o intermediário “Passagens”.
Recolher/expandir foi testado sem alterar o manuscrito.

## Validação local

| Verificação | Resultado |
| --- | --- |
| Fontes integradas contra a base preservada | `verificar_base.py --integrado`: ok |
| Núcleo de Seções Narrativas | 135 verificações passaram |
| Suíte nativa CTest completa, sob Xvfb e D-Bus privados | 87/87 passaram, 352,53 s |
| Entrada real GTK ampliada, build local | 28 verificações passaram |
| Regressão visual anterior, escrita/estrutura/contexto | 37 verificações passaram |
| Publicação e privacidade das seções | 15 verificações passaram |
| Teclado no pacote extraído em caminho com espaços | 28 verificações passaram |
| Distribuição: manifesto, recursos e uso real instalado | 6 verificações passaram; 8.294 arquivos conferidos |

A execução GTK ampliada usa eventos reais por xdotool e um observador somente
de leitura. Reproduz subseção parcial ativa, remoção pelo menu do cabeçalho,
movimento do bloco promovido, Enter nesse bloco e movimento do novo parágrafo,
além de histórico já removido. Inclui os testes anteriores de Enter, Backspace
progressivo, Alt+↑/↓, salvar, encerrar e reabrir. A reabertura também confere o
documento usado para reproduzir o defeito. Os logs não apresentaram críticos GTK.

## Pacote compilado

O pacote SN-04 contém o ELF nativo, recursos, modelo fictício `.inde`, launcher
pronto e roteiro. O launcher de demonstração cria cópia e perfil novos; não
compila o programa. O uso normal continua por `bin/inde`. As bibliotecas do
sistema não estão embutidas; os requisitos ficam em `BIBLIOTECAS.json`.

A conferência final do pacote extraído em caminho com espaços passou; os hashes
da entrega são registrados no manifesto desta rodada. O verificador dedicado
confere os resultados de 28 verificações de teclado no executável instalado e
6 verificações de distribuição, incluindo hashes dos arquivos, prévia nativa,
edição, salvamento, integridade SQLite e encerramentos normais.

Pasta pronta: `build-nativo/distribuicao/INDE-SN04-20261210`.
Arquivo: `build-nativo/distribuicao/INDE-linux-x86_64-secoes-sn04-20261210.tar.gz`.
SHA-256 do arquivo: `1ec22ba09aa8c01a0b2c2174aacebe1bbd85c56b594d75bf749900c4406569a2`.

Executar, a partir da raiz deste checkout:

```sh
python3 tests/project_file/verify_sections_corrections_evidence.py
```

## Limites

CI foi ampliada para os novos casos, mas não executada no GitHub nesta rodada.
Validação local não equivale a aceite humano nem a release pública. Não houve
migração de schema ou de projetos reais, alteração de `main`, nem publicação.
O repositório oficial vizinho permaneceu no HEAD anterior, com sua alteração
preexistente de modo em `Preparar-ponte.sh` preservada.

Passagens parciais que seriam fragmentadas e usos semânticos explicitamente
protegidos ainda podem recusar um movimento, com mensagem e sem alteração. Não
foi feita campanha exaustiva de IME, de corridas concorrentes de referências
entre documentos, nem de combinações possíveis de todos os módulos ou de outra
distribuição Linux. As caixas livres e as regras de herança existentes foram
mantidas; o corte não adiciona integrações de tempo ou espaço.
