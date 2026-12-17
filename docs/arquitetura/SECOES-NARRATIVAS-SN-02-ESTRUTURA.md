# SN-02 — divisão e união com prévia

Continua o fechamento das operações de uso real do plano de Seções Narrativas.
Mantém o contrato visual compacto SN-01, herança por edição, folha comum e texto
livre permanente. Não introduz integrações de Tempo/Mapas/entidades, intervalos
contextuais independentes cruzados ou movimentos com interpretação automática.

## Dividir

O menu de botão direito do cabeçalho oferece “Dividir no cursor…”. A posição é
o cursor da prosa, conservado ao abrir o menu. A divisão não insere nem apaga
caracteres: requer início de parágrafo dentro de uma seção estrutural não vazia,
depois do primeiro parágrafo e antes do fim. A primeira seção conserva identidade
e nome. A nova irmã recebe identidade própria e nome provisório “Continuação”,
editável diretamente no cabeçalho.

A prévia oferece conservar as declarações contextuais nas duas partes ou fazer
a segunda herdar de seu pai. Conservar copia apenas as declarações locais da
seção dividida; os campos já herdados continuam herdados. É uma escolha explícita
de organização, diferente de Ctrl+Enter, que continua iniciando uma irmã com
herança padrão. Filhos inteiramente à direita passam à nova seção, conservando
identidade e campos locais. Um corte atravessando um filho é recusado.

Os objetos próprios não têm posição textual suficiente para inferir a divisão
de seu pertencimento. Se existirem, a prévia permite mantê-los na primeira parte
ou atribuí-los à segunda, como conjunto. Objetos de filhos acompanham os filhos.
Nenhuma dessas escolhas move a geometria ou a ordem visual dos objetos. Dividir
individualmente esse conjunto conforme a ordem mista é trabalho posterior.

## Unir

“Unir à próxima seção…” atua sobre a próxima irmã do mesmo pai, pela ordem do
manuscrito. Ambas devem ser estruturais, resolvidas e não vazias. Não se pula
uma irmã intermediária nem se absorve texto sem seção entre elas. É permitido
apenas contato direto ou uma quebra de parágrafo separadora.

A primeira seção conserva identidade e nome e passa a abranger ambas. A prosa
e as identidades dos parágrafos permanecem idênticas. A prévia tem duas políticas:

- **Conservar o contexto da segunda como passagem interna:** conserva também sua
  identidade, nome, filhos, objetos e declarações locais; converte o segundo
  agrupamento em passagem subordinada. Quando a nova herança mudaria um valor
  efetivo, fixa esse valor na passagem. Valores locais vazios são permitidos.
- **Aplicar o contexto da primeira à segunda:** arquiva o segundo agrupamento,
  promove seus filhos e transfere seus objetos à primeira. Campos locais dos
  filhos permanecem. Relações explícitas com a identidade que seria arquivada
  impedem a operação; não se eliminam ou redirecionam relações silenciosamente.

A conservação se refere aos valores textuais efetivos. A ascendência e as
origens podem mudar, como indicado na prévia; não é uma promessa de conservar
a mesma cadeia de herança depois de modificar a estrutura.

## Transação, apresentação e persistência

As operações produzem rascunhos puros, validados pelo Documento existente.
Cancelar não faz alteração. Confirmar exige o mesmo documento, época e revisão
que originaram a prévia e passa pela transação normal de edição. Desfazer/refazer
restauram as identidades e metadados; salvamento e recuperação usam o mecanismo
do arquivo único `.inde`. Não há schema novo nem migração de projeto autoral.

A prévia é uma confirmação de operação estrutural. A edição cotidiana de nome,
POV, Tempo e Lugar continua no cabeçalho, sem cadastro, painel de contexto ou
novos botões permanentes. Os realces permanecem restritos à especialidade própria.

## Próximos cortes ainda abertos

Faixas de contexto independentes que atravessam seções, cortes através de filhos,
distribuição individual de objetos na divisão e movimentações com alternativas
de contexto precisam de contrato e interface próprios. O SN-02 não afirma
concluir toda a direção de Estrutura Narrativa nem resolver essas operações.
