# INDE portátil: executável único, navegador e backup opcional

Registro da discussão em 17/12/2026. **Documentação de direção e plano futuro; não implementado por este registro.** A tarefa em execução continua sendo concluir os reparos, testes e compatibilidade da distribuição Linux atual, conforme a [validação própria](../validacao/SEGURANCA-E-COMPATIBILIDADE-LINUX-2026-12-17.md).

## Resultado pretendido pelo usuário

Distribuir o INDE como **um mesmo arquivo executável**, transportável entre Linux e Windows, inclusive por pendrive. O usuário não deve precisar baixar uma versão para cada sistema nem escolher entre dois executáveis dentro de um pacote. A inspiração é o llamafile. A possibilidade geral já foi discutida; a prova inicial deve responder às dificuldades concretas do INDE.

A interface completa deverá funcionar em um navegador conectado ao servidor local do próprio programa. Não há necessidade de manter uma interface gráfica nativa como requisito do produto futuro. O trabalho autoral deve continuar offline; Google Drive será uma opção de backup, nunca uma condição para abrir, escrever, salvar ou recuperar projetos.

“Arquivo único” descreve a distribuição do programa. Projetos, recuperação, preferências, dicionários e credenciais são dados mutáveis separados. Extração controlada de recursos ou de um carregador para uma pasta privada durante a execução é uma possibilidade a avaliar, sem alterar bibliotecas do sistema. Os limites reais de sistemas e arquiteturas devem acompanhar cada artefato; não se promete qualquer computador ou navegador.

## Preservação do trabalho existente

A transição deverá manter IDs, significado dos dados, formato canônico, histórico, verificações de integridade, salvamento e recuperação. Uma interface web não autoriza substituir o projeto por uma exportação simplificada. Dados de projetos diferentes permanecem isolados, inclusive sugestões, entidades, dicionários e posições de retomada.

Conservar o fluxo já definido: páginas focadas, instrumentos e navegação interna visíveis em suas páginas, menu global por F2 e clique da roda, ordem das áreas e retorno ao ponto de saída. A retomada deverá considerar texto, seleção, foco, rolagem e o estado próprio de cada ambiente, com persistência apropriada. No navegador, o comportamento do clique da roda precisa ser tratado sem colar texto ou acionar a rolagem automática sobre o editor.

Ordem de navegação a preservar:

1. **Obras** — obras e universos/conjuntos; entrada inicial de projeto e orientação sobre o atalho na primeira criação.
2. **Planejar** — Plano narrativo; Personagens e mundo; Relações; Tempo; Mapas; Dinâmica de atributos.
3. **Criar** — Biblioteca; Escrita; Comic.
4. **Revisar** — textos, comentários, pendências e alterações.
5. **Manuscrito** — organização editorial.
6. **Publicar** — Site; Edição e fontes; Catálogo do site; Comentários; Serviços; GitHub.
7. **Projeto** — abrir, salvar, recuperar e administrar o arquivo do projeto.
8. **INDE** — dicionários, aparência, teclado, configurações, preferências, ajuda e informações.

## O que pode ser reaproveitado

Este levantamento descreve o checkout `obj01-audit`, branch de reparos Linux, em 17/12/2026. Os pilotos citados não são uma interface completa do INDE.

| Base existente | Reaproveitamento e limite |
| --- | --- |
| Núcleo C++ e SQLite, modelo de projeto e objetos OBJ-01 | Conservar entidades, IDs, comandos, planos de alteração, sessões e invariantes. Separar dependências de interface e operações específicas de Linux. |
| Arquivo `.inde`, checkpoints e recuperação | Preservar transações, validação e revisões. Verificar travas, renomeação, gravação interrompida e caminhos em cada sistema. |
| `tools/obj01-pilot/serve.py`, `app.js` e `native.js` | Já demonstram HTTP/JSON e uma sessão C++ persistente, com objetos, tabelas e fórmulas. Usam armazenamento experimental isolado; não são o backend canônico completo do projeto. |
| `cpp/object_native_ui.cpp` | A interface GTK já utiliza a sessão de objetos ligada ao documento vivo. Reaproveitar operações e contratos; reconstruir apresentação e entrada no navegador. |
| `publicacao.py`, `cpp/snapshot.cpp` e publicador | Reaproveitar recursos de site, prévia, transporte e validação. O modelo `projeto.json` da publicação e snapshots públicos não substituem a edição do projeto autoral. |
| Visualizador cartográfico HTML/JS | Reutilizar visualização e recursos locais, mantendo o backend como autoridade dos vínculos e mudanças. |
| Previsões offline e vocabulário do projeto | Manter modelo, dicionário personalizado, nomes/apelidos de entidades e termos temporais, sem misturar projetos. Adaptar o popup ao editor web. |
| Testes de dados, integridade, recuperação e fixtures | Reaproveitar e acrescentar provas entre sistemas e pelo navegador; a evidência GTK serve como referência do comportamento existente. |

