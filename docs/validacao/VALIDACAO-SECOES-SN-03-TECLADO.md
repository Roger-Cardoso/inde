# Validação SN-03 — Enter, Backspace, movimento e executável

10 de dezembro de 2026. Branch `feature/inde-p5-single-file`, checkout
`obj01-audit`, HEAD base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`.
Incremento local sobre as alterações já existentes, sem commit ou promoção.

## Comportamentos solicitados

- Enter simples cria outro parágrafo na seção atual e leva a digitação para ele.
  Cobre posição interna, fim fechado, parágrafos vazios consecutivos e escrita
  imediata. A regra também opera na especialidade Texto, na folha comum.
- Na especialidade Seções Narrativas, Backspace no início de um bloco órfão
  incorpora primeiro à seção base anterior. Novas pressões descem um nível por
  vez na cadeia que termina imediatamente antes. Texto, separadores e IDs são
  preservados. Limites antes da quebra ou incluindo a quebra são aceitos.
- Alt+↑/↓ reordena o bloco atual por identidade, conserva o deslocamento do
  cursor e permite entrar e sair do contexto das seções. Ctrl+setas continua
  navegando pelo texto. Marcações protegidas não são partidas silenciosamente.
- A mensagem descritiva acima de Ferramentas de Seções Narrativas foi retirada.
  Os cabeçalhos compactos e os campos na mesma linha foram preservados.

Backspace no início da primeira linha de uma seção continua removendo seu
agrupamento antes da edição de texto, conforme o contrato compacto. Essa
prioridade distingue um bloco órfão de um bloco com cabeçalho próprio. Quando
não há nível anterior elegível, Backspace mantém a edição normal.

O contrato está em `docs/arquitetura/SECOES-NARRATIVAS-SN-03-TECLADO.md` e o
roteiro em `docs/roteiros/SECOES-NARRATIVAS-SN-03.md`.

## Verificações finais do incremento

| Conjunto | Resultado |
|---|---:|
| Compilação nativa Release, editor e testes | Aprovada |
| Núcleo focal final | 119 verificações aprovadas |
| Percurso gráfico anterior de seções/objetos/divisão/união | 37 aprovadas |
| Novo percurso gráfico de teclado | 17 aprovadas |
| Mesmo percurso no executável extraído, em caminho com espaços | 17 aprovadas |
| Entrada da distribuição, manifesto, edição e integridade | 6 aprovadas |
| Publicação/projeção e privacidade | 15 aprovadas |
| Arquivos da distribuição conferidos pelo manifesto | 8.294 |
| Base integrada congelada | 758 arquivos conferidos, schema 37 |

Os conjuntos têm sobreposição; o mesmo percurso de teclado foi repetido na
distribuição e não representa 34 cenários distintos. O núcleo focal também é
um grupo da suíte nativa completa.

O núcleo verifica a incorporação em três níveis, desfazer, afinidades de fim,
Enter interno e no fim fechado, exclusão de parágrafos vazios, permutação Unicode,
permanência de IDs, cursor, formatação e referências nomeadas, entrada/saída de
contexto, preservação de seção vazia, snapshot e recusa de referência fragmentada.

Os percursos gráficos usam mouse e teclado reais. O observador apenas lê estado,
contexto e limites; não realiza as operações. O percurso instalado também compara
a ordem visual com a ordem do manuscrito e registra as capturas do bloco movido.
Foram conferidos salvar, encerrar, reabrir e os mesmos IDs das seções. Os processos
dos aplicativos encerraram normalmente e sem críticos GTK nos logs finais.

## Suíte nativa completa e a ressalva de tempo

A primeira rodada completa aprovou **87/87**, em 368,42 segundos. Depois dos
últimos ajustes de fronteira e verificação, a rodada final aprovou **86/87**,
em 745,56 segundos. O único grupo com falha foi `inde_github_native_tests`.

Nesse grupo, 9 dos 11 cenários internos passaram; dois excederam o limite de
30 segundos ao executar o gerador local `inde_object_publication_tests` que
prepara seus dados fictícios. O grupo executava ao mesmo tempo que a montagem e
compactação da distribuição. Não foi erro de resposta HTTP demonstrado, nem
foi atribuída a falha ao novo gesto de edição.

Repetido sozinho, sem compactação concorrente, o mesmo grupo aprovou **1/1**
em 87,49 segundos, com os 11 cenários internos. Nenhum código ou timeout foi
alterado para obter essa aprovação. Isso é consistente com contenção de recursos,
mas não estabelece uma causa definitiva. A rodada final inteira não foi limpa
em uma única passagem; o manifesto e o verificador preservam essa distinção.

As verificações obrigatórias desktop/install do empacotador também aprovaram
**2/2**. Não houve execução remota da CI. O workflow existente foi atualizado
para executar e reter o novo percurso de teclado quando for disparado.

## Entrega compilada e efetivamente aberta

Pasta: `build-nativo/distribuicao/INDE-SN03-20261210`.
Entrada de demonstração: `Abrir-INDE-Seções`.
ELF: `bin/inde-especial`.
Entrada normal que prepara os recursos: `bin/inde`.
Arquivo completo:
`build-nativo/distribuicao/INDE-linux-x86_64-secoes-sn03-20261210.tar.gz`.

A entrada de demonstração não compila. Ela cria uma cópia de `DEMONSTRACAO.inde`
e perfil isolado sob `testes/`. O arquivo modelo continua intacto. Para retomar
uma cópia, use a entrada normal com o caminho do seu `Projeto.inde`.

A distribuição foi extraída em outro caminho, com espaços. Foram conferidos
seus 8.294 hashes, a entrada de demonstração, os recursos instalados e o ELF.
A prova de edição salvou e reabriu um arquivo com `PRAGMA integrity_check=ok`.
O novo percurso completo foi então repetido usando `bin/inde` dessa extração:
incorporação progressiva, movimentos, Enter, exclusão de linha vazia, outra
especialidade, salvamento e dois encerramentos. Só depois a pasta foi renomeada
para o caminho final de entrega. O ELF instalado é idêntico ao compilado.

SHA-256 do ELF, 33.547.160 bytes:

```text
6a4a584ab765bed1f672a78540589cd73469961ba2ff4388bc1f3fe0a51f7865
```

SHA-256 do arquivo compactado, 682.790.250 bytes:

```text
2dd60d72652cb8226f38107ebfc8e2e00b952f6699e609c2a4071cb7c7726077
```

É um candidato Linux x86_64. Bibliotecas do sistema não estão embutidas; o ambiente
de montagem está em `BIBLIOTECAS.json`. Não foi qualificado em outro computador.
O campo padrão `global_round: deferred` do empacotador se refere à qualificação
da distribuição; os resultados locais desta rodada são os registrados acima.
A entrega SN-02 anterior foi preservada.

## Tentativas e correções de validação

A primeira compilação incremental precisou ser repetida para incorporar a nova
consulta de contexto do observador, após um símbolo não resolvido no link.
As compilações finais e a conferência do ELF instalado concluíram normalmente.

Os primeiros roteiros tinham duas expectativas erradas: a posição do cursor
após trocar parágrafos de comprimentos diferentes e a busca de “Novo” como
substring, que encontrava “Novolho.” em outro parágrafo. O roteiro passou a
usar a linha completa e a posição relativa correta. A diferença inicial de
cursor não foi confirmada como bug do motor. Foi mantida uma proteção adicional
de foco vinculada ao documento/época/revisão após a reconciliação da folha.

As três tentativas gráficas iniciais foram preservadas junto das provas finais;
não são apresentadas como percursos aprovados. Avisos de portal/PipeWire e
desligamento dos displays privados também permanecem nos logs, separados dos
críticos GTK dos aplicativos e dos resultados dos testes.

## Fronteiras e preservação

O atalho atua sobre blocos textuais de leitura e seus grupos inseparáveis de
folhas. Não é um novo arraste de imagens/tabelas nem um editor de abrangências
cruzadas. Movimentos que fragmentariam uma marcação protegida são recusados.
Passagens estritamente internas podem viajar; contêineres de seção que perdem
o último bloco permanecem como marcadores vazios. Não foi feita uma matriz
exaustiva de marcadores vazios coincidentes, arranjos mistos, folhas alternativas,
históricos de objetos e todos os métodos de entrada IME.

Também não houve nova campanha de sanitizers ou falhas de disco em todos os
pontos de persistência. As provas de histórico, snapshot e reabertura cobrem o
incremento sem substituir essas campanhas.

Nenhum schema novo foi introduzido e nenhum projeto autoral foi aberto, migrado
ou regravado. Não houve commit, push, publicação ou registro do candidato no
desktop pessoal. A `main` não foi alterada por esta rodada; a modificação de modo
preexistente de `Preparar-ponte.sh` no checkout oficial permaneceu intacta.

## Reprodução e manifesto

```sh
cmake --build build-nativo --parallel 2
cmake --build build-nativo --target inde inde_narrative_sections_tests --parallel 2
build-nativo/inde_narrative_sections_tests /tmp/novo-sn03-core
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  python3 tests/project_file/test_native_narrative_keys.py /tmp/novo-sn03-keys
python3 tests/project_file/verify_sections_keyboard_evidence.py
```

Use destinos novos. Para testar a distribuição com o mesmo percurso, defina
`INDE_KEYS_LAUNCHER` com o caminho absoluto de seu `bin/inde`. O verificador
confere as fontes relevantes, os resultados, as imagens e os hashes dos
artefatos. Logs e manifesto ficam em
`docs/validacao/evidencias-secoes-sn03-teclado/`.
