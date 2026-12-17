# Requisitos de distribuíveis e instaladores

Diretriz do usuário em 02/12/2026: o reconhecimento do arquivo `.inde` é um requisito obrigatório das próximas montagens de distribuíveis e instaladores. Não se deve ativar a associação na versão de teste para satisfazer essa diretriz. Preparação/compilação, testes e demos não registram o aplicativo na sessão pessoal.

## Critérios de aceite no Linux

Cada montagem instalável deve incluir:

- o executável nativo e um lançador funcional, com recursos encontrados fora do checkout;
- o tipo `application/x-inde-project`, nome Projeto INDE, regra `.inde` e assinatura interna;
- a entrada de aplicativo com encaminhamento do caminho ao INDE, sem abrir demonstração pelo menu;
- ícones de aplicativo e de documento;
- atualização dos caches MIME/desktop/ícones na instalação final, ou hooks equivalentes do gerenciador de pacotes;
- preservação das preferências de aplicativo padrão: registrar suporte não escolhe um padrão sem autorização do usuário.

Antes de aprovar uma montagem Linux, configurar com `-DINDE_BUILD_CORE_TESTS=ON` e executar:

```sh
cmake --build build-nativo --target inde_distribution_checks --parallel 1
```

Esse alvo prepara as dependências nativas necessárias e exige os testes de integração desktop e instalação. A instalação em prefixo temporário precisa comprovar presença dos arquivos obrigatórios, identificação e ícone pelo Gio, encaminhamento literal de caminhos e abertura vazia pelo menu. `DESTDIR` não pode atualizar os caches da máquina que monta o pacote.

Os testes são executados em perfis XDG temporários. O script de registro da cópia de desenvolvimento permanece somente como instrumento técnico opcional; não é um passo necessário para usar ou validar esta versão de teste.

Um arquivo com apenas fontes de laboratório não equivale a instalador ou pacote do aplicativo. A rotina histórica `empacotar.py` não certifica uma montagem instalável. AppImage e outros formatos que venham a ser adotados devem cumprir os mesmos critérios no artefato final e documentar seus hooks de integração. Windows e macOS exigirão registros equivalentes, próprios de cada sistema, antes de anunciar suporte nessa plataforma.

O montador `scripts/manutencao/montar-pacote-linux.py` prepara um candidato relocável com o gate obrigatório, manifesto e requisitos declarados. Exige `--base-linux ubuntu-24.04` ou `--base-linux debian-12` e recusa previamente requisitos GLIBC/GLIBCXX/CXXABI acima da base escolhida, por inspeção ELF. A aprovação desse limite não substitui executar o pacote naquela distribuição nem confere compatibilidade entre versões da ICU, GTK e demais bibliotecas. `BIBLIOTECAS.json` registra a base e os requisitos dos executáveis.

A extração permite abrir o aplicativo sem checkout ou compilador, mas não registra os metadados no desktop e não inclui bibliotecas do sistema. O teste de instalação também executa o diagnóstico nativo de serviços sem display e recusa pacote incompleto. O [guia dos serviços em outra instalação](../guias/SERVICOS-CLOUDFLARE-NO-LINUX.md) delimita o ensaio com HOME e barramento privados e a instalação real em outra máquina ainda pendente.

[Contrato técnico do desktop](ARQUIVO-UNICO-P5-DESKTOP.md) e [guia para montagens](../guias/ARQUIVOS-INDE-NO-LINUX.md).
