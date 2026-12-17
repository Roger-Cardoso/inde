# EDITOR-02 — seções narrativas e reordenação na folha compartilhada

12 de dezembro de 2026, horário da Bahia. Integração no INDE real em
C++20/GTK4/gtkmm, na branch `feature/inde-p5-single-file` do checkout
`obj01-audit`, base Git `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`.
A árvore já continha as entregas anteriores; o commit base sozinho não representa
o estado entregue. Os hashes atuais constam do manifesto deste corte.

## Comportamento entregue

As dez especialidades mostram simultaneamente os cabeçalhos, contexto,
pertencimento e alças de reordenação. A alça fica ao lado do corpo do bloco,
abaixo do cabeçalho, para não sugerir que move uma seção inteira. Seu destaque
é discreto, reforçado por foco/hover sem alterar a geometria.

Leitura limpa oculta as marcas sem modificar documento, identidades ou histórico.
A escolha acompanha as trocas de especialidade/documento dentro da sessão; abrir
uma nova execução mostra as duas vistas por padrão. Foco permanece uma opção
separada para recolher a casca. Criar seção revela a estrutura e mantém a aba atual.

Ctrl+Tab, edição dos campos, herança, Enter, criação/saída de seções e Backspace
contextual passam a acompanhar a folha, independentemente da especialidade.
As abas continuam com suas ferramentas específicas: árvore e navegação narrativa,
posição/ordem/apresentação na Estrutura, e os demais instrumentos existentes.
Não há novo painel de contexto narrativo nem botões de cadastro/remoção no cabeçalho.

Arrasto e Ctrl+setas nas alças conservam o motor estrutural existente: podem
recusar movimentos que fragmentariam anotações protegidas. Alt+setas no texto
continua sendo a operação narrativa para entrar e sair dos contextos por níveis.
Não há novos atalhos ou comandos públicos para mover seções/subseções inteiras.
A base interna SN-08 continua inalterada e sem exposição; seções não ficam lado a lado.

## Correções reveladas pelo uso combinado

O ensaio sem espera entre Enter e digitação reproduziu caracteres entrando no
parágrafo anterior. A transferência de foco aguardava um idle posterior às
entradas GDK já enfileiradas. A reconciliação/foco agora termina em prioridade
alta, fora da pilha do callback antigo, com guarda de documento, época, revisão
e composição IME. A regressão usa teclado real sem espera entre Enter e o texto.
O registro anterior está em `foco-antes.json`; a verificação aprovada integra as
95 verificações de vistas compartilhadas.

O arranjo lateral de parágrafos mostrou que Desfazer da barra podia operar sobre
a escrita anterior, porque a seleção era um parágrafo. A alça agora identifica
corretamente o histórico da composição; a conclusão da operação conserva esse
contexto depois da reconstrução, inclusive quando a seleção anterior era vazia.
Os estados anteriores estão em `historico-antes.json`. A regressão cria, desfaz,
refaz e desfaz novamente a linha, conservando a prosa.
Os dois históricos existentes continuam existindo; não se declara um histórico
global novo ou unificado.

Documentos sem passagens destacadas também deixaram de criar/remover uma tag no
buffer inteiro em cada alteração. O índice permanece atualizado e em cache por
revisão; notificações de cursor reutilizam esse índice. Isso evita uma invalidação
supérflua das projeções de formatação, sem declarar resolvida a latência geral.

## Evidência técnica

| Verificação | Resultado |
| --- | --- |
| Compilação nativa Release | Aprovada, incluindo os ajustes finais de foco e histórico |
| CTest completo | 88/89 na execução concorrente; somente GitHub local excedeu 180 s |
| Repetição isolada pelo CTest | GitHub aprovado em 94,91 s; os 89 testes têm aprovação registrada |
| Teste local de GitHub diretamente | 11 testes aprovados em 100,096 s, em emulador local |
| Vistas compartilhadas por teclado/mouse | 95 verificações aprovadas, dez especialidades e dois temas |
| Regressões de teclado/hierarquia/reservas/posições | 35 + 23 + 24 + 26 = 108 aprovadas |
| Escrita, campos, herança, divisão/união e persistência | 37 verificações aprovadas |
| Faixa, temas, contraste desenhado, formulários e persistência | 61 verificações aprovadas |
| Integração nativa de objetos/equações e proteções de formulário | 4 testes aprovados |
| Fluidez e salvamento com 20/200 parágrafos | 18 amostras; encerramento normal e texto salvo exato |
| Geração do overlay | 30 arquivos idênticos depois de nova configuração |
| Preservação do núcleo narrativo | 5 fontes conferidas contra SN-08, sem alterações |
| Pacote instalado e manifesto | 6 verificações aprovadas e 8.294 arquivos conferidos |
| CI remota | Não executada; workflow inclui a nova regressão gráfica |
| Debug completo / sanitizadores de todo o editor | Não executados nesta entrega |
| Aceite humano do conforto na escrita | Pendente do teste do escritor |

