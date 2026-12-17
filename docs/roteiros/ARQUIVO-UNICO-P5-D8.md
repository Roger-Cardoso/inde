# Experimentar P5-D8 — escrita e Comic no projeto único

Use um projeto fictício novo. O lançador abaixo prepara uma demonstração no
aplicativo normal, com perfil separado, sem registrar associações no desktop:

```sh
bash scripts/demos/Abrir-demo-preparacao-nativa.sh
```

1. Abra **Uma obra transportável**, altere uma frase e use **Ctrl+S**. Confira
   que a operação termina e a escrita volta a ficar disponível.
2. Entre em **Criar → Comic**, use **Exemplo de comic** e altere uma fala.
   Use o **Salvar projeto / Ctrl+S** para confirmar o conjunto no `.inde`.
3. Volte à Escrita e depois ao Comic. Confira seus conteúdos. Encerre o
   aplicativo e reabra o arquivo indicado pelo lançador para conferir ambos.
4. Consulte o histórico do arquivo. Retomar um estado deve criar uma nova
   revisão preservando os estados posteriores; faça isso apenas no exemplo.

O botão local **Salvar comic** confirma o livro na área privada. A confirmação
do projeto reúne o trabalho privado no arquivo externo. A prova automatizada
exercita cancelamento e interrupção deliberada entre essas duas fronteiras;
não é necessário reproduzir interrupções manualmente nem usar uma obra real.

Para reproduzir os percursos automatizados depois de compilar o aplicativo e
os testes nativos, com Xvfb, xfwm4, xdotool, xclip e D-Bus disponíveis:

```sh
python3 tests/project_file/run_graphical_50.py /tmp/inde-p5-d8-cinquenta-novo
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  python3 tests/project_file/test_native_comic_session.py /tmp/inde-p5-d8-comic-novo
```

Os destinos precisam estar ausentes. Não recompile o programa enquanto os
percursos estiverem rodando. Logs, checkpoints e o resultado final permitem
distinguir caso aprovado, falha e caso ainda não executado. Consulte os
resultados efetivos e limites na [validação D8](../validacao/VALIDACAO-P5-D8.md).
