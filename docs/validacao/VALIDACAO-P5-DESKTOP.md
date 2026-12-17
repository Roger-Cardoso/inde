# Validação — integração .inde com o desktop Linux

Data: 02/12/2026. Base `e357e11`, branch `feature/inde-p5-single-file`. Alterações locais, ainda sem commit/push. A CI foi ampliada para incluir os testes e suas dependências; não houve execução remota deste corte.

## Resultado local

Configuração CMake Release concluída. `cmake --build build-nativo --target inde inde_web_bridge --parallel 1` concluiu com `ninja: no work to do`: nenhum fonte C++ do aplicativo foi alterado neste corte. Os testes usam os executáveis nativos existentes e a nova configuração de instalação.

```sh
ctest --test-dir build-nativo -R '^(inde_project_file|inde_recovery_transport_tests)' --output-on-failure
```

**10/10 testes CTest aprovados em 16,30 s**: oito testes existentes de armazenamento/transporte/sessão/tarefa/recuperação e os dois testes novos de desktop e instalação. Não foi reexecutada a suíte gráfica geral de 103 casos. Este corte altera metadados, instalação, lançador e testes; não altera o motor de edição.

| Percurso | Evidência |
| --- | --- |
| MIME por conteúdo | Arquivo real criado pela CLI, inclusive sem extensão e com extensão maiúscula |
| MIME/ícone | Gio retorna `application/x-inde-project` e `application-x-inde-project` |
| SQLite comum | Continua `application/vnd.sqlite3` |
| Pasta antiga `.inde` | Continua `inode/directory` |
| Extensão falsa / versão futura | Tipo pode ser identificado; proprietário recusa o conteúdo, bytes preservados |
| Despacho por DesktopAppInfo | Caminho literal com espaços, acentos, aspas, dólar, crase, percentual e barra invertida chega ao executável de prova |
| Entrada do menu sem arquivo | Nenhum argumento de projeto; não cria demonstração |
| Registro local | Oito casos unittest dentro de `inde_project_file_desktop_tests`; idempotência, retirada, conflito e link exercitados |
| Aplicativo padrão | Opção `--padrao` executada em perfil XDG temporário e consultada por `xdg-mime` |
| Instalação CMake | Prefixo temporário com espaços; binário copiado comparado por SHA-256; lançador, bridge, recursos web e matemática presentes |
| Caches | `DESTDIR` não cria caches; instalação direta temporária cria as bases MIME, desktop e ícones sem avisos CMake |
| Lançador instalado | Gio despacha arquivo e abertura vazia com recursos/perfil correspondentes à instalação temporária |

O teste de despacho substitui somente o binário da cópia fictícia/instalação temporária por um registrador de argumentos/ambiente. O aplicativo real não é substituído no checkout. Não se apresenta isso como nova prova visual de abertura/edição GTK nem como duplo clique real no gerenciador da sessão pessoal.

## Preservação e limites

`verificar_base.py --integrado`: 758 arquivos conferidos, schema 37 preservado. `verificar_base.py`: 641 arquivos conferidos da base schema 28. Nenhuma alteração nas fontes congeladas ou migração de projetos autorais. Main conserva a alteração preexistente em `Preparar-ponte.sh`; este corte trabalha exclusivamente em `obj01-audit`.

As associações e arquivos da sessão pessoal não foram modificados. Na orientação posterior desta mesma data, o usuário definiu a integração como [requisito dos próximos distribuíveis e instaladores](../arquitetura/REQUISITOS-DISTRIBUICAO.md), sem ativação na cópia de teste. O registro da cópia permanece somente como instrumento técnico opcional.

Permanecem os limites de A–D3: formato experimental, cotas, dependências nativas, área privada de recuperação, granularidade semântica incompleta e pendências de maturidade. O MIME não é um registro IANA nem certificação de bancos arbitrários. Windows/macOS e uma distribuição AppImage final continuam fora deste corte.

O [contrato](../arquitetura/ARQUIVO-UNICO-P5-DESKTOP.md) explica os dois caminhos de instalação. O log final está em [ctest.txt](evidencias-p5-desktop/ctest.txt).
