# Segurança e compatibilidade Linux — 17/12/2026

Status: implementação na branch `fix/linux-portability-safety`; matriz externa em andamento. Este registro distingue os resultados já obtidos dos critérios ainda em execução. Não constitui certificação de ausência de falhas em qualquer dispositivo.

## Correções

- Editor: as superfícies ocultas de saída e rascunho deixaram de aumentar os mínimos de largura e altura da superfície ativa. A Composição conserva seus instrumentos. A reprodução local com fonte Sans 12, antes com altura de 717 em uma janela de 700, passou a respeitar 960 × 700.
- Navegação: o botão Retomar aparece antes da lista do menu, ficando acessível com fonte maior. A ordem das oito áreas continua a mesma.
- Recursos e fontes: escrita por descritores de diretórios, sem seguir links em pastas intermediárias; arquivo temporário exclusivo, validação antes de substituir, fsync e limpeza em falha. A regressão reproduziu a criação indevida de uma subpasta externa pelo restaurador anterior e confirmou a recusa da versão corrigida.
- Preparação no Debian: extração segura sem depender de `TarFile.extractall(filter=...)`, indisponível na versão Python encontrada na imagem Debian 12. Links e arquivos especiais no arquivo de fontes são recusados antes de extrair.
- Limites: tamanho máximo de download, limites de extração e verificação de espaço disponível antes de gravar recursos. Falhas de checksum e de gravação antes da promoção preservam o arquivo anterior.
- ABI: o executável publicado da alpha.1 exige CXXABI_1.3.15. O montador agora exige uma base explícita e recusa requisitos acima dela. A recompilação local com GCC 13 passou: GLIBC 2.38, GLIBCXX 3.4.32 e CXXABI 1.3.13 no executável principal. A mudança evita exigir a biblioteca C++ mais recente apenas por causa do compilador usado no computador de desenvolvimento.
- ICU: o Debian 12 fornece ICU 72 e a fundação requer ICU 74. O CI prepara ICU 74.2 em um prefixo privado, a partir da origem oficial com SHA-512 fixado. São instaladas apenas três bibliotecas, sua licença e a identificação da origem. As ferramentas da ICU não são incluídas. A biblioteca do sistema e as guardas de revisão dos calendários são preservadas. O ambiente de biblioteca privada é retirado ao abrir o navegador externo.

## Evidência local obtida

| Verificação | Resultado observado |
| --- | --- |
| Núcleo Release existente | 97/101 na execução inicial; quatro casos dependentes de display/socket passaram em nova execução fora da restrição de sockets do invólucro. O teste de instalação completa não integrou esta rodada local por exigir mais espaço. |
| Armazenamento Debug com ASan, UBSan e LeakSanitizer | 5/5 em disco; 5/5 novamente em tmpfs, sem rede e com o host somente para leitura. |
| Navegação nativa offline | 35 verificações, incluindo F2, clique da roda, seleção, encerramento/reabertura e isolamento entre projetos. |
| Estrutura nativa offline | 107 verificações, incluindo páginas, quatro abas do editor, janela compacta, instrumentos internos e retorno pelo mouse. |
| Fonte maior | 32 verificações em 960 × 700, com Sans 12. |
| Restauração de recursos | 14 testes: caminhos, links, integridade, preservação do anterior, falha de gravação, espaço insuficiente, limites de download/extração e recusa de FIFO sem bloqueio. |
| Extração de fontes | 5 testes e restauração independente das duas fontes fixadas, com 641 e 758 arquivos conferidos. |
| Verificação de ABI | 4 testes, incluindo recusa da ABI mais recente e comparação numérica de versões. |
| Ambiente e importação | 18/18, incluindo isolamento da ICU privada e reabertura da prévia na mesma porta. O caso de prévia foi executado fora do invólucro que bloqueia sockets locais. |
| Demonstração da revisão Linux | Abertura pelo novo atalho, executável conferido em `/proc`, encerramento limpo e verificação SQLite de integridade/FKs no projeto fictício. |

Os testes gráficos confinados usaram namespace de rede separado, diretório pessoal oculto, `/dev` restrito e o host somente para leitura. As gravações permitidas ficaram em `/tmp` temporário e na pasta de evidências. O rastreamento completo não registrou chamadas `connect` de IPv4/IPv6. Isso descreve o ambiente do ensaio; a distribuição nativa normal não passa automaticamente a executar nessa sandbox.

Evidência bruta local: `entregas/Implementacao-e-Reparo-IR01/seguranca-linux/`, incluindo logs completos, resultados JSON, capturas, relatório de ABI e rastreamento compactado. O invólucro padrão impediu inicialmente display, sockets locais e LeakSanitizer; esses resultados foram conservados e os casos foram executados novamente no ambiente apropriado.

