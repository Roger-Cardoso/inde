# P5-D9 — arquivo único como único salvamento do editor

Data: 10/12/2026. O usuário autorizou um lote combinado das próximas pendências
do `.inde` e a retirada do antigo salvamento por diretório. Implementação na
branch `feature/inde-p5-single-file`, preservando as frentes locais anteriores.

## Contrato do projeto

Novo/Ctrl+N cria um arquivo único. Abrir/Ctrl+O seleciona um arquivo. Salvar/Ctrl+S
confirma o projeto nesse arquivo. Salvar cópia/Ctrl+Shift+S usa as cópias
transportáveis do ciclo P5, com histórico ou somente o estado atual. Os atalhos
Ctrl+Alt+N/O/S anteriores continuam como aliases do mesmo ciclo. Não existe
alternativa normal de criar, abrir para edição ou salvar um projeto em pasta.

Os seletores de criar, abrir, copiar e importar são modais. Com um projeto
ativo, começam na pasta do arquivo externo, sem apresentar sua materialização
privada como destino padrão. Uma importação inicial sugere a pasta que contém
a origem. O observador gráfico confere o caminho escolhido pelo seletor; os
testes não concluem a seleção por API ou por emissão de sinais GTK.

O lançador sem argumentos abre a tela inicial. Não cria ou abre automaticamente
a antiga pasta de demonstração. A demonstração de arquivo único também abre o
arquivo real no editor e usa a confirmação nativa, sem capturar uma pasta após
o encerramento para simular o salvamento.

O backend nativo continua usando diretórios privados de materialização,
recuperação e preparação. `ProjectService` e os hosts explícitos de diagnóstico
mantêm suas APIs de domínio para essas áreas. Isso não é uma segunda opção de
salvamento autoral. Os aliases públicos `--comic` e `--importacao` entram na
janela unificada; não iniciam a antiga janela que editava uma pasta diretamente.

## Importação preservada

Uma pasta antiga entra por Importar projeto antigo em pasta/Ctrl+Alt+I. Receber
uma pasta pelo argumento inicial ou por Recentes também pede um arquivo novo;
não a vincula ao serviço de escrita. Cancelar não abre a pasta para edição.
Recentes identifica explicitamente essas entradas antigas como importações.

A origem é lida pelo transporte, com as reservas de leitura e verificações
existentes de identidade, schema, links, journals, hashes e coerência. A
importação atual aceita a base nativa schema 37 e manifesto formato 2. Formatos
anteriores/desconhecidos, WAL ou auxiliares interrompidos incompatíveis são
recusados com a origem preservada. Não há normalização ou migração in-place.

O destino deve ser um arquivo novo fora da origem. O armazenamento temporário
também deve ficar fora dela. Antes de publicar o destino, o transporte produz
uma materialização privada e o proprietário nativo carrega/valida o domínio
nessa cópia. Uma árvore editorial inválida impede a publicação. O callback não
pode alterar a identidade, revisão ou hash preparados; isso é verificado antes
de publicar. Os arquivos comuns da origem são novamente conferidos depois
da validação, mantendo as reservas SQLite de leitura até a publicação.

Não se publica por sobrescrita. O cancelamento permanece permitido nas etapas
de preparação e é selado antes da renomeação atômica do destino. Uma falha ou
cancelamento anterior conserva o arquivo anterior e a origem, podendo deixar
preparações privadas para análise. Falha posterior à publicação conserva o
destino e informa que ele deve ser conferido; a sessão anterior só é substituída
depois do carregamento bem-sucedido. Recentes é auxiliar e pode ter recebido a
localização pretendida durante a validação da cópia.

O arquivo importado mantém a identidade do projeto de origem. Importação e
cópia transportável não significam criar outra identidade autoral independente.

## Áreas de recuperação

Áreas de recuperação/Ctrl+Alt+R confirma primeiro o projeto atual e consulta,
num trabalhador, as áreas desse arquivo. Mostra área atual, anteriores com
registro validado, áreas sem registro validado e registros cuja área está
ausente. Apresenta caminho, quantidade de arquivos, bytes e diagnóstico.

A consulta não modifica, repara ou apaga registros/conteúdo. Não segue links,
marca componentes não regulares, limita a quantidade inspecionada e verifica
overflow na soma dos tamanhos. Cancelar interrompe nas fronteiras de inspeção.
O inventário não afirma integridade semântica ou permissão de descarte.

Uma área anterior regular pode ser importada para outro arquivo novo pelo
mesmo protocolo de leitura/validação. A área atual não é oferecida como fonte
de recuperação; suas cópias usam Salvar cópia. Uma área com links, ausente ou
com dados que o transporte recuse permanece preservada e exige análise. Não
há exclusão, coleta automática nem truncamento de histórico neste corte.

## Limites

Continuam INDE-P5-1, perfis integral/blocos, schema nativo 37, cotas, hashes e
semântica de restauração. Nenhuma obra real ou fonte congelada é convertida
pelos testes. A importação em cópia não atesta todas as invariantes de cada
extensão, todos os métodos de entrada ou perda elétrica.

Captura/cópia GTK, reconstrução/renderização, reabertura excepcional incerta,
escala e latência, granularidade semântica, dependências externas, política de
retenção/coleta e E3–E7 permanecem separados. Este lote retira o salvamento por
pasta dos fluxos normais; não declara a Fase 5 ou a maturidade global concluída.

[Roteiro](../roteiros/ARQUIVO-UNICO-P5-D9.md) e
[validação verificável](../validacao/VALIDACAO-P5-D9.md).
