# Editor integrado — faixa, instrumentos e temas

**Resultado:** integração funcional em C++20/GTK4/gtkmm, dentro do editor real.
As dez especialidades operam a mesma folha. O pacote compilado R2 foi extraído,
conferido e usado para editar, salvar, encerrar e reabrir um projeto fictício.
Esta é uma entrega local para teste; não promove uma fase global ou uma release
para `main` e não substitui a avaliação de uso do escritor.

Data: **11 de dezembro de 2026**, horário da Bahia. Checkout `obj01-audit`,
branch `feature/inde-p5-single-file`, base Git
`e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`, com o trabalho anterior já presente
na árvore. Os hashes do estado efetivamente entregue estão no
[manifesto](evidencias-editor-faixa-temas-01/manifesto.json).

## Finalização após a interrupção — 12 de dezembro de 2026

As 57 fontes e as 123 evidências do recibo inicial foram conferidas antes da
retomada e coincidiram com seus hashes. O ELF compilado também permaneceu
idêntico. A pasta extraída não estava presente; foi restaurada do arquivo R2
preservado, com conferência dos 8.294 arquivos do pacote.

O fechamento anterior parou no verificador: ele exigia a frase de CTest com
“0 tests failed”, enquanto o log desta versão imprime “100% tests passed out
of 89”. A leitura foi corrigida para aceitar as duas redações e exigir,
adicionalmente, os **89 registros individuais de aprovação**. Isso corrige
a conferência do recibo, sem alterar o aplicativo nem os resultados históricos.
O recibo, o relatório e o verificador anteriores estão preservados em
`evidencias-editor-faixa-temas-01/historico/`.

O pacote restaurado passou novamente pelos **seis testes de instalação e uso**,
incluindo salvar, encerrar e reabrir a cópia fictícia; o resultado novo está em
`evidencias-editor-faixa-temas-01/retomada-20261212/resultado.json`.

Os ensaios da matriz abaixo são de 11 de dezembro. A finalização de hoje
reconfere as evidências e o pacote; não apresenta esses ensaios como se
tivessem sido todos executados novamente após a interrupção.

## Entrega para experimentar

- [Abrir o INDE compilado com uma cópia fictícia](../../build-nativo/distribuicao/INDE-EDITOR-20261211/Abrir-INDE-Seções).
- [Pacote completo R2](../../build-nativo/distribuicao/INDE-linux-x86_64-editor-20261211-r2.tar.gz).
- [Roteiro de uso](../roteiros/EDITOR-FAIXA-E-TEMAS-01.md).
- [Contrato da integração](../arquitetura/EDITOR-FAIXA-E-TEMAS-01.md).

O lançador de teste cria uma nova cópia do `.inde` e um perfil em `testes/`.
Para projetos próprios, a entrada normal do pacote é `bin/inde`. Não há
compilação no lançamento. As bibliotecas GTK/gtkmm do sistema continuam sendo
necessárias; o pacote inclui seus recursos, não uma instalação do Linux.

SHA-256 do arquivo R2:
`629bab6d3110f022766efa5820281a328bd9b0553d666799f45a1b2bbb001dc2`.

SHA-256 do ELF `bin/inde-especial`:
`52f2412b36bc471d31d7a79bf825ff54b9c0c4b839c9fdf57f0d057a6a7c1fab`.

Os **8.294 arquivos** do manifesto do pacote foram conferidos. O ELF extraído
é idêntico ao compilado e testado. Uma limpeza final de espaço em branco foi
recompilada e produziu exatamente o mesmo hash do executável.

## O que mudou

A escolha da área foi para o cabeçalho. As especialidades recebem uma faixa
com grupos de instrumentos reais e recolhimento. Fonte, tamanho, parágrafo,
estilos, busca e edição reutilizam os controles/callbacks existentes. As ações
de semântica, linguística, estrutura e vínculos mantêm suas implementações.
Imagem PNG, tabela, fórmula/cartão e equação têm inserção transversal.

