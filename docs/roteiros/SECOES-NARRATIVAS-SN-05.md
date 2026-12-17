# SN-05 — Alt+↓ no limite final

Abra **Abrir-INDE-Seções** na pasta SN-05 entregue. O editor nativo está
compilado. Essa entrada cria uma cópia fictícia e um perfil separado em `testes/`.

1. Em Escrita, abra **Limite final — seções** e a especialidade **Seções Narrativas**.
   Todo o manuscrito termina dentro de três níveis: Base final → Filha final →
   Profunda final. Não há parágrafo órfão depois deles.
2. Clique em **Solto.**, o último parágrafo, e use **Alt+↓**. O bloco sai da
   Profunda e passa à Filha. O texto e a posição do cursor permanecem.
3. Use **Alt+↓** novamente. O bloco sai da Filha e passa à Base. Uma terceira
   pressão o deixa na raiz do documento, fora de todas as seções.
4. Confira o término dos trilhos. As seções e seus contextos continuam na folha
   e na árvore. Nenhum parágrafo ou caractere foi acrescentado para fabricar
   um destino. Mais um Alt+↓, agora órfão e no fim, não altera o documento.
5. Desfaça e refaça. O pertencimento deve voltar e sair novamente. Também pode
   voltar ao início de Solto. e usar Backspace para incorporá-lo à Base.
6. Salve e encerre. Reabra a mesma cópia com `bin/inde` e o caminho
   `testes/<pasta criada>/Projeto.inde`; o bloco deve continuar fora das seções.

Dentro da leitura, Alt+↑/↓ continua trocando o bloco com seu vizinho. No limite
final, onde não existe vizinho abaixo, Alt+↓ atravessa uma fronteira de contexto
por pressão. Uma seção raiz pode ficar vazia, mas continua disponível e não
recaptura automaticamente o bloco que acabou de sair dela.

Os documentos **Teclado — seções**, **Subseção parcial — movimento** e
**Movimento — subseção removida** continuam disponíveis para conferir Enter,
Backspace, movimento após retirar subseções, Ctrl+Tab nos cabeçalhos e árvore.
