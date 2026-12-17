# Experimentar P5-D4 — Comic e arquivo único

Este roteiro não registra o MIME nem instala o aplicativo no desktop. Usa somente o demonstrador com projeto fictício novo.

Na raiz desta cópia:

```sh
sh scripts/demos/Abrir-demo-preparacao-nativa.sh
```

No aplicativo, abrir Criar → Comic, usar “Exemplo de comic” e alterar uma fala. Usar **Salvar do projeto / Ctrl+S** para confirmar o trabalho no arquivo único. A etapa de Comic usa o trabalhador; a ação específica “Salvar comic”, fora do ciclo do arquivo, continua sendo a ação síncrona anterior.

Experimentar também fechar ou trocar o projeto enquanto o Comic possui alterações. Quando não há outra operação/seletor/entrada provisória pendente, a transição deve passar pela confirmação do arquivo, sem exigir salvar manualmente o Comic antes. Falha na preparação deve conservar o editor e seu rascunho.

Cancelar antes de o Comic ser confirmado conserva o rascunho. Se a transação privada já terminou, ela não é desfeita pelo cancelamento do arquivo: o Comic fica salvo na área de trabalho e uma nova confirmação inclui esse conteúdo no `.inde`. Só o arquivo confirmado deve ser transportado para outro dispositivo. O progresso pode atravessar rapidamente a etapa de Comic nos exemplos pequenos.

Para as verificações automatizadas em um ambiente com as dependências nativas e display virtual disponíveis:

```sh
cmake --build build-nativo --target inde_project_file_comic_tests inde_project_file_comic_ui_tests --parallel 1
ctest --test-dir build-nativo -R '^inde_project_file_comic(_ui)?_tests$' --output-on-failure
```

O teste de widgets não é prova de interação completa por teclado/mouse. Seus limites locais estão no [relatório de validação](../validacao/VALIDACAO-P5-D4.md).
