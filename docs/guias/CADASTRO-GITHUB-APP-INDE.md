# Cadastro do aplicativo GitHub do INDE

O INDE usará uma GitHub App com autorização por código de dispositivo. Cada computador recebe e guarda sua própria sessão no cofre do desktop. O aplicativo distribuído inclui apenas o Client ID público e o slug da aplicação; não inclui Client Secret, chave privada ou credenciais do autor.

## Registro inicial pelo responsável

1. Abra [Settings → Developer settings → GitHub Apps → New GitHub App](https://github.com/settings/apps/new).
2. Escolha um nome disponível, por exemplo **INDE — Publicação de Sites**. Em **Homepage URL**, use `https://github.com/Roger-Cardoso/inde`.
3. Caso o formulário solicite uma callback URL, use `http://127.0.0.1:18392/callback`. O fluxo de dispositivo não usa essa callback.
4. Mantenha a expiração de tokens de usuário habilitada e habilite **Enable Device Flow**. A autorização ocorre em `https://github.com/login/device`.
5. Desabilite **Active** em Webhook. Este gerenciador local não recebe webhooks.
6. Em Repository permissions, escolha **Contents: Read and write**, **Workflows: Read and write**, **Actions: Read-only** e **Pages: Read and write**. Metadata fica em leitura. Contents permite enviar o Site; Workflows permite preparar o workflow de implantação; Actions permite acompanhar a execução; Pages permite conferir a configuração de implantação.
7. Para a primeira validação privada, selecione **Only on this account** e crie a aplicação.
8. Copie somente **Client ID** e o **slug** da aplicação, visível na URL pública de sua página. O Client ID é diferente do App ID numérico. Não é necessário gerar uma chave privada nem enviar um Client Secret.
9. Em **Install App**, instale na conta e selecione explicitamente os repositórios que poderão receber o Site. Para o ensaio, use um repositório exclusivo de teste. Não é necessário autorizar todos os repositórios.

A configuração pública do distribuível fica em `recursos/servicos/github-app.json`. Alterar esse arquivo não autentica uma sessão: o INDE ainda precisa percorrer a autorização de dispositivo no computador de uso.

A habilitação inicial de GitHub Pages usa **Settings → Pages → Source → GitHub Actions** no repositório. O INDE oferece a comparação e o envio do Site e do workflow. A criação/alteração dessa configuração administrativa pela API exigiria também Administration: write; essa permissão mais ampla não faz parte deste cadastro. O repositório deve ter um primeiro commit e uma branch para receber o envio. Apagar todos os arquivos de uma branch existente é aceito: o histórico continua sendo usado, sem precisar adicionar um README.

Fontes: [device flow para GitHub Apps](https://docs.github.com/en/apps/creating-github-apps/authenticating-with-a-github-app/generating-a-user-access-token-for-a-github-app#using-the-device-flow-to-generate-a-user-access-token), [renovação de tokens emitidos por device flow](https://docs.github.com/en/apps/creating-github-apps/authenticating-with-a-github-app/refreshing-user-access-tokens#refreshing-a-user-access-token-with-a-refresh-token).
