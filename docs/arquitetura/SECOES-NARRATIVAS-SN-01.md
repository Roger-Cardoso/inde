# Seções Narrativas — SN-01

Início autorizado em 10/12/2026. Nome escolhido pelo autor; formulação de
trabalho, sem converter os exemplos de conversa em especificação definitiva.
A fonte de intenção inclui o registro do Dot sobre Cardoso e Jr em 06/12/2026,
20h22–21h01 da Bahia, e os chats Integrar tipo MIME INDE, Discutir Seções
Narrativas e Fundir Estrutura Narrativa.

## Decisão permanente sobre preenchimento

POV, tempo e lugar começam como texto livre independente. Esse texto é dado
original do autor, não uma etapa provisória de conversão. Integrações futuras
com Tempo, entidades e cartografia serão outras fontes selecionáveis. Deverão
preservar a opção e o conteúdo livre: ativar um vínculo não pode apagar a
redação; voltar ao texto livre deve recuperar a redação guardada. Este corte
não oferece seletores falsos de integração nem interpreta descrições livres.

Cada campo tem valor guardado e escolha independente de definir localmente ou
herdar. Desmarcar o valor local conserva sua redação. Campo local vazio é
recusado com explicação; não implementa o caso de contexto desconhecido.

## Fundação nativa

Uma seção é uma anotação protegida `inde.author.narrative-section`, com nome,
identidade, pai explícito, espécie seção/passagem e os três campos. Reutiliza
DocumentAnchor, evidência semântica, snapshots, undo, CAS e persistência nativa.
Não possui uma segunda cópia do texto. Não há nova tabela ou migração de schema.
O resolvedor deste corte consulta declarações das Seções Narrativas. Perspectivas
e vínculos temporais semânticos anteriores permanecem intactos; não foram
convertidos automaticamente em texto livre nem incorporados como fonte ativa.
Uma seção vazia tem âncora pontual: a permissão foi acrescentada somente às
operações explícitas de seção/reancoragem da seção; marcações comuns continuam
exigindo seleção não vazia.

A publicação literária omite nomes, contextos, seções vazias e registros de
seções retiradas; não os transforma em cenas ou títulos públicos. O agrupamento
retirado deixa um registro arquivado privado para preservar essa distinção.

A versão 1 só interpreta origem `free`. Uma origem futura não compreendida é
recusada sem conversão. Seções possuem apenas intervalos contínuos neste corte;
a generalização futura das abrangências não está simulada por vários sistemas.
Continuam as cotas semânticas existentes e profundidade máxima de 64 pais.

A árvore exige pais existentes, ausência de ciclos, filhos contidos e irmãos
sem sobreposição. Coincidência de limites entre pai e filho é permitida,
necessária ao começar uma subseção vazia no fim do rascunho. Hierarquia é
explícita; não é inferida de dois intervalos parecidos. Âncoras perdidas ficam
preservadas para redefinição humana dos limites e não fornecem contexto ativo.

A consulta é derivada da posição e de seus ancestrais, por campo, com origem.
Não depende da sequência de navegação do cursor. Não infere presença física,
cronologia, verdade, conhecimento do personagem ou pistas que o leitor recebeu.

## Escrita e fronteiras

Nova seção/subseção aceita seleção ou cursor sem conteúdo; o formulário mostra
explicitamente a seção superior escolhida. Situar seleção cria uma passagem
subordinada. As gravidades das âncoras registram a afinidade de inserção: uma
seção aberta aceita escrita em seu fim; criar uma irmã adjacente fecha a
anterior naquela fronteira. Digitação em outra especialidade usa essas mesmas
âncoras.

As operações de organização e redefinição de limites exigem vista completa
e composição IME concluída. Uma vista filtrada não concede alcance implícito
sobre os trechos escondidos.

Encerrar passagem e continuar fora insere um novo parágrafo depois do fim atual
(não corta silenciosamente no cursor), fecha a afinidade da passagem e de seus
filhos que terminam ali, e retoma o pai. Recolher visualmente uma interface não
encerra alcance. Redefinir limites usa explicitamente a seleção capturada.

Remover agrupamento conserva a prosa, oferece conservar contexto nos filhos
ou herdar do novo superior e promove os filhos diretos. O nome/identidade da
âncora permanece para não romper referências externas. Relações explícitas
à anotação impedem a remoção até serem resolvidas. Apagar todo o conteúdo de
uma seção conserva seus registros como órfãos, sem reatribuição automática.

Reordenar parágrafos inteiros de uma seção alinhada a parágrafos pode modificar
sua ordem interna conservando membros/identidades. Uma seção que perderia a
continuidade é recusada antes da confirmação. Trechos parciais mantêm a proteção
existente. Não há escolha automática de novo pai ou fragmentação de abrangência.

## Especialidade e continuação

Seções Narrativas usa a folha comum em C++/GTK. A primeira apresentação com
faixa de contexto, formulário, lista e realce foi substituída pela correção
visual descrita abaixo, com cabeçalhos, trilhos, árvore e inspector. Os controles e realces novos são ocultados
nas outras especialidades; texto e objetos continuam sendo os mesmos. A consulta
pelo cursor reaproveita índice por revisão, sem capturar a prosa nem salvar.

A [correção visual da SN-01](SECOES-NARRATIVAS-SN-01-VISUAL.md) acrescenta
cabeçalhos por unidade de parágrafo, trilhos, árvore e inspector. Faixas independentes cruzando seções,
divisão/mesclagem com prévia, movimentação com alternativas de contexto,
integrações estruturadas, projeções e documentos virtuais são próximos cortes.
Nenhum deles é anunciado como disponível. Os casos 11, 12 e 13 excluídos pelo
autor não foram reintroduzidos.

O teste de utilidade é escrever uma conversa, abrir uma lembrança e outro POV,
sair duas vezes e reconhecer o contexto e sua origem. Isso torna visível a
intenção do autor; a prosa continua responsável pelas pistas dadas ao leitor.
