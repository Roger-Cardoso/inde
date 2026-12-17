# SN-07 — reserva explícita no escopo esvaziado

Ao mover o último bloco próprio para fora de uma seção, a origem recebe um
parágrafo vazio real, com ID novo. A regra vale para raiz e subseção, inclusive
se o bloco movido já for vazio. O cursor e a seleção continuam no bloco movido.

O planejamento anterior podia deixar apenas um alcance vazio situado junto
ao próximo bloco. A posição de reserva ao subir também usava o início do
vizinho trocado; a vaga correta está depois dele. O novo planejamento posiciona
a origem na vaga estrutural e materializa o parágrafo, sem adotar conteúdo
alheio para preencher a seção.

Escopos esvaziados e o proprietário que perdeu seu último bloco direto são
reservados do mais profundo ao mais externo. Um pai que já continha apenas
filhas continua sendo um contêiner; não há preenchimento em massa ao carregar
um projeto. A reserva ocorre como consequência do movimento aceito.

`reserve_narrative_paragraph` reutiliza a preparação de entrada explícita da
SN-06, mas exige uma identidade nova. Inserções na fronteira usam o proprietário
externo das alternativas; o novo vazio não é incorporado à resma vizinha.
Referências nomeadas, evidências semânticas e estilos têm as fronteiras ajustadas
para seguir os blocos existentes. Separadores já presentes são considerados,
evitando duas linhas vazias quando apenas uma é necessária.

Ancestrais colapsados continuam contendo seus filhos reservados. Se o destino
de um bloco vazio é o pai, sua participação nesse pai permanece válida antes
da reserva do vazio na filha. A posição final do cursor é recuperada pelo ID
do parágrafo original e seu deslocamento local, após todas as inserções.

As operações permanecem rascunhos: a interface confirma movimento e reserva
em uma transação, com o fluxo existente de undo, recovery, CAS e salvamento.
Não há schema novo ou migração de projetos reais. Reordenações que conservam
o conteúdo dentro da mesma seção não acrescentam um preenchimento.