A navegação e as propriedades podem ser recolhidas. Formulários de objetos
abrem na lateral com a folha visível, mantendo Aplicar/Cancelar acessíveis.
Recolher ferramentas não pode esconder o formulário pendente. O menu do
documento contém o grupo avançado de histórico e recuperação, com rolagem
limitada para caber em janelas menores. Seus comandos são acessíveis sem
expandir um conteúdo que redimensione o próprio popover.

Desfazer/Refazer escolhe o contexto da escrita ou dos objetos. Foi corrigida a
perda do contexto de Refazer depois de desfazer a criação de um objeto. Os
mecanismos anteriores continuam distintos, e os comandos específicos de
objetos permanecem disponíveis no menu. Não foi criado um novo histórico
único global nesta etapa.

A confirmação rápida na busca de comandos agora atualiza os resultados pela
consulta atual antes de executar Enter. Isso evita executar um resultado
anterior ao atraso do filtro da SearchEntry.

A paleta corrige fundos e textos de campos, cabeçalhos, tabelas, seleções,
menus e indicadores. A segunda camada de CSS do editor também usa a paleta;
ela antes mantinha fundos claros com títulos claros no tema escuro. As cores
autorais permanecem nos dados. Uma substituição para legibilidade acontece
somente na projeção quando a tinta não contrasta com o fundo.

O teste extenso revelou ainda uma falha na adoção de texto: novos parágrafos
podiam entrar entre dois objetos de uma linha visual cuja ordem diferia da
ordem autoral. A fundação agora conserva esse par como unidade de inserção.
O teste novo falha antes da correção e passa com substituição, estados de
texto de desfazer/refazer, salvamento e reabertura, preservando a identidade
da linha. A navegação também reutiliza seus botões por identidade.

## Matriz de verificação

| Verificação | Resultado | Evidência |
| --- | --- | --- |
| Compilação Release e regeneração | Passou; 31 fontes geradas permaneceram idênticas na repetição | `compilacao-release.log`, `geracao-deterministica.json` |
| Suíte completa CTest final | **89/89**, 543,98 s | `ctest-release.log` |
| Contraste | **6.561 combinações**; cores legíveis preservadas, inclusive transparência | teste `inde_editor_contrast_tests` |
| ASan/UBSan/LSan | Passou para a rotina de contraste, com detecção de vazamentos ativa | `contraste-asan-ubsan-lsan.log`, `escopo-sanitizers.json` |
| Editor no display `:0` | **61 verificações**, dez especialidades nos dois temas, seis medições de contraste sobre pixels desenhados | `interface/resultado.json` |
| Teclado narrativo | **35 verificações** | `teclado/resultado.json` |
| Hierarquia narrativa | **23 verificações** | `hierarquia/resultado.json` |
| Reservas vazias | **24 verificações**, repetição isolada após falha inicial de foco | `vazios/resultado.json` |
| Posições independentes | **26 verificações** | `posicoes/resultado.json` |
| Integração GTK existente | **4 testes**, incluindo matemática, objetos, preservação e rascunho | `gtk-nativo.log` |
| Entrada real completa | Passou: imagem, tabela, fórmula, equação, menus, movimentos, validação, cancelamento, arquivo e saída | `uso-real.log` |
| Edição com vazios | Passou com **20 e 200 parágrafos**, texto simples e com tabela/equação lado a lado; desfazer/refazer e leitura do salvo | `fluidez.log`, `fluidez/fluency.json` |
| Reordenação e arranjos | Passou com **20 e 200 parágrafos**, arrastos nas quatro direções, tabelas lado a lado, ordens independentes e novas inserções | `reordenacao.log`, `reordenacao/reordering.json` |
| Pacote extraído | **6 verificações**; recursos, demonstração isolada, edição, salvamento, reabertura e dois encerramentos | `pacote/resultado.json` |
| Base congelada | **758 arquivos** conferidos; tar original intacto | `base-congelada.log` |
| CI | Workflow atualizado e YAML validado localmente; execução remota **não realizada** | `.github/workflows/inde-p5.yml` |
| Debug/ASan do editor inteiro | **Não evidenciado nesta entrega** | O ensaio sanitizado é limitado à rotina de contraste |
| Aceitação humana | **Ainda depende do uso pelo escritor** | A aprovação anterior era da casca visual |