## O que precisa mudar

O servidor local deve ser uma entrada para o núcleo real: projetos, sessões, revisões e operações explícitas. O navegador solicita alterações, recebe resultados e atualiza a apresentação. Não deve editar um snapshot público e depois tentar reconstruir o projeto.

Será necessário separar o núcleo das dependências GTK/GLib e avaliar SQLite, ICU, UUID, Pango/Cairo, GIO e libsoup na cadeia escolhida. Cosmopolitan é uma candidata para o executável compartilhado, não uma escolha concluída. Em particular, os calendários e suas regras ICU precisam de prova concreta; não se deve enfraquecer guardas de revisão para obter uma compilação.

Operações específicas de sistema, como `/proc/self/exe`, abertura do navegador, travas de arquivos, renomeação atômica e integração ao desktop, precisam de uma camada própria. O verificador de ABI ELF da entrega Linux atual não homologa um executável compartilhado com Windows.

A interface web exigirá adaptação de seleção, composição de texto/IME, atalhos, foco, arrasto e área de transferência. Índices de caracteres C++ e posições UTF-16 do JavaScript precisam de conversão explícita para que vínculos, marcações e recuperação não se desloquem. Tabelas, fórmulas, comandos in-line e semântica devem continuar operações do documento.

Perfis e estado de sessão hoje ligados a HOME/XDG e a caminhos absolutos precisam de uma política portátil. Deve-se distinguir projeto transportado, cópia independente e sessão de um dispositivo, para não misturar retomadas nem dados de projetos com nomes iguais. Caminhos de recursos passam a ser relativos ou resolvidos por um provedor de recursos embutidos. Cartografia, fontes e demais assets exigem avaliação de tamanho, licenças e leitura sem rede.

O servidor deve escutar apenas em loopback por padrão, validar Host/Origin, exigir autorização da sessão e limitar operações e caminhos acessíveis. Portas ocupadas, múltiplas abas, fechamento do navegador e encerramento do processo precisam de comportamento definido. O navegador não deve servir como armazenamento único dos dados autorais.

## Plano proposto por etapas

As etapas são uma proposta registrada, com demonstração utilizável e evidência em cada corte. A ordem evita reescrever todo o produto antes de provar a distribuição. Este documento **não autoriza iniciar a etapa 1**.

### 1. Provar o mesmo artefato no Windows e Linux

Construir uma vez, conservar o SHA-256 e executar os mesmos bytes em ambos os sistemas. Incluir página local embutida e uma operação representativa do núcleo: abrir fixture `.inde`, ler Unicode, alterar, salvar e reabrir. Exercitar cedo as dependências difíceis, sobretudo SQLite e regras temporais/ICU. Uma página “Olá, mundo” isolada não atende ao critério.

Aceite técnico: sem checkout ou ferramentas de desenvolvimento no destino; mesmos bytes antes/depois; gravação recuperável; nenhuma alteração privilegiada no sistema. O resultado deve orientar a escolha da cadeia de compilação antes de migrar páginas.

### 2. Extrair o backend completo do projeto

Formalizar API local com sessão, projeto, revisão, erros e confirmação de mudanças. Reaproveitar operações canônicas e verificar concorrência, cancelamento, salvamento e recuperação. O aplicativo atual permanece disponível como referência e caminho de uso durante a transição.

### 3. Tornar dados e perfis transportáveis

Definir pastas do programa, projetos, cache, recuperação, preferências e dicionários. Testar ida Linux → Windows → Linux, mudança de unidade/letra, caminhos com acentos/espaços, modo somente leitura e cópias independentes. Não transportar credenciais por acidente nem gravar dados no próprio executável.

### 4. Entregar a Escrita completa no navegador

Migrar texto e objetos, tabelas, fórmulas, previsões, dicionário, vínculos/tooltips, comandos in-line e instrumentos locais. Demonstrar digitação/IME, seleção Unicode, desfazer/refazer, salvar/reabrir e retorno ao mesmo trecho após consultar uma personagem. Validar F2, clique da roda e retomada em outros ambientes.

### 5. Completar os demais ambientes

