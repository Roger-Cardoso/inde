# EDITOR-04 — marcações, nomes e ajuda no texto

Corte local de 13 de dezembro de 2026, em C++20/GTK4/gtkmm, na branch
`feature/inde-p5-single-file`, HEAD
`e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. As alterações permanecem locais.
A folha continua compartilhada entre especialidades.

## Comportamento entregue

- **Novo elemento** no clique direito de uma seleção: cria a ficha pelo serviço
  existente e vincula o trecho; disponível em todas as especialidades.
- A marcação pode escolher o nome principal ou um pseudônimo existente e
  cadastrar um pseudônimo no próprio formulário. A identidade é sempre o UUID
  da ficha; o nome de apresentação é uma escolha separada.
- Diálogo oferece **Respondendo a** com pessoa e trecho da fala alvo. B→A é
  uma relação explícita, independente da classificação Resposta/Réplica.
- **Marcações neste trecho** permite consultar e editar marcações localizadas.
- **Voltar** retorna à escolha de tipo, conservando a seleção do manuscrito.
- São 36 opções novas em narração, descrição, diálogo, pensamento, passagens e
  contexto temporal, sem retirar as anteriores.
- A ajuda sob o ponteiro acompanha a posição dentro do parágrafo: marcações,
  nomes/fichas, campos, notas, relações recebidas/enviadas, datas disponíveis e
  contexto narrativo com origem da herança. Tem limites de tamanho e quantidade.
- Ao salvar, o foco retorna à escrita. Nome escolhido e conexão integram uma
  operação de desfazer/refazer; criação de ficha/pseudônimo é cadastro separado.

A [arquitetura](../arquitetura/EDITOR-MARCACOES-04.md) registra contratos de
identidade, versões, persistência, compatibilidade e limites. O
[roteiro](../roteiros/EDITOR-MARCACOES-04.md) apresenta o teste pelo escritor.

## Evidência técnica

Diretório: `evidencias-editor-marcacoes-04/`. Os testes de alteração usam
projetos fictícios e perfis isolados. Os testes gráficos operam teclado e mouse
reais em X11/Xvfb; a observação de widgets não altera os dados semânticos.

| Verificação | Resultado | Evidência |
| --- | --- | --- |
| Build Release e ligação nativa final | Aprovados | `build-compat-final.log`, `build-choice-height.log`, `build-focus-final.log` |
| CTest Release completo | 92/92; 424,84 s | `ctest-final.log` |
| Núcleo novo, incluído nos 92 | 24 verificações | `core.log`, `inde_editor_semantic_tests` |
| Interface das marcações, binário final | 14 etapas | `gtk-19/resultado.json`, `gtk-19.log` |
| Folha compartilhada entre especialidades | 95 etapas | `shared/resultado.json`, `shared.log` |
| Tradução HTML | 6 verificações novas e 15 anteriores | `publication/resultado.json`, `publication.log` |

Os 24 itens são verificações internas de um teste do CTest, não testes
adicionais a somar aos 92. Os testes gráficos têm sobreposição intencional.
Após o passe completo do núcleo, as mudanças foram de interface e de seu
instrumento de observação; os testes gráficos finais e o pacote usam o binário
com essas correções.

O núcleo verifica round-trip de nomes/identidades, recusa de metadados inválidos,
pseudônimo pertencente a outra ficha, duplicidade, profundidade de JSON,
campos pessoais coincidentes, versões futuras opacas, direção de resposta,
desfazer/refazer, perspectiva v2, persistência e alias removido. Os testes
conferem integridade SQLite e referências; a publicação recusa entradas
incompatíveis sem emitir resultado parcial e não vaza metadados privados de
nomes. As definições v1 são preservadas, e os tipos v2 usam o armazenamento
existente, sem migração de schema.

## Problemas corrigidos durante o teste

1. Escolhas flutuantes GTK dentro do formulário podiam capturar a entrada e
   impedir clicar na confirmação. A falha foi reproduzida em Xvfb e no display
   :0 com dados sintéticos. Os seletores semânticos agora abrem listas nativas
   pesquisáveis dentro do próprio formulário, com teclado e paginação.
2. Uma lista interna podia encolher e sobrepor a opção seguinte. A altura mínima
   acompanha o conteúdo até o limite de rolagem; escolher o pseudônimo foi
   repetido pelo clique real.
3. Ao salvar, o foco podia ir para Biblioteca e Ctrl+Z não chegar à escrita.
   O retorno do foco aguarda o fechamento do formulário e verifica o documento.
4. Campos de tipos pessoais com o mesmo nome interno dos novos metadados não
   podem ser interpretados, ocultados ou apagados por esta funcionalidade.
5. O teste de persistência tinha nomes de tabela/colunas incorretos. Eles foram
   corrigidos para o schema real, sem alteração de banco do produto; o fluxo
   completo foi repetido e aprovado em `gtk-19`.

Os diretórios de diagnóstico anteriores permanecem como evidência de tentativas
e correções; não representam passes finais. Há avisos do ambiente de teste
(portal/PipeWire e remapeamento Unicode do xdotool); os ensaios finais confirmam
encerramento normal e ausência de críticos GTK/GDK/GObject do aplicativo.

## Limites e preservação

- O tooltip consulta; as ações ficam no menu de contexto e nos detalhes. Ele
  não executa lógica, não salva e não consulta serviços remotos.
- A seleção rápida de resposta lista o documento atual. O gerenciamento
  completo de relações mantém os recursos entre documentos já existentes.
- Escolher nome/pseudônimo não reescreve a prosa. Um alias removido conserva o
  nome registrado na marcação, identificado como retirado da ficha.
- Cancelar/desfazer uma marcação não apaga fichas ou pseudônimos cadastrados.
- Voltar preserva o trecho, mas não converte os campos preenchidos de outro tipo.
- Registros v1 permanecem legíveis. Os campos v2 exigem as definições deste
  binário para edição/tradução; não há promessa de leitura dos novos campos
  por executáveis antigos.
- Não se declara passe novo de Debug/sanitizadores, instalação limpa em outro
  computador, execução de CI remota ou aceite humano. O workflow foi atualizado;
  a verificação apresentada é local. As bibliotecas de sistema não são embutidas.
- Não houve commit, push, publicação remota, alteração de main ou abertura/
  migração de projetos autorais. A base compactada original permanece intacta.
  O checkout oficial irmão conserva HEAD
  `d41a5c9b9809ca7d40beb6ff10f22f1a5b451e0b` e sua alteração preexistente de modo
  em `Preparar-ponte.sh`; ele não estava limpo antes desta entrega.

## Executável entregue e conferência

- Pasta pronta: `build-nativo/distribuicao/INDE-EDITOR-MARCACOES-20261213`.
- Entrada: **Abrir-INDE-Editor**, que executa o ELF nativo compilado e prepara
  uma cópia fictícia nova e um perfil separado em `testes/` a cada abertura.
- Documento: **Conversa — marcações**, com Lia/A Guardiã e Raul/O Visitante,
  duas falas conectadas e contexto narrativo da varanda. Há também instruções
  em um segundo documento.
- Arquivo para transportar: `build-nativo/distribuicao/INDE-linux-x86_64-editor-marcacoes-20261213.tar.gz`.
- SHA-256: `730a65a9435780c0d794864c5e5e97241a9e8d12c1ac1b9f85834a8e62699e97`.
- Manifesto instalado: 8.295 arquivos conferidos individualmente.
- Gate de distribuição: 2/2, 42,60 s, incluindo diagnósticos e recursos
  instalados (`package-build.log`).
- Pacote extraído em caminho com espaços: 6 verificações aprovadas, abrangendo
  manifesto/ELF, recursos instalados, lançador com cópia/perfil isolados,
  edição real, salvamento/reabertura com identidade e relação, integridade/FKs
  e dois encerramentos normais (`package/resultado.json`, `package-test.log`).

O pacote anterior EDITOR-03 foi preservado e seu SHA-256 reconferido em
`pacote-anterior-preservado.json`. O arquivo completo de evidências não é
incluído no tar.gz; pertence ao checkout de auditoria. O manifesto deste corte
identifica fontes, evidências e o artefato, sem substituir os registros
históricos dos candidatos anteriores.

Para conferir novamente no checkout:

```sh
python3 tests/project_file/verify_editor_semantic_evidence.py \
  --pacote build-nativo/distribuicao/INDE-EDITOR-MARCACOES-20261213 \
  --arquivo build-nativo/distribuicao/INDE-linux-x86_64-editor-marcacoes-20261213.tar.gz
```
