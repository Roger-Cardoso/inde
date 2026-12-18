# Testar o candidato de compatibilidade Linux

Este guia acompanha a [rodada de reparos de 17/12/2026](../validacao/SEGURANCA-E-COMPATIBILIDADE-LINUX-2026-12-17.md). Trata do aplicativo nativo Linux. A [direção de executável único e interface no navegador](../arquitetura/DIRECAO-PORTATIL-WEB-E-BACKUP.md) é um plano futuro separado.

## Escolher o pacote

Os candidatos do workflow são separados por base e arquitetura: Ubuntu 24.04 x86_64, Ubuntu 24.04 aarch64/ARM64 e Debian 12 x86_64. Consulte `/etc/os-release` e `uname -m` para identificar a máquina. A validação em container cobre o ambiente de bibliotecas da distribuição sobre o kernel do runner, não todos os dispositivos físicos. Não use a inspeção de ABI como garantia de compatibilidade com qualquer distribuição anterior.

O candidato Debian inclui ICU 74.2 em `lib/inde`, privada ao aplicativo, pois a ICU do Debian 12 é anterior à exigida pelo núcleo. O lançador prepara esse caminho sem substituir a ICU do sistema. Cada pacote registra a base e as dependências em `BIBLIOTECAS.json` e os hashes dos arquivos em `MANIFESTO.json`.

O fluxo completo ainda depende de Python 3, GTKmm 4.8+, libsoup 3, libsecret, xdg-utils, zip e das bibliotecas indicadas no pacote. Conexões de publicação usam o cofre Secret Service e exigem autorização por computador. Uma falha de cofre impede essas conexões; não exige conexão à nuvem para escrever offline. O candidato atual não é autossuficiente como o executável único proposto.

## Abrir sem instalação global

1. Obtenha o artefato da plataforma aprovada na execução de CI indicada na validação. Um job que falhou não disponibiliza candidato aprovado.
2. Confira o SHA-256 do `.tar.gz` com o recibo JSON que acompanha o artefato. Extraia em uma pasta nova, do usuário, mantendo a pasta inteira. Não sobreponha a release anterior.
3. Abra um terminal na pasta extraída. Use `./bin/inde --verificar-servicos` para receber o diagnóstico local. Essa conferência não inicia OAuth, não lê/escreve credenciais e não contata o serviço remoto. Um cofre indisponível deve aparecer no diagnóstico.
4. Abra `./Abrir-INDE-Implementacao-e-Reparo` para experimentar dados fictícios. O lançador cria cópias e perfil próprios em `testes/`, retomando-os na próxima abertura. `--nova` cria outro ensaio; `--outro-projeto` abre o segundo projeto fictício.
5. Para abrir um projeto escolhido por você, use `./bin/inde /caminho/Projeto.inde`. Faça primeiro o percurso de demonstração; o lançador de demonstração não seleciona projetos autorais.

A extração e o uso pelo lançador não exigem `sudo`, não registram associações de arquivos e não instalam bibliotecas em `/usr`. Integração permanente ao desktop é uma operação distinta. O programa grava o trabalho e a recuperação nos locais escolhidos e no perfil; mantenha espaço livre para essas gravações.

## Percurso de conferência

Siga o [roteiro IR-01](../roteiros/IMPLEMENTACAO-E-REPARO-IR01.md). Confira especialmente:

1. F2 → 3 → 1; abra **A ponte**. Selecione parte de uma frase.
2. Abra o menu por F2 ou clique da roda. Use 2 → 2, consulte **Lia** e pressione Enter.
3. F2 → 0; confira texto, seleção, foco e rolagem de origem.
4. Alterne as quatro abas do editor e os instrumentos locais; experimente também uma janela de 960 × 700 e a fonte que você usa.
5. Salve com Ctrl+S, encerre e reabra. Confira a retomada e depois abra o segundo projeto para verificar que os contextos permanecem separados.
6. Desconecte a rede e confira escrita, previsões, dicionário, entidades, tempo e mapas já incluídos. Publicação remota exige rede por sua própria natureza.

Registre distribuição, arquitetura, ambiente gráfico, escala/fonte, método de entrada, passo exato e resultado esperado/obtido quando houver falha. Os testes automatizados não substituem essa avaliação humana nem permitem prometer ausência de falhas em qualquer hardware. Não há necessidade de testar quedas de energia ou remover um pendrive durante uma gravação com dados autorais.
