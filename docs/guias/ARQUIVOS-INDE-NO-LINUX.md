# Arquivos .inde no Linux

O projeto em arquivo único pode aparecer no gerenciador de arquivos como **Projeto INDE**, com ícone próprio e suporte à abertura pelo INDE. A escolha do aplicativo padrão é separada do registro do formato.

O usuário definiu essa integração como [rigor obrigatório das próximas montagens](../arquitetura/REQUISITOS-DISTRIBUICAO.md), sem ativação nesta versão de teste. O registro de desenvolvimento descrito abaixo é uma ferramenta técnica opcional; não é uma etapa de uso da demonstração.

## Instrumento opcional para testes de integração

Na raiz de `obj01-audit`, depois de preparar o aplicativo:

```sh
sh Preparar-INDE-especial.sh
python3 scripts/manutencao/integrar-desktop.py --padrao
```

O registro usa `XDG_DATA_HOME`, ou `~/.local/share`, sem sudo. A opção `--padrao` escolhe o INDE para esse MIME. Para apenas anunciar o suporte, retire essa opção. A entrada do menu abre a tela inicial; um arquivo recebido é encaminhado ao ciclo nativo já existente de abertura/validação/recuperação.

No Linux Lite/Ubuntu, as ferramentas de registro são fornecidas por:

```sh
sudo apt install shared-mime-info desktop-file-utils libgtk-3-bin
```

A cópia preparada deve permanecer nesse caminho. O registro usa o lançador e o perfil de desenvolvimento dessa cópia. Se já houver uma integração diferente no mesmo destino, o script a preserva e informa a colisão para exame manual.

Para retirar os metadados idênticos desta cópia:

```sh
python3 scripts/manutencao/integrar-desktop.py --remover
```

Esse comando não restaura uma preferência de aplicativo padrão anterior. O desktop normalmente ignora aplicativos que já não estão instalados; outro padrão pode ser escolhido pelo menu “Abrir com”.

## Preparar uma instalação fora do checkout

```sh
cmake -S cpp -B build-nativo -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-nativo --target inde inde_web_bridge --parallel 2
cmake --install build-nativo --prefix "$HOME/.local"
```

O prefixo precisa ser gravável e seu diretório `bin` deve estar no PATH da sessão. As dependências nativas da [preparação do aplicativo](GUIA.md) continuam necessárias; essa instalação não é um pacote AppImage nem uma distribuição autossuficiente de bibliotecas.

Para uma montagem destinada à distribuição, configure com `-DINDE_BUILD_CORE_TESTS=ON` e exija `cmake --build build-nativo --target inde_distribution_checks --parallel 1` antes da aprovação do artefato. Isso valida uma instalação isolada; não registra o aplicativo na sessão pessoal.

O CMake instala o executável, lançador `inde`, recursos e metadados; atualiza os caches locais quando possível. Se desejar escolher o aplicativo instalado como padrão:

```sh
xdg-mime default io.github.inde.desktop application/x-inde-project
```

Um registro de desenvolvimento no mesmo diretório de dados pode sobrepor a entrada instalada. Use o registro que corresponde à cópia que deseja abrir.

Empacotadores podem usar `DESTDIR` para preparar um pacote: nessa modalidade, a atualização dos caches do sistema de destino fica para os passos de instalação do pacote.

## Conferir

```sh
gio info -a standard::content-type /caminho/Projeto.inde
xdg-mime query default application/x-inde-project
```

O primeiro deve mostrar `application/x-inde-project` para um arquivo reconhecido. O segundo mostra o aplicativo padrão que o desktop consulta. A aparência e o momento da atualização visual dependem do gerenciador de arquivos/cache da sessão.

Uma pasta antiga terminada em `.inde` continua sendo uma pasta; este registro não a converte. Renomear qualquer arquivo para `.inde` também não cria um projeto válido. A abertura exige a validação do formato real pelo INDE.

No fluxo atual do editor, pastas antigas entram somente por **Importar projeto
antigo em pasta…**. A importação aceita a base nativa schema 37, pede um arquivo
novo fora da origem, valida uma materialização privada e conserva a pasta.
Recentes e o argumento de inicialização também encaminham uma pasta para essa
importação. Novo, Abrir, Salvar e Salvar cópia trabalham apenas com arquivos.
O lançador principal sem argumentos abre a tela inicial. Veja o
[roteiro D9](../roteiros/ARQUIVO-UNICO-P5-D9.md).

O arquivo armazena estados confirmados. A recuperação durante a edição ainda usa a área privada do usuário; registre o trabalho no arquivo com Salvar antes de transportá-lo para outro dispositivo. **Áreas de recuperação…** permite consultar áreas anteriores e importar uma delas para outro arquivo, sem apagar as cópias preservadas. Veja o [contrato atual do projeto](../arquitetura/ARQUIVO-UNICO-P5-D9.md).
