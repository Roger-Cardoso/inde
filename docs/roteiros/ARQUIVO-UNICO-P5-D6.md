# Experimentar P5-D6 — abertura nativa preparada

Use somente projetos fictícios novos. O roteiro não instala nem registra o aplicativo.

```sh
sh scripts/demos/Abrir-demo-operacoes-arquivo.sh
```

Abrir um arquivo único, criar outro, continuar na cópia do estado atual e retomar um estado passam por “Carregando as informações do projeto…”. O projeto anterior permanece vinculado enquanto se prepara o novo domínio. Na restauração, uma falha de validação nativa impede que o estado escolhido seja publicado.

O cancelamento continua disponível somente antes das fronteiras já estabelecidas. Abrir/criar/copiar já publicaram a área ou o destino quando chegam ao carregamento nativo; a interface permite solicitar saída ao terminar, mas não oferece desfazer essa publicação. Na retomada do histórico, a validação nativa antecede a publicação e admite cancelamento nessa preparação.

Os testes nativos usam projetos/perfis temporários e executam sem display:

```sh
cmake --build build-nativo --target inde_project_file_open_tests --parallel 1
ctest --test-dir build-nativo -R '^inde_project_file_open_tests$' --output-on-failure
```

O teste provoca uma reserva SQLite real e constrói um ciclo editorial válido para as chaves estrangeiras, mas inválido para a árvore do editor. Não reproduza essas falhas manualmente em uma obra autoral.

O driver `tests/project_file/test_native_operations.py` foi ampliado para observar a nova etapa com entrada X11 real: continuidade do loop, vínculo anterior, cancelamento antes da restauração, cancelamento desabilitado após publicação e saída pendente. Sua execução precisa de display X11 privado; a situação da prova fica na [validação D6](../validacao/VALIDACAO-P5-D6.md).
