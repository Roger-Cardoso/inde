# INDE 0.3.0-alpha.1

Ambiente de criação, planejamento e publicação de narrativas. Esta é a primeira versão da nova leva **Implementação e Reparo**, baseada na revisão aprovada **IR-01 r4**. Mantém a base Especial INT-01 (schema 37), com editor unificado, planejamento contextual, espaço Comic e geração local de Sites e Edições. Os próximos ajustes continuam previstos; esta publicação é uma pré-versão.

## Versão inicial da nova leva

Baixe o pacote Linux em [Releases — v0.3.0-alpha.1](https://github.com/Roger-Cardoso/inde/releases/tag/v0.3.0-alpha.1), extraia a pasta inteira e abra `Abrir-INDE-Implementacao-e-Reparo` para a demonstração fictícia ou `bin/inde` para seus projetos. As dependências do sistema estão em `BIBLIOTECAS.json`; o pacote não as instala. As [notas da versão](docs/releases/0.3.0-alpha.1.md) registram validações e trabalho para os próximos cortes.

**F2 ou clique da roda do mouse** abre e fecha a navegação entre módulos. As abas e os instrumentos locais ficam diretamente visíveis nas páginas. **F2 → 0** retoma a origem da consulta, preservando o trecho e a seleção. Cada projeto conserva sua própria memória de ambiente. Veja o [roteiro da demonstração](docs/roteiros/IMPLEMENTACAO-E-REPARO-IR01.md).

## Começar no Linux

Instale as [dependências de compilação](docs/guias/GUIA.md#transportar-a-demo-e-preparar-a-ponte). Depois, na raiz do repositório:

```sh
sh Preparar-INDE-especial.sh
sh Abrir-INDE-especial.sh
```

Na primeira preparação do código-fonte, os recursos cartográficos obrigatórios (~694 MiB compactados) são recuperados do pacote da versão e conferidos por SHA-256. Eles acompanham integralmente o pacote executável e permanecem locais; o aplicativo funciona offline. Para preparar o código sem rede, execute antes:

```sh
python3 scripts/manutencao/restaurar-recursos-release.py --pacote /caminho/INDE-0.3.0-alpha.1-linux-x86_64.tar.gz
```

O aplicativo inicia na tela inicial. **F2 → 7 → 1** cria um projeto e **F2 → 7 → 2** abre um arquivo único `.inde`; **Ctrl+S** salva nele o projeto. O argumento `--vazio` continua
aceito por compatibilidade com os atalhos existentes.

Para um projeto antigo em pasta, use **Projeto → Importar projeto antigo em
pasta…**. Escolha um arquivo novo fora da origem. A importação aceita a base
nativa schema 37, valida uma cópia privada e conserva a pasta original. A pasta
não volta a ser uma opção de salvamento. **Áreas de recuperação…** permite
consultar cópias preservadas e importar uma área anterior para outro arquivo.
Veja [o contrato e o roteiro do arquivo único](docs/arquitetura/ARQUIVO-UNICO-P5-D9.md).

O reconhecimento de `.inde` é um [requisito obrigatório dos próximos distribuíveis e instaladores](docs/arquitetura/REQUISITOS-DISTRIBUICAO.md). Sua ativação nesta cópia de teste não é necessária. Veja o [guia para montagens Linux](docs/guias/ARQUIVOS-INDE-NO-LINUX.md).

## Documentos por objetos e matemática

Nesta branch, o editor de **Escrita** tem as abas **Texto, Semântica, Estrutura e Composição**. Composição reúne Tabelas, Fórmulas e Matemática; Semântica reúne também Linguística e Vínculos. Todos usam o mesmo Documento: figuras, tabelas, fórmulas e equações LaTeX editáveis, com salvamento dentro do projeto. Veja o [roteiro nativo](tools/obj01-pilot/NATIVO.md) e os limites de integração. A interface é C++/GTK4; as equações são desenhadas nativamente com Cairo/Pango.

A consolidação e o novo menu Arquivo estão descritos em [EDITOR-06](docs/arquitetura/EDITOR-CONSOLIDACAO-06.md).

## Previsões durante a escrita

Na especialidade **Texto**, abra **Previsões…** na faixa Edição. O popup oferece completação, correção, próxima palavra e expressões curtas offline: **↑/↓** escolhem, **Tab** aceita e **Esc** dispensa. Cada nível pode ser desativado. A classificação usa contexto de até quatro palavras anteriores e um modelo compacto distribuído com o aplicativo. O popup também consulta os dicionários pessoais habilitados e os nomes, apelidos e termos temporais do projeto aberto. O aprendizado é separado por projeto. Trechos explicitamente vinculados a entidades oferecem tooltip e abrem a ficha no Planejamento com **Ctrl+clique** ou **Alt+Enter**. Veja [PREV-03: vocabulário e vínculos](docs/arquitetura/PREVISOES-VOCABULARIO-VINCULOS-03.md) e [PREV-02: modelo e limites](docs/arquitetura/PREVISOES-CONTEXTO-02.md).

Os **comandos in-line** usam o mesmo popup na folha: modelos do documento e buscas como `@personagem:nome` aparecem no cursor, com setas, Tab e Esc. A escolha de uma entidade mantém a prévia de nome, resumo e vínculo. Consulte [INL-01 e o diagnóstico](docs/arquitetura/COMANDOS-INLINE-POPUP-01.md).

## Publicar o Site pelo GitHub

Nesta branch, **Publicação → GitHub** conecta a conta e vincula repositório e branch ao Site. No Catálogo, prepare, compare e confirme o envio; consulte a implantação pelo recibo. O cliente usa a API nativa e o cofre do computador. Veja o [contrato e a demo](docs/arquitetura/PUBLICACAO-GITHUB-NATIVA.md), o [cadastro da App](docs/guias/CADASTRO-GITHUB-APP-INDE.md) e a [validação focal](docs/validacao/VALIDACAO-GITHUB-NATIVO-2026-12-04.md). O login e as consultas reais foram conferidos; o envio foi validado em Git local isolado, sem alterar Literature.

## Estrutura do repositório

| Pasta | Conteúdo |
| --- | --- |
| [`cpp/`](cpp/) | Aplicativo nativo GTK, integração com o núcleo e configuração CMake |
| [`motor/`](motor/) | Processamento editorial e geração de publicações |
| [`interface/`](interface/) e [`recursos/`](recursos/) | Interface web e recursos dos sites gerados |
| [`fontes/`](fontes/) e [`metadata/`](metadata/) | Fontes de referência, manifestos e proveniência |
| [`scripts/`](scripts/) | Demonstrações, importação e manutenção |
| [`tests/`](tests/) | Testes de integração e ferramentas de verificação |
| [`docs/`](docs/) | Guias, arquitetura, roteiros e validação |

## Documentação

- [Integração dos laboratórios locais](docs/arquitetura/INTEGRACAO-LABORATORIOS.md)
- [Guia do INDE](docs/guias/GUIA.md)
- [Roteiro de uso no GTK](docs/roteiros/ROTEIRO-GTK.md)
- [Arquitetura e integração](docs/arquitetura/INTEGRACAO-01.md)
- [Validação da edição integrada](docs/validacao/VALIDACAO-INTEGRACAO01.md)