A navegação e estrutura confinadas da revisão GCC 13 exercitaram exatamente o ELF de SHA-256 `fe07b95294698bcc7c6aeb90fe0e7b16837c38fc4c6699c6332c96ecef5e3cc2`, conservado em `seguranca-linux/binario-gcc13/`. O ensaio está em `offline-gcc13/`; a abertura da demonstração está em `demo-smoke/`. A checagem adicional de compilação de 59 unidades próprias de testes com GCC 13 passou, mas não é apresentada como execução desses testes.

## Matriz externa e pacote

O workflow `Build and test INDE` utiliza Ubuntu 24.04 x86_64, Ubuntu 24.04 ARM64 e Debian 12 x86_64 em ambientes limpos. Os testes são executados por usuário sem privilégio administrativo, com HOME e XDG privados e dados sintéticos. A instalação usa prefixo temporário/DESTDIR; não registra o aplicativo na sessão pessoal nem modifica associações de arquivos do host.

A sequência inclui compilação, ABI, CTest, modelos offline, recusas de extração, sanitizers, navegação e geometria. Depois monta o candidato, extrai em outra localização, retira o caminho de bibliotecas do build e repete os percursos pelo lançador instalado. Os pacotes só são publicados como artefatos do workflow se todas as etapas daquela plataforma passarem. Nenhuma tag, executável ou asset da release 0.3.0-alpha.1 é substituído por este workflow.

A execução [50103790035](https://github.com/Roger-Cardoso/inde/actions/runs/50103790035) falhou antes dos testes: o build padrão omitia os alvos da base `EXCLUDE_FROM_ALL`, e o GCC 12 recusava uma concatenação temporária na geração de atributos HTML. O script passou a construir explicitamente `inde-base/all`, preservando a exclusão das regras de instalação da base; os atributos passaram a ser montados por acréscimos à string, conservando o escape. A execução [50189362331](https://github.com/Roger-Cardoso/inde/actions/runs/50189362331), commit `042e6a6`, verifica essas correções nos três ambientes. Resultado ainda em acompanhamento.

Para experimentar a revisão local, abra `scripts/demos/Abrir-demo-seguranca-linux.sh`. O lançador usa exclusivamente os modelos fictícios em `entregas/Implementacao-e-Reparo-IR01/demonstracao/` e um perfil separado em `testes-linux/`. O [roteiro IR-01](../roteiros/IMPLEMENTACAO-E-REPARO-IR01.md) orienta a consulta de personagem e retorno à escrita. O ensaio automatizado não substitui o aceite humano.

## Limites e uso

- Os resultados dos containers verificam distribuição, dependências e arquitetura, sem reproduzir todos os drivers, GPUs, teclados, métodos de entrada, impressoras ou condições de energia dos dispositivos físicos.
- O pacote deve ser escolhido por distribuição/base e arquitetura. A inspeção de GLIBC/GLIBCXX/CXXABI não substitui as dependências GTK, ICU e demais bibliotecas declaradas em BIBLIOTECAS.json.
- A guarda de revisão dos calendários ICU permanece ativa: uma divergência de regras deve ser tratada explicitamente e não reinterpretada silenciosamente.
- O teste humano prolongado em outra máquina continua necessário. Não houve teste destrutivo em discos, alteração de firmware, serviços do sistema ou configuração global do computador do usuário.
- Os achados históricos de desempenho (R07), cobertura lexical (R16) e tradução integral da composição para DOCX/EPUB têm escopo próprio; esta rodada não os declara concluídos.

## Referências técnicas consultadas

- [Política de ABI da libstdc++](https://gcc.gnu.org/onlinedocs/libstdc++/manual/abi.html).
- [Orientações de segurança SQLite](https://www.sqlite.org/security.html): a abertura e o transporte do formato .inde já configuram modo defensivo, trusted_schema desabilitado, limites, transações e verificações de integridade; esses mecanismos foram preservados e exercitados pelos testes.
- [Origem oficial da ICU 74.2](https://github.com/unicode-org/icu/releases/tag/release-74-2).
- [Aviso Ubuntu USN-9584-1](https://ubuntu.com/security/notices/USN-9584-1) e [CVE-2025-5222](https://ubuntu.com/security/CVE-2025-5222): referem-se à ferramenta genrb, que não integra o runtime distribuído pelo INDE. A revisão desses avisos não equivale a uma certificação de todas as dependências ou de futuras vulnerabilidades.
