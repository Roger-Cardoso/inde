# Experimentar P5-D7 — recibo de recuperação textual

Use somente um projeto fictício novo. O roteiro não instala nem registra o aplicativo.

```sh
sh scripts/demos/Abrir-demo-preparacao-nativa.sh
```

Editar um Documento e desfazer até o estado já salvo pode dispensar outra escrita principal, mas deixar uma revisão de recuperação a confirmar. Salvar/Ctrl+S passa esse caso por “Conferindo a recuperação do texto…” no trabalhador. A fase não aparece obrigatoriamente em todo salvamento: depende de uma revisão durável a atualizar.

Cancelar antes da etapa mantém o journal anterior. Se a confirmação privada já terminou, cancelar depois conserva esse progresso; o arquivo externo permanece no último estado confirmado até outra tentativa. Um aviso auxiliar de recuperação não significa que o texto principal foi apagado ou que o arquivo externo já foi confirmado.

O teste nativo executa sem display:

```sh
cmake --build build-nativo --target inde_project_file_recovery_tests --parallel 1
ctest --test-dir build-nativo -R '^inde_project_file_recovery_tests$' --output-on-failure
```

O teste cria seus próprios Projetos, journals e reservas SQLite. Exercita estado completo diferente apesar de texto igual, cancelamento antes/depois, falha auxiliar, resultado antigo, nova tentativa, publicação e reabertura. Não reproduza manipulações do journal numa obra autoral.

A situação da compilação, das regressões e da prova gráfica fica na [validação D7](../validacao/VALIDACAO-P5-D7.md).
