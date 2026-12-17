# SN-05 — destino fora da seção no fim do documento

O último bloco da leitura não tem vizinho abaixo. A implementação anterior
retornava sem alteração antes de considerar o pertencimento narrativo; assim,
não era possível retirar esse bloco da seção raiz sem antes fabricar um destino.

Alt+↓ nesse limite passa a usar a fronteira final do escopo como destino, na
mesma posição de leitura. Cada pressão retira o bloco de um escopo, começando
pelo mais interno. A sequência pode terminar na raiz do documento, sem seção.
Quando já está órfão e não tem vizinho abaixo, o comando continua sem efeito.
Alt+↑ no primeiro bloco mantém o comportamento anterior nesta entrega.

A operação usa o planejamento existente de alcances e pertencimento. O motor
de reordenação aceita a ordem física idêntica quando há mudanças explícitas
de alcances ou de pais para aplicar. Sem esse plano, mantém os retornos sem
alteração usados pela reordenação comum. O caso final não insere nem apaga
texto ou parágrafos, preserva identidades, seleção e referências textuais.

O escopo abandonado pode ficar vazio e continua presente, com fim fechado.
Escopos vazios subordinados ficam contidos no pai. Uma seção começando dentro
do último parágrafo também pode ser deixada; ela não deve ser interpretada como
uma marcação a transportar junto quando é justamente o escopo abandonado.
Marcas internas transportáveis continuam usando as regras anteriores.

Desfazer, refazer, recuperação e salvamento usam a transação existente. Não há
alteração de schema ou migração de projetos. O teste de entrada real da CI
inclui saída progressiva de três níveis no fim, raiz com bloco único Unicode,
último parágrafo vazio, desfazer/refazer e persistência do estado órfão.
