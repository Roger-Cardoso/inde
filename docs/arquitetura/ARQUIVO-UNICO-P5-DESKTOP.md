# Arquivo único — integração com o desktop Linux

Data: 02/12/2026. Continuidade sobre `e357e11`, branch `feature/inde-p5-single-file`. O pedido atual acrescenta o reconhecimento de `.inde` pelos dispositivos com o aplicativo instalado. A referência de continuidade recuperável nesta sessão é o código e os contratos/validações A–D3 do repositório; a leitura direta do chat indicado não ficou disponível.

**Diretriz consolidada:** essa integração é um [requisito das próximas montagens de distribuíveis e instaladores](REQUISITOS-DISTRIBUICAO.md). Sua ativação na sessão da cópia de teste não é necessária e não foi realizada. O registro de desenvolvimento abaixo permanece como ferramenta técnica opcional.

## Estado herdado e decisão

P5-A entrega o armazenamento SQLite versionado e o transporte reversível; B integra o ciclo no editor; C acrescenta o perfil por blocos; D1–D3 retiram trabalho/esperas do caminho GTK, com confirmação, recuperação e cancelamento. As pendências registradas por D3 continuam abertas.

A base congelada já continha `application/x-inde-project` e a regra `*.inde`. Entretanto, suas regras de instalação estão em um subdiretório `EXCLUDE_FROM_ALL`, não fazem parte da instalação normal da raiz desta edição e seu `Exec=inde` não tinha um lançador correspondente ao executável renomeado `inde-especial` com o ambiente/recursos desta integração.

Este corte instala explicitamente o alvo ativo, seus recursos, os metadados e o lançador público `inde`. As fontes congeladas e os contratos de persistência são preservados. O arquivo externo continua sendo INDE-P5-1; o banco transportado continua no schema 37. O MIME é uma identificação local do aplicativo, não um registro oficial na IANA.

## Identificação

| Camada | Contrato |
| --- | --- |
| Extensão | `*.inde`, sem exigir diferenciação entre maiúsculas/minúsculas |
| MIME | `application/x-inde-project`, conservado da base |
| Nome apresentado | Projeto INDE |
| Assinatura por conteúdo | Cabeçalho SQLite nos bytes 0–15 e `application_id=0x494e4431` no deslocamento 68, big endian |
| Base do contêiner | Subtipo de `application/vnd.sqlite3` |
| Ícone do documento | `application-x-inde-project`, SVG instalado no tema hicolor |
| Aplicativo | `io.github.inde.desktop`, `Exec=inde %f`, ícone `inde` |
| Instâncias | Conserva o comportamento nativo NON_UNIQUE e a lease exclusiva do arquivo |

A prioridade da assinatura INDE supera a assinatura SQLite genérica. Um projeto reconhecível sem extensão recebe o MIME INDE. Um SQLite comum sem extensão permanece SQLite. Uma pasta `Projeto.inde` continua `inode/directory`; não se associa o INDE a todas as pastas.

O registro não converte arquivos nem permite ignorar a validação. Um texto renomeado para `.inde` pode receber o tipo pela extensão, mas o proprietário do armazenamento continua recusando sua abertura. A assinatura não inclui `user_version`: um arquivo com assinatura INDE e versão futura continua identificado como INDE, enquanto a abertura recusa a versão incompatível sem modificá-lo.

## Dois caminhos de uso

1. **Cópia de desenvolvimento preparada:** `scripts/manutencao/integrar-desktop.py` registra os quatro metadados/ícones em `XDG_DATA_HOME` (ou `~/.local/share`). O comando absoluto chama `Abrir-INDE-especial.sh --vazio %f`. O menu sem arquivo abre a tela inicial, sem criar a demonstração. O registro exige a preparação anterior do binário; não compila durante a instalação dos metadados. Caminhos passam pelas duas camadas de escape da especificação Desktop Entry, sem interpolação por shell. Essa entrada depende de a cópia permanecer no mesmo caminho.
2. **Aplicativo instalado por CMake:** `cpp/cmake/DesktopIntegration.cmake` instala `bin/inde-especial`, o lançador `bin/inde`, ícones, MIME e recursos. O lançador encontra os recursos por caminho relativo ao próprio arquivo, configura o ambiente com o mesmo `ambiente.py` e usa o perfil XDG do usuário. O bridge mantém o caminho relativo esperado pelos adaptadores de importação. Essa instalação não depende do checkout para localizar os recursos distribuídos.

Uma instalação direta atualiza suas próprias bases MIME, desktop e ícones quando as ferramentas estão disponíveis. Uma instalação por `DESTDIR` prepara os arquivos sem atualizar caches do host; o empacotador deve fazê-lo na instalação final. O executável público `inde` deve estar no PATH da sessão, como ocorre nos prefixos usuais. O registro de desenvolvimento usa caminhos absolutos.

O script de desenvolvimento recusa colisões com arquivos diferentes ou links antes de alterar os arquivos registrados. Repetir o registro é idempotente. `--remover` retira somente os quatro arquivos com o conteúdo esperado e recompila os caches; preserva arquivos diferentes e outros aplicativos. Ele não reescreve preferências de aplicativos padrão. Para atualização manual de um registro antigo diferente, examine-o antes de removê-lo.

Registrar suporte e escolher um aplicativo padrão são operações separadas. O instalador CMake não altera a preferência do usuário. O script permite a escolha explícita por `--padrao`, restrita ao `XDG_DATA_HOME` da sessão; sem essa opção, apenas anuncia suporte.

## Escopo e pendências

Não há migração, conversão implícita, alteração de limites, compactação, coleta de histórico, nova granularidade semântica ou promoção para main. Este corte não encerra a Fase 5 nem E3–E7 e não representa aceite humano dos cortes anteriores. Windows e macOS exigem registros próprios, ainda não implementados.

Os testes usam bases XDG privadas e projetos fictícios. Conferem a identificação pelo Gio, a validação de arquivos, o encaminhamento real pelo `Gio.DesktopAppInfo`, a preferência MIME isolada e a instalação CMake. O despacho usa um executável de prova na cópia fictícia/instalação temporária: comprova os argumentos e o ambiente, sem declarar que houve um duplo clique no gerenciador do usuário ou uma nova inspeção visual do editor GTK.

[Guia de ativação](../guias/ARQUIVOS-INDE-NO-LINUX.md) e [validação](../validacao/VALIDACAO-P5-DESKTOP.md).

## Referências primárias

- [Shared MIME-info Database](https://specifications.freedesktop.org/shared-mime-info/latest-single/): extensão, assinatura, relação de tipos, ícones e atualização de cache.
- [Desktop Entry Specification](https://specifications.freedesktop.org/desktop-entry/latest-single/): `Exec`, `%f`, `TryExec`, escape e declaração de `MimeType`.
- [MIME Applications Associations](https://specifications.freedesktop.org/mime-apps/latest-single/): suporte do aplicativo e escolha do aplicativo padrão.
- [SQLite — Database File Format](https://www.sqlite.org/fileformat.html): assinatura, versão e campo application ID do cabeçalho.
