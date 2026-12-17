# Gerenciador de serviços: candidato Linux fora do checkout

Continuação pontual da [primeira entrega](VALIDACAO-SERVICOS-CLOUDFLARE-2026-12-04.md), em 4 de dezembro de 2026. Checkout `obj01-audit`, branch `feature/inde-p5-single-file`, base `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`. Alterações anteriores preservadas. A rodada global permanece adiada.

## Resultado

O aplicativo passou pela montagem e extração de um candidato relocável, execução do diagnóstico real sem display e abertura gráfica a partir de HOME novo e D-Bus privado. O processo do aplicativo usou PATH contendo somente `python3`, `xdg-open` e `zip`, sem Codex, MCP, Node ou Wrangler. O INDE instalado gerou um catálogo fictício com duas Obras, retornou à sessão do editor preservando Documento, buffer, seleção e banco autoral e reabriu a publicação salva.

O teste foi feito no mesmo sistema Linux da montagem. Não constitui instalação de sistema operacional do zero, teste em outra máquina ou certificação de outras distribuições.

## Alterações

- Botão **Verificar ambiente** na aba Serviços, compartilhando a implementação do diagnóstico.
- `inde --verificar-servicos` no executável real, antes da inicialização GTK, com resultado JSON e saída zero/um.
- Verificação do Client ID público, módulo do Worker, quatro migrações, `xdg-open`, libsecret e provedor Secret Service ativo ou ativável. A consulta ao registro D-Bus não inicia o provedor, não desbloqueia cofre e não consulta chaves.
- O login verifica esses requisitos antes de abrir o navegador. O diagnóstico pelo lançador instalado não cria perfil.
- Montador `scripts/manutencao/montar-pacote-linux.py`: exige `inde_distribution_checks`, instala por `DESTDIR`, cria manifesto por arquivo, declara bibliotecas e requisitos e gera arquivo e recibo. Não registra o desktop pessoal.
- Teste de instalação existente ampliado para executar o binário real antes da sonda de encaminhamento. Detecta cofre ausente e pacote instalado incompleto.
- Novo ensaio `check_installed_services.py` valida o arquivo extraído em caminho com espaços, com HOME/cofre/barramento novos e PATH restrito.

A verificação local não testa internet, navegador padrão, permissões da conta Cloudflare ou gravação em cofre bloqueado. A geração do Site usa `zip`, que está declarado nos requisitos do candidato; esse programa não faz parte dos requisitos do gerenciador para instalar ou reconectar comentários.

## Candidato entregue

- Arquivo: `build-nativo/distribuicao/INDE-linux-x86_64-servicos-20261204-r2.tar.gz`.
- SHA-256: `0ba26cacb2e846c90fd982dcefdb39ced7dc0ddb50d4067da978f39fce978e66`.
- Manifesto interno: 143 arquivos, além do próprio `MANIFESTO.json`.
- Base: Linux Lite 7.8 / Ubuntu 24.04, x86_64, glibc 2.39.
- Bibliotecas do sistema não embutidas. Requer os itens listados em `BIBLIOTECAS.json`, Python 3, libsecret, xdg-utils, `zip` para geração do Site e desktop com Secret Service.
- Credenciais, perfis e Projetos autorais não incluídos. O cliente OAuth continua privado.

O arquivo inicial sem sufixo `r2` foi substituído como referência de entrega porque sua declaração de requisitos não incluía `zip`. Ele foi preservado como tentativa anterior, sem promoção a candidato final.

## Conferências

| Percurso | Resultado | Evidência |
| --- | --- | --- |
| Compilação Release e gate desktop/instalação | Passou; dois testes CTest pontuais | `portabilidade-pacote-final.log` |
| Diagnóstico do binário instalado, sem display ou barramento pessoal | Passou; ausência de cofre detectada, sem criar perfil | teste `inde_project_file_install_tests` |
| Login com cofre indisponível e PATH vazio | Recusado antes de solicitar o navegador, sem criar perfil | `portabilidade-preflight.json` |
| Integridade do pacote extraído | 143 hashes conferidos | `portabilidade-extraido-r2/resultado.json` |
| Secret Service ausente/presente em barramento privado | Detectados, sem desbloquear ou ler credenciais | `sem-cofre.json`, `ambiente-pronto.json` |
| Migração removida da extração descartável | Pacote incompleto recusado | `pacote-incompleto.json` |
| Aplicativo instalado, geração e retorno | Passou no binário real | `aplicativo-instalado.log`, `catalogo-instalado.png` |
| Novo botão, autorização fictícia, cancelamento, confirmação e moderação | Passou, com fechamento normal | `portabilidade-gtk/resultado.json` |
| Gerenciador com PATH vazio e Worker/SQLite reais | Instalação, reconexão, revogação, legado e restauração do backup passaram | `portabilidade-native/resultado.json` |

As evidências estão em `evidencias-servicos-cloudflare-2026-12-04/`. O manifesto complementar `manifesto-portabilidade.json` registra os artefatos deste corte. O manifesto da primeira entrega permanece histórico; mudanças deste corte alteram hashes de fontes e binários daquela entrega.

## Tentativas e preservação

O primeiro comando sem display revelou que a edição do overlay gerado de `main.cpp` era substituída na configuração CMake. A alteração foi movida para o gerador `integrar_gtk.py`; a recompilação e o teste instalado passaram. Não houve alteração da base congelada.

No primeiro ensaio da extração, o ambiente limpo não encaminhava `XAUTHORITY` do Xvfb. O roteiro foi corrigido para usar somente a autorização do display de teste. O segundo ensaio detectou a dependência `zip` no gerador de Site; o requisito foi declarado e o candidato `r2` passou com PATH restrito. Essas tentativas não contam como passes gráficos.

Este corte não acessou a Cloudflare, não renovou OAuth, não alterou os recursos reais de teste ou de Literatura e não publicou catálogo. Não houve instalação no desktop pessoal, associação de arquivo, commit ou publicação do aplicativo. Os recursos reais e o estado observado no corte anterior continuam registrados no checkpoint; não foram reconferidos remotamente nesta continuação.

Uso: [guia para outra instalação Linux](../guias/SERVICOS-CLOUDFLARE-NO-LINUX.md).
