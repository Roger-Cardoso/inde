# P5-D8 — consolidação gráfica do ciclo do arquivo único

Data: 10/12/2026. Continuidade autorizada por “prossiga”, na branch
`feature/inde-p5-single-file`. A base Git continua `e357e11`, com os cortes locais
desktop/D4–D7 e outras frentes preexistentes preservados. Este corte fecha
lacunas de prova do ciclo nativo antes de iniciar outra representação dos dados.

## Percursos

A bateria de cinquenta casos usa teclado e mouse no aplicativo GTK real, em
telas X11 e sessões D-Bus privadas, com projetos fictícios novos. Reúne sessão,
confirmação, abertura/criação/cópias/histórico e preparação nativa. As etapas
de metadados, carregamento nativo e recibo textual acrescentadas em D5–D7 são
observadas nessa integração. O teste de widgets de D4 cobre separadamente
propriedade do rascunho, empréstimo exclusivo e recepção dos recibos de Comic.

Um novo percurso de entrada real verifica Comic no `.inde`: cancelamento antes
da gravação privada; cancelamento depois dela e antes da publicação externa;
nova tentativa sem regravar a revisão do Comic; interrupção nessa fronteira;
retomada da área privada; publicação; encerramento e reabertura. A comparação
do livro incorporado inclui todo seu conteúdo serializado, identidades,
recursos, geometria e revisão, além da fala apresentada pelo editor.

## Sincronização das provas

Os testes não consideram uma operação concluída somente porque a próxima
observação ainda mostra a janela ociosa. Antes das confirmações afetadas,
esperam uma etapa efetivamente alcançada pelo trabalhador, liberam o gate e
aguardam o término. O caso de desfazer até o estado salvo envia tecla e
desfazer sem uma espera intermediária que permita ao autosave invalidar a
precondição que se deseja verificar. O gate de recuperação e a conferência
do journal continuam obrigatórios.

Esses gates pertencem ao host explícito de teste. A aplicação normal não lê
seus arquivos nem recebe atrasos artificiais. Nenhuma compilação deve substituir
o executável enquanto a bateria gráfica estiver abrindo novos processos.

O campo de fala ganha nome estável e rótulo de acessibilidade. O observador
de teste lê seu buffer, sem alterá-lo, para conferir a apresentação depois da
reabertura. As alterações da fala continuam vindo exclusivamente de teclado
e mouse; o teste não emite sinais de widgets nem define seu conteúdo por API.

O ambiente emite o aviso não fatal GTK `Can't handle >16bit keyvals`, também
presente nos drivers anteriores. O novo teste registra suas linhas em
`avisos.json` e recusa avisos GTK diferentes, além de erros críticos. A tentativa
de isolar uma tabela Compose não eliminou o aviso; ela não é apresentada como
correção e a configuração do sistema não foi alterada. Essa prova não certifica
IMEs, tabelas Compose ou teclados do autor, nem declara ausência de avisos.

## Alcance

Não há nova representação semântica, migração de schema, política de descarte
ou alteração do formato `.inde`. Não são apagadas áreas preservadas nem estados.
As obras reais, fontes congeladas e a cópia main permanecem fora dos ensaios.
As alterações locais preexistentes não são reunidas automaticamente num commit
ou publicação por este corte.

Adoção/reconstrução/renderização, escala e fluidez global, reabertura excepcional
de sessão incerta, gestão das áreas preservadas, dependências externas,
granularidade semântica e E3–E7 continuam abertos. Os percursos artificiais não
certificam perda elétrica, hardware, todos os sistemas de arquivos ou aceitação
humana. A configuração de CI recebe o percurso de Comic; uma execução local
não equivale a uma execução remota da configuração modificada.

[Validação](../validacao/VALIDACAO-P5-D8.md) e
[roteiro](../roteiros/ARQUIVO-UNICO-P5-D8.md).