A primeira tentativa da suíte no sandbox não pôde abrir os sockets locais de
D-Bus e dos emuladores; foi interrompida e repetida com o acesso necessário.
As verificações gráficas usam Xvfb/D-Bus/perfis e projetos fictícios isolados.
Nenhum resultado de startup é apresentado como prova de usabilidade humana.

As verificações de núcleo e várias regressões foram concluídas antes dos ajustes
finais restritos ao despacho do histórico. A matriz de 95 verificações foi
repetida no executável com esses ajustes. As evidências individuais identificam
a sequência, sem apresentar todas as campanhas como uma única execução indivisa.

## Desempenho e limites

As projeções de parágrafo foram reaproveitadas nas trocas das dez especialidades
e de Leitura limpa, nos dois temas. Os testes verificam suas instâncias, conteúdo
e IDs, além de operações reais. Isso não mede sozinho o custo de editar documentos grandes.

Nas campanhas com outros trabalhos concorrentes, apagar parágrafos vazios em
200 parágrafos ficou aproximadamente entre 0,98 e 2,04 s. Colar os 200 parágrafos
ficou entre 5,4 e 7,2 s. Os números incluem X11, observador, polling e espera de
estado; não são tempo puro de pintura nem comparação controlada antes/depois.
Em nova campanha sem outra compilação/campanha gráfica concorrente, no executável
entregue, as remoções ficaram entre 652.782 e 955.280 ms; as colagens
ficaram entre 4103.575 e 4642.283 ms. Foram 18 amostras, com
encerramento normal e texto salvo exato (`fluidez-isolada/fluency.json`). Não
se trata de comparação controlada entre versões.

O atraso continua sendo uma pendência real. Amostras, condições e resultados
brutos ficam em `fluidez-final/` e nos logs; não se promete fluidez plena.

## Entrega

- Executável de teste isolado: `build-nativo/distribuicao/INDE-EDITOR-VISTAS-20261212/Abrir-INDE-Seções`.
- Arquivo: `build-nativo/distribuicao/INDE-linux-x86_64-editor-vistas-20261212.tar.gz`.
- [Roteiro](../roteiros/EDITOR-VISTAS-COMPARTILHADAS-02.md).
- [Contrato](../arquitetura/EDITOR-VISTAS-COMPARTILHADAS-02.md).
- [Manifesto de fontes/evidências](evidencias-editor-vistas-compartilhadas-02/manifesto.json).

O lançador abre o aplicativo nativo já compilado com cópia fictícia e perfil
separado; `bin/inde` é a entrada normal. O pacote depende das bibliotecas GTK/gtkmm
do sistema. Não inclui uma instalação do Linux nem exige compilação ao abrir.
O nome histórico do lançador não limita a escolha de especialidades.

O empacotador produziu o recibo e o arquivo completo; a sessão de comando
terminou com código 143 depois disso. Esse código não foi tratado como aprovação.
A extração independente conferiu o SHA-256 do tar, seus 8.294 arquivos e o ELF
idêntico ao compilado; o ensaio do pacote extraído confere o uso real. Os dois
testes de desktop/instalação do gate de montagem passaram.

SHA-256 do tar: `1deb2a7177741c63518081184023aa34eaf5d7c7df4ea887b4d01afb21c42ab8`.

SHA-256 do ELF: `693993dbe2933c497028c24e7abe447a019144a339458875306894a696a5b910`.

A conferência dos hashes e o ensaio do pacote extraído estão registrados no
manifesto e em `pacote/resultado.json`. A versão anterior EDITOR-01 R2 foi preservada.

## Preservação e reprodução

Não houve alteração de schema, conversão/migração de projetos autorais, commit,
push, publicação ou modificação da main. A cópia oficial continua no HEAD
`d41a5c9b9809ca7d40beb6ff10f22f1a5b451e0b`; sua alteração anterior no modo de
`Preparar-ponte.sh` permanece a mesma. Nenhum projeto autoral foi aberto nos testes.

Comandos principais:

```sh
cmake -S cpp -B build-nativo -DCMAKE_BUILD_TYPE=Release
cmake --build build-nativo --target inde -j2
ctest --test-dir build-nativo --output-on-failure -j2
ctest --test-dir build-nativo -R '^inde_github_native_tests$' --output-on-failure
xvfb-run -a -s '-screen 0 1800x1600x24 -nolisten tcp' dbus-run-session -- \
  python3 tests/project_file/test_native_shared_structure.py /tmp/inde-shared-novo
python3 tests/project_file/verify_shared_editor_evidence.py --pacote
```

A pasta de saída de cada ensaio deve ser nova. Os logs e resultados estão em
`docs/validacao/evidencias-editor-vistas-compartilhadas-02/`. O delta das nove
fontes preexistentes monitoradas está em `alteracoes-deste-lote.patch`; os arquivos
novos e demais fontes relevantes têm seus hashes próprios no manifesto.
