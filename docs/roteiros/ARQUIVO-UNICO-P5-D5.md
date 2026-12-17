# Experimentar P5-D5 — contexto e manifesto

Este roteiro não instala nem registra o aplicativo. Use somente projetos fictícios novos.

O demonstrador anterior continua usando o ciclo atualizado:

```sh
sh scripts/demos/Abrir-demo-preparacao-nativa.sh
```

Escrever no Documento, alternar a tarefa quando apropriado e usar Salvar/Ctrl+S. O ciclo passa pela etapa de contexto/manifesto antes de confirmar Comic, objetos e arquivo. Cancelar essa etapa conserva o `.inde` anterior; preferências e dados privados que já tenham sido gravados não são desfeitos.

Fechar ou trocar o projeto continua passando pelo coordenador. A saída fica pendente enquanto a operação termina. Uma falha autoral na preparação mantém o editor aberto para nova tentativa. Um aviso de contexto não salvo, sozinho, é uma falha auxiliar e não significa que o conteúdo do arquivo deixou de ser confirmado.

As verificações nativas, sem display, podem ser executadas por:

```sh
cmake --build build-nativo --target inde_project_file_metadata_tests --parallel 1
ctest --test-dir build-nativo -R '^inde_project_file_metadata_tests$' --output-on-failure
```

O teste cria suas próprias reservas SQLite e de preferências, projetos e perfis; não faça essas simulações manualmente em uma obra autoral. Ele também exercita a fronteira parcial JSON/SQLite e a publicação posterior em um `.inde` reaberto.

O driver gráfico `tests/project_file/test_native_preparation.py`, quando executado com display X11 privado, inclui a fase de metadados, responsividade e cancelamento com teclado/mouse reais. A disponibilidade e os resultados dessa prova são registrados na [validação D5](../validacao/VALIDACAO-P5-D5.md).
