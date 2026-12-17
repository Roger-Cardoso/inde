# Experimentar P5-D9 — salvar somente em arquivo único

Na cópia preparada:

```sh
sh Abrir-INDE-especial.sh
```

O INDE abre a tela inicial. Use somente projetos fictícios para a avaliação.

1. **Novo / Ctrl+N:** escolha um caminho novo terminado em `.inde`. O resultado
   deve ser um arquivo regular. Crie uma Obra/Documento, escreva e use Ctrl+S.
2. **Abrir / Ctrl+O:** escolha o arquivo salvo. Confira o conteúdo. O seletor
   não deve oferecer a antiga abertura de uma pasta como área de edição.
3. **Salvar cópia / Ctrl+Shift+S:** escolha levar o histórico ou continuar em
   cópia do estado atual. As duas opções produzem arquivos únicos e preservam
   o arquivo anterior.
4. **Importar projeto antigo em pasta… / Ctrl+Alt+I:** use uma cópia fictícia
   fechada da base nativa schema 37. Escolha um arquivo novo fora da pasta.
   Ao concluir, confira o arquivo e a pasta original preservada. Cancelar deve
   manter o projeto anteriormente aberto. Edições antigas ainda incompatíveis
   são recusadas; não tente normalizá-las manualmente numa obra autoral.
5. **Áreas de recuperação… / Ctrl+Alt+R:** consulte a área atual e as áreas
   anteriores preservadas. Quando uma anterior regular estiver disponível,
   **Importar esta recuperação…** pede outro arquivo novo. O processo conserva
   a área; não há botão de apagar ou coleta automática.
6. Encerre e reabra um arquivo importado. Confira texto, objetos e recursos.

O lançador da demonstração também usa o arquivo real:

```sh
bash scripts/demos/Abrir-demo-arquivo-unico.sh
```

Os testes reproduzíveis usam áreas novas, tela virtual, teclado/mouse e nenhum
projeto autoral. Compile antes e não recompile enquanto as provas gráficas
estiverem abrindo processos:

```sh
ctest --test-dir build-nativo -R '^inde_project_file_import_tests$' --output-on-failure
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  python3 tests/project_file/test_native_file_only.py /tmp/inde-p5-file-only-novo
```

Consulte os resultados efetivos na [validação D9](../validacao/VALIDACAO-P5-D9.md).
