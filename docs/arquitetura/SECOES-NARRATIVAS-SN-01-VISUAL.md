# Seções Narrativas — correção visual da SN-01

Registro do primeiro corte visual. O [fluxo atual pela escrita](SECOES-NARRATIVAS-SN-01-ESCRITA.md)
substitui os popups e o inspector por edição no cabeçalho e criação ao digitar.

Esta correção permanece na primeira implementação das Seções Narrativas.
Substitui a apresentação inicial concentrada em formulário e lista: a estrutura
agora aparece diretamente na folha nativa compartilhada. A referência é a
imagem fornecida pelo autor em 10/12/2026, com seção da cozinha, lembrança,
trecho da varanda e outra cena. O formulário continua útil para criar e nomear;
não representa sozinho a experiência da especialidade.

## Representação na folha

- Cabeçalhos azuis para seções principais, verdes para subseções, dourados
  para trechos contextuais. Nome clicável abre a edição da seção correspondente.
- POV, Tempo e Lugar aparecem no próprio cabeçalho. Cada controle abre uma
  pequena edição local com texto livre e escolha de herança. A seta ↑ identifica
  valor herdado. Desmarcar “Definir aqui” conserva a redação anteriormente guardada.
- Trilhos laterais simultâneos indicam os escopos que alcançam cada parágrafo.
  O recuo dos cabeçalhos acompanha a hierarquia. O trecho contextual tem realce
  dourado aplicado aos caracteres exatos no buffer original.
- Árvore à esquerda mostra pertencimento e permite navegar. Recolher a árvore
  recolhe apenas a navegação; não fecha escopo, não esconde prosa e não muda dados.
- Inspector à direita apresenta POV, Tempo, Lugar e a seção/subseção/trecho de
  origem de cada campo. Não depende do percurso anterior do cursor.
- Ao trocar para outra especialidade, estes instrumentos somem. Conteúdo,
  objetos, seus arranjos e o buffer de escrita continuam os mesmos.

## Integração e proteção

`ObjectDocumentEditor` decora as unidades existentes e retém os próprios
`ObjectTextProjection`. Não cria um segundo manuscrito nem usa WebKit. Os
cabeçalhos não entram no texto, nas coordenadas canônicas ou na publicação.

O índice de contexto é recebido por revisão; navegação do cursor atualiza
valores e seleção da árvore, sem salvar nem capturar a prosa. As decorações têm
assinaturas de conteúdo por unidade para manter os widgets ao digitar. A árvore
conserva sua expansão por identidade e atualiza ordem quando as seções mudam de
posição. Campos aplicados passam pelas mesmas operações de Documento,
validação, desfazer e persistência da SN-01. Aplicação de campo confere o valor
original observado; se ele mudou, recusa a edição desatualizada. Composição IME
incompleta e vistas filtradas mantêm as guardas anteriores.

Limites sem resolução ficam identificados na árvore; a interface não apresenta
valores de ancestrais sem resolução como contexto válido. A semântica e o
schema permanecem os da SN-01. Texto livre continua opção permanente; futuras
fontes de tempo, lugar e entidades serão adicionais.

## Limites explícitos

Os cabeçalhos são widgets entre as unidades de parágrafo da folha. Se o início
estiver dentro de um parágrafo, o cabeçalho fica acima dele; o trecho contextual
conserva seu realce exato dentro da prosa. Isso não transforma a fronteira em
quebra de parágrafo. Os trilhos indicam os escopos que interceptam o parágrafo;
não são uma régua com precisão por caractere. Seção estrutural parcial tem aviso
no cabeçalho e seus limites podem ser redefinidos pelo instrumento existente.

Recolhimento do conteúdo da seção, arrasto da seção inteira por seu cabeçalho,
faixas cruzadas independentes e integrações com mapas/cronologia não foram
incluídos nesta correção. A reordenação de blocos permanece na especialidade
Estrutura, com as proteções de continuidade existentes. A apresentação dos
objetos lado a lado é preservada; esta correção não altera suas regras de arranjo.

## Demonstração

Execute `scripts/demos/Abrir-demo-secoes-narrativas.sh`. O projeto fictício novo
contém “Conversa na cozinha — visual”, “Cozinha e lembrança” e “Rascunho livre”.
Na primeira, escolha Seções Narrativas e clique em Varanda na árvore: o inspector
deve mostrar Lia da seção principal, Noite anterior da lembrança e Varanda do
próprio trecho. Edite os campos nos cabeçalhos; desfaça e alterne para Texto.
O lançador cria perfil e projeto próprios, sem usar uma obra existente.
