# Publicação de Documentos compostos por objetos

Corte de 4 de dezembro de 2026. A preparação de Edições e do catálogo do Site passa a capturar a composição ativa e confirmada do Documento. O bloqueio genérico de qualquer conteúdo não textual foi substituído por uma projeção pública específica; bases inválidas, fontes incompatíveis e mudanças ainda não confirmadas continuam sendo recusadas.

## Captura e autoridade

`snapshot_model` recebe o caminho do Projeto e consulta a composição associada ao Documento. A mesma captura atende à sessão de publicação e à captura de cópias do adaptador. A folha simples criada pelo editor mantém a compatibilidade textual anterior. Uma folha com objetos usa `Session::publication_snapshot`, que abre seu SQLite em modo somente leitura e uma transação de leitura, confere hashes, recursos, identidade do Projeto e correspondência do Documento.

A projeção pública da composição salva deve corresponder à da área de trabalho. Alterações de conteúdo ou apresentação ainda não confirmadas pedem para salvar a composição antes de preparar. Conferir a fonte não salva o Documento, executa comandos ou altera o banco de objetos. O retrato incorpora os objetos, e seu hash de fonte participa da preparação e de `is_current`. Mudanças de objetos invalidam a preparação; voltar exatamente à projeção anterior permite reconhecê-la novamente.

O retrato conserva os campos textuais e semânticos anteriores e acrescenta `objects`, protocolo `inde.web.objects`, versão 1. A revisão do Documento capturado inclui a projeção dos objetos. As versões de Edição e catálogo, as identidades públicas de Documento/capítulo, a numeração de URLs, as marcações de fala/pensamento e a perspectiva continuam sob seus contratos anteriores.

## Projeção pública

| Conteúdo ativo | Representação de leitura |
| --- | --- |
| Texto | Parágrafos selecionáveis, formatação suportada e marcações semânticas existentes, com intervalos Unicode da fonte. |
| Figura PNG | Imagem incorporada em `data:image/png`, com legenda, alternativa textual ou indicação decorativa. Não depende de caminho privado ou servidor de recursos. |
| Tabela | HTML `table`, cabeçalho com `th`, células selecionáveis, título e aparência validada. Linhas e colunas retiradas não são enviadas. |
| Equação | PNG produzido pelo renderizador nativo MicroTeX/Cairo, com fonte matemática no texto alternativo e legenda. Não exige TeX externo, JavaScript matemático ou CDN. |
| Fórmula | Resultado corrente congelado como texto, incluindo frases com texto e resultados e fórmulas vinculadas a células. Comandos têm identificação estática; o leitor não os executa. |
| Arranjo | Ordem de leitura no DOM e posições visuais por CSS Grid. Pares mantêm proporção e intervalo. Largura e alinhamentos são traduzidos a partir do modelo validado. |

Em telas de até 700 px, a composição flui em coluna pela ordem de leitura. Em telas maiores, a grade conserva a ordem visual independente, inclusive quando os elementos de um par não são adjacentes na ordem de leitura. A folha não se converte em uma imagem única; texto, tabela e resultados continuam selecionáveis.

As mesmas projeções chegam ao Site, à edição linear offline e ao leitor autocontido. O estilo da composição é incluído nos documentos de leitura. As imagens são incorporadas também nas versões offline.

## Fronteira privada

O exportador de objetos inclui somente ocorrências ativas. Figuras, equações, fórmulas e trechos retirados, e eixos retirados de tabelas, não saem como HTML escondido. Histórico, rascunhos, seleção, contexto de ferramentas, programas de fórmula, bindings e variáveis de trabalho não são enviados ao leitor. A avaliação de fórmulas é pura; o caminho de execução de comandos não é chamado.

O retrato de preparação é um artefato local, dentro do Projeto, e conserva a fonte textual para proveniência e intervalos. Ele não é copiado para o pacote público. A saída pública é construída por lista de arquivos do gerador, sem bancos, retratos de preparação ou perfis.

Perfis de visibilidade do editor continuam sem excluir texto da publicação. Alternativas guardadas continuam privadas. A retirada explícita de um item na composição define outra fronteira: o item deixa de integrar a composição publicada. Uma cena que começa em um trecho retirado, mas ainda cobre texto publicado, exige conferir a âncora; o publicador não a reposiciona silenciosamente.

Textos autorais são escapados. O leitor não recebe HTML ou CSS arbitrários de campos autorais. Cores, tamanhos, alinhamentos e estilos de tabela passam pelo modelo fechado de validação. PNGs conferidos são incorporados; equações passam pela fronteira lexical do renderizador nativo.

## Compatibilidade e limites

- O ponto de entrada Python de geração reconhece composições e usa o gerador C++ correspondente. O adaptador exclusivamente textual recusa um retrato composto, em vez de omitir seus objetos.
- Fórmulas ativas com erro exigem correção. A leitura pública não é uma simulação interativa ou um ambiente de execução de fórmulas.
- As equações são imagens com alternativa textual; este corte não produz MathML editável.
- Permanecem os limites do gerador: capítulos de nível superior, um Documento selecionado por capítulo, até 100 mil caracteres de texto por capítulo e limite do retrato de preparação de 16 MiB. Muitos PNGs grandes podem exceder esse limite; nada é truncado.
- A projeção traduz os objetos presentes neste motor: texto, PNG, tabela, fórmula e equação. Um tipo desconhecido é recusado sem publicar saída parcial.
- O arquivo Linux anterior de serviços é histórico. Um candidato que incorpore este corte precisa ser remontado e passar pelo gate de instalação; compilar não altera arquivos compactados anteriores.

Validação: [relatório pontual](../validacao/VALIDACAO-PUBLICACAO-OBJETOS-2026-12-04.md). A rodada global e o aceite humano permanecem separados.
