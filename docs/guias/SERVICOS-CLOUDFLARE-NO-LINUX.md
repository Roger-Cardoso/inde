# Comentários pelo INDE em outra instalação Linux

O gerenciador está em **Publicação → Edição e Catálogo do Site → Serviços**. A conexão usa a conta Cloudflare do operador e o cofre do desktop. Cada instalação recebe sua própria credencial de moderação. O Projeto transporta a configuração pública do Site; as credenciais permanecem no computador.

## Candidato para conferência local

O corte de portabilidade de 4 de dezembro de 2026 produziu `build-nativo/distribuicao/INDE-linux-x86_64-servicos-20261204-r2.tar.gz`. A montagem usa Linux Lite 7.8 / Ubuntu 24.04, x86_64, glibc 2.39. O arquivo inclui o aplicativo compilado, o lançador, os recursos, o serviço de comentários e as migrações. Não inclui bibliotecas do sistema, perfis ou credenciais. Não constitui release pública nem comprovação de compatibilidade com outras distribuições.

Extraia a pasta inteira em um destino gravável. Dentro dela, execute:

```sh
./bin/inde --verificar-servicos
```

Esse comando funciona sem abrir uma janela. Ele informa se a configuração OAuth, o módulo de comentários, as quatro migrações, o abridor do navegador e o provedor do cofre estão disponíveis. O resultado é JSON; código de saída zero indica aprovação dessas conferências locais, e código um indica uma pendência. Nenhum login, desbloqueio do cofre, consulta à Cloudflare, leitura de senhas ou gravação de perfil faz parte dessa checagem. Ela não testa internet, o navegador padrão, a autorização da conta ou a capacidade de gravar no cofre bloqueado.

O mesmo diagnóstico está no botão **Verificar ambiente** da aba Serviços. A conexão verifica esses requisitos antes de abrir a autorização no navegador.

Abra o aplicativo com:

```sh
./bin/inde
```

A extração não registra o INDE no menu e não altera o aplicativo padrão de arquivos `.inde`. Os metadados de integração estão incluídos para uma instalação por gerenciador de pacotes. O reconhecimento desses arquivos continua sendo requisito do instalador final.

## Requisitos do desktop

São necessários Python 3 para o lançador, GTKmm 4.8 ou posterior, libsoup 3, libsecret, xdg-utils, um navegador e um cofre compatível com Secret Service. A geração do pacote do Site também utiliza o programa `zip`. A lista das bibliotecas ligadas aos executáveis e o sistema da montagem estão em `BIBLIOTECAS.json`, dentro do candidato. Nenhum desses itens implica instalar Codex, Node, Wrangler ou MCP.

Se a mensagem indicar ausência do cofre, habilite um provedor compatível, como GNOME Keyring ou KWallet com suporte a Secret Service, na sessão gráfica. Se o cofre estiver bloqueado, o desktop poderá pedir seu desbloqueio ao guardar a autorização. O INDE não troca esse armazenamento por senhas em arquivos de texto.

Se o carregador do sistema não conseguir iniciar o executável por falta de uma biblioteca nativa, o diagnóstico interno ainda não poderá rodar. Confira os requisitos do candidato e o erro do carregador; a montagem atual não instala dependências do sistema automaticamente.

## Conectar e retomar

1. Abra ou crie um Projeto de teste e salve um Site com origem HTTPS.
2. Na aba Serviços, use **Verificar ambiente** e depois **Conectar à Cloudflare**. Autorize o INDE no navegador.
3. Para um serviço novo, informe o nome e use **Preparar instalação**. Confira o plano antes de **Confirmar plano**. **Cancelar plano** encerra essa revisão sem iniciar suas etapas remotas.
4. Em outra instalação, abra o Projeto e conecte sua conta novamente. Use **Localizar serviço existente**, confira o destino e prepare a reconexão. A confirmação reaproveita o serviço e cria uma credencial específica para esse computador.
5. Abra a aba Comentários para conectar a moderação. A conexão pública confirmada é salva no Site; gerar e publicar o catálogo continuam sendo ações explícitas.

O cliente OAuth incluído permanece privado aos membros autorizados da conta que o cadastrou. Para distribuição a usuários de outras contas, o responsável ainda precisa preparar o cliente público. Não copie os perfis de validação ou suas referências privadas para contornar essa etapa.

O ensaio do candidato usou HOME, D-Bus e cofre novos no mesmo sistema de montagem. Uma instalação completa em outra máquina, outros sistemas operacionais, o aceite humano e a rodada global continuam pendentes.

## Reproduzir a montagem

No checkout preparado:

```sh
python3 scripts/manutencao/montar-pacote-linux.py \
  --base-linux ubuntu-24.04 \
  --build build-nativo \
  --saida build-nativo/distribuicao/meu-candidato.tar.gz
```

O script exige o alvo `inde_distribution_checks`, monta por `DESTDIR`, inclui manifesto SHA-256 por arquivo e gera recibo do arquivo compactado. A saída deve ser nova. Nenhum registro de desktop ou atualização de caches da sessão pessoal faz parte dessa montagem.