Migrar todas as áreas da ordem definida acima, incluindo o trabalho de planejamento, biblioteca, Comic, revisão, manuscrito e publicação. Ter páginas visualmente semelhantes não comprova equivalência funcional. Recursos locais, mapas, fontes e modelos devem funcionar sem CDN ou conexão obrigatória.

### 6. Homologar o produto portátil completo

Testar sistemas e navegadores declarados, instalações limpas, transferência, múltiplas abas, falha de gravação, recuperação após encerramento abrupto e atualização com reversão. Registrar limites de hardware e validação humana. Só promover a distribuição após equivalência funcional e recuperação demonstradas.

### 7. Acrescentar backup opcional no Google Drive

Depois do salvamento local confiável, criar cópias consistentes e versionadas, com hash e restauração verificada, usando mecanismo apropriado de snapshot/backup SQLite. Enfileirar offline e retomar transferências interrompidas. O aplicativo deve explicar o último backup concluído e falhas sem impedir o trabalho local.

Usar autorização OAuth para aplicativo instalado, com os menores escopos compatíveis. Definir retenção, exclusão, criptografia e tratamento de credenciais antes da entrega. Credenciais não fazem parte do backup autoral por padrão. Sincronização bidirecional e fusão de edições divergentes são outro escopo; não substituir silenciosamente uma versão local por uma remota.

## Como testar sem instalar Windows neste computador

GitHub Actions pode executar testes em máquinas virtuais Linux e Windows remotas. O workflow futuro deverá construir uma vez, transferir o artefato entre jobs, comparar seu SHA-256 e exercitar o mesmo executável. Uma fixture deve fazer a viagem Linux → Windows → Linux com verificações de integridade e conteúdo em cada ponto. Compilar uma versão diferente em cada job não prova o requisito do arquivo único.

| Camada | Prova proposta | Limite |
| --- | --- | --- |
| Executável e dados | Runners Windows e Linux, mesmo SHA, abrir/editar/salvar/reabrir | A matriz Linux nativa atual não comprova Windows ou executável universal. |
| Interface web | Navegadores reais automatizados, teclado, foco, Unicode e recuperação | WebKit de teste não equivale a Safari; declarar versões e sistemas exercitados. |
| Windows de uso pessoal | Teste remoto/manual em Windows 10/11, quando disponível | Runners Windows Server não são prova de toda configuração Windows 10/11. |
| Pendrive e hardware | Transporte real e ensaio controlado em equipamento de teste | CI não reproduz todos os controladores USB, antivírus, quedas de energia, GPUs ou IMEs. |
| Backup opcional | Conta de teste, falhas de rede e restauração independente | Só usar conta real e acesso remoto quando autorizados para essa etapa. |

A expansão a macOS ou outras arquiteturas exige sua própria prova. Custos, armazenamento e retenção de artefatos do CI devem ser acompanhados; não assumir disponibilidade ilimitada.

## Maturidade e momento da transição

A avaliação discutida foi favorável a uma prova pequena e a uma separação progressiva entre núcleo e interface. Esperar todas as funcionalidades ficarem prontas pode aumentar o retrabalho, mas uma reescrita completa agora concorreria com a estabilização do INDE. Não duplicar regras de negócio em duas interfaces. Concluir os reparos atuais e delimitar uma prova mensurável preserva o investimento existente. Essa avaliação não constitui mudança automática de prioridade ou autorização de implementação.

## Referências primárias da análise

- [llamafile](https://github.com/mozilla-ai/llamafile), [limites de suporte](https://docs.mozilla.ai/llamafile/reference/support) e [Cosmopolitan](https://github.com/jart/cosmopolitan).
- [Runners hospedados no GitHub Actions](https://docs.github.com/en/actions/reference/runners/github-hosted-runners) e [transferência de artefatos entre jobs](https://docs.github.com/en/actions/tutorials/store-and-share-data).
- [Navegadores do Playwright](https://playwright.dev/docs/browsers).
- [Backup SQLite](https://www.sqlite.org/backup.html).
- [OAuth para aplicativos instalados](https://developers.google.com/identity/protocols/oauth2/native-app), [escopos do Drive](https://developers.google.com/workspace/drive/api/guides/api-specific-auth) e [uploads retomáveis](https://developers.google.com/workspace/drive/api/guides/manage-uploads).
- [Proteção contra CSRF](https://cheatsheetseries.owasp.org/cheatsheets/Cross-Site_Request_Forgery_Prevention_Cheat_Sheet.html).
