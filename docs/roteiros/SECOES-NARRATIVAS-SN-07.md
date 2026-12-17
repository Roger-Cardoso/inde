# SN-07 — vazio próprio depois de mover o último bloco

Abra **Abrir-INDE-Seções** na pasta entregue. O editor nativo já está compilado.
A entrada prepara um modelo fictício e um perfil separado em `testes/`.

1. Abra **Último bloco — seção**, na especialidade **Seções Narrativas**.
   **Alvo.** está na seção de origem; **Vizinho.** está fora dela.
2. Em Alvo., use **Alt+↓**. A ordem deve ficar: um bloco vazio da seção,
   Vizinho., Alvo. O cursor acompanha Alvo. O vizinho continua fora da seção.
   Clique na linha vazia: ela deve ser um campo normal de escrita da origem.
3. Desfaça uma vez: devem voltar os dois blocos e seus IDs originais. Refaça:
   deve voltar o mesmo vazio reservado. Mais um Alt+↓ no Alvo. já órfão e no
   fim não deve acrescentar outros vazios.
4. Abra **Último bloco — subseção**. Alvo. é o único bloco da subseção; Antes.
   e Depois. são do pai. Teste **Alt+↑**, desfaça, e teste **Alt+↓**. A subseção
   deve conservar um vazio próprio nas duas direções. Os outros blocos seguem
   no pai, inclusive Depois., que não deve ser capturado pela subseção.
5. Abra **Último bloco — vazio**. Mova o único parágrafo vazio com Alt+↓.
   Deve surgir outro vazio na seção. O antigo acompanha o cursor para fora,
   com sua identidade preservada. São dois parágrafos distintos.
6. Salve e encerre. Reabra a mesma cópia por `bin/inde` e o caminho
   `testes/<pasta criada>/Projeto.inde`. Confira os vazios e seus pertencimentos.

A reserva acontece na operação que esvaziou a seção, inclusive quando ela é
uma subseção. Apenas o separador necessário ao novo parágrafo é acrescentado.
Os blocos existentes conservam seus textos, IDs, estilos e referências.
O movimento e a criação do vazio são uma operação única para desfazer/refazer.