Todas as campanhas que escrevem usaram projetos sintéticos e perfis isolados.
As inspeções do banco confirmado incluem `integrity_check` e chaves
estrangeiras. Não foram usados projetos autorais como laboratório.

## Aparência observada

[Texto claro](evidencias-editor-faixa-temas-01/interface/claro-text.png) ·
[Seções no escuro](evidencias-editor-faixa-temas-01/interface/escuro-narrative.png) ·
[Tabela lateral](evidencias-editor-faixa-temas-01/interface/tabela-lateral.png) ·
[Objetos no escuro](evidencias-editor-faixa-temas-01/interface/escuro-objetos.png) ·
[Menu avançado](evidencias-editor-faixa-temas-01/interface/menu-avancado.png).

Na sessão `:0`, a área rolável da folha começou em `y=257` em Texto e `y=111`
no modo Foco. Os testes confirmam que recolher a faixa devolve altura e
recolher a navegação devolve largura. Essas coordenadas são observações da
janela de teste, não uma medida universal de produtividade.

## Limites e ocorrências relevantes

**A fluidez de documentos maiores não está resolvida.** No ensaio de 200
parágrafos sem outras campanhas gráficas simultâneas, exclusões e Backspace
foram observados em aproximadamente **536–759 ms**, incluindo X11, sondagem
e espera pelo estado. Na campanha completa de reordenação, três movimentos
com 200 parágrafos foram observados em **1.390–2.490 ms**; essa campanha
coincidiu em parte com outras verificações e montagem. Todas as 200 vistas
foram conservadas. Os números não são tempo puro de pintura nem estabelecem
um ganho comparativo de velocidade. Eles justificam um trabalho próprio de
perfilamento e redução de latência.

A navegação traz documentos, itens da folha para estrutura/objetos e a árvore
narrativa. Consultas semânticas, linguísticas e vínculos usam seus instrumentos
e inspetores reais. Não foi feita uma auditoria completa de contraste dos
módulos globais de mapas, cronologia ou publicação, nem uma nova validação
integral de exportadores nesta etapa.

Os avisos GTK de keyvals acima de 16 bits e avisos de sessão GVFS/PipeWire
foram mantidos nos logs. Não houve críticos GTK, falha de parser de tema ou
falha de encerramento nas campanhas finais. O primeiro teste de instalação
excedeu seu limite durante concorrência; passou isolado, na suíte final e no
gate de montagem. Sockets D-Bus e LeakSanitizer exigiram executar os ensaios
fora das restrições do sandbox, em ambientes de teste isolados.

Testes antigos que supunham uma única âncora foram adaptados para preservar
a âncora original por identidade/posição e admitir as âncoras narrativas
previstas. Os testes de menus agora aguardam observações novas de abertura,
fechamento e conclusão da operação. A divergência das ordens é preparada
explicitamente por movimento visual; o destino de leitura é escolhido
explicitamente, respeitando o preenchimento pelo contexto narrativo.

O primeiro candidato foi retirado antes da entrega ao revelar a perda do
arranjo. O pacote indicado neste relatório é o **R2**. A extração descartada
só foi removida depois de todos os seus hashes coincidirem com o manifesto,
sem arquivos de teste do usuário; os pacotes históricos foram preservados.

Não houve alteração de schema ou conversão de projetos reais. A base interna
SN-08 para reordenar seções/subseções mantém seus hashes e continua sem
atalhos, arrasto ou comandos de reordenação de seções na interface. Não houve
commit, push, publicação remota, registro do desktop pessoal ou alteração em
`main` nesta entrega.

## Reproduzir a conferência

Na raiz de `obj01-audit`:

```bash
python3 tests/project_file/verify_editor_chrome_evidence.py --pacote
```

O comando confere fontes e executável, arquivo R2, evidências, contagens e
hashes dos recursos instalados. O recibo é de um estado congelado: mudanças
posteriores nas fontes ou artefatos devem produzir divergência, sem reescrever
este histórico como se fosse uma validação da versão seguinte.
