# Recuperação da atualização do site em Literature — 2026-12-06

O site público foi atualizado para **A luz de volta**, com novel semântica e comic. A implantação recuperada é [INDE Pages 47662559855](https://github.com/Roger-Cardoso/Literature/actions/runs/47662559855), concluída com sucesso. O catálogo e os dois leitores foram conferidos no endereço público `https://literatura.roger.cardoso.nom.br/`.

## Diagnóstico da implantação

O envio original criou o commit `e0fc9eeffc5a06cdf2d67a87ec0c4b1fdeff39dd`. Na [execução 47660314321](https://github.com/Roger-Cardoso/Literature/actions/runs/47660314321), checkout, configuração do Pages e upload passaram. A etapa `actions/deploy-pages@v4` criou a implantação, mas o Pages retornou `Deployment failed, try again later.`. Esse registro não detalha o motivo interno da primeira falha. Portanto, não foi atribuída uma causa específica a ela.

A repetição do job revelou um defeito adicional reproduzível: o upload criou outro artefato `github-pages` para a mesma execução e `deploy-pages` recusou a ambiguidade, com `Multiple artifacts named "github-pages" ... Artifact count is 2.`. O gerador do INDE agora usa `github-pages-${{ github.run_id }}-${{ github.run_attempt }}` tanto no upload quanto no deploy.

A correção remota alterou somente `.github/workflows/inde-pages.yml`, no commit `83d2938a996c38028bfd54df5ee3cba41a4b03ca`. A árvore inteira de `publicado/` conservou o SHA `cbde527181f529a69913d7e765bf4c2f21c1b63e`. Foi implantado exatamente o conteúdo que o usuário já havia enviado. Não houve nova seleção editorial, limpeza de arquivos fora da publicação, alteração de DNS ou mudança na configuração do Pages.

O Pages já estava em `build_type=workflow`, com certificado aprovado e domínio `literatura.roger.cardoso.nom.br`. O `CNAME` do pacote contém `www.literatura.roger.cardoso.nom.br`, endereço que não resolveu na conferência. Essa diferença não foi tratada como causa da primeira falha: conforme a [documentação do GitHub](https://docs.github.com/en/pages/configuring-a-custom-domain-for-your-github-pages-site/troubleshooting-custom-domains-and-github-pages), workflows próprios não usam esse arquivo para configurar o domínio. Para novas preparações, a origem do Site deve refletir o endereço efetivamente escolhido no Pages.

## Consulta nativa no INDE

- A consulta distingue publicação concluída, fila, espera, andamento, cancelamento, prazo excedido e falha.
- Em uma falha, explica que o envio foi recebido pelo repositório, mas a atualização na web não foi confirmada e o site anterior pode permanecer no ar. Mostra as tarefas e etapas com falha e o link do registro.
- A consulta conserva o resultado principal se a API de detalhes das tarefas estiver indisponível.
- A seleção usa a execução mais nova e, dentro dela, a tentativa mais nova. Uma execução antiga com mais tentativas não substitui a mais recente.
- Quando uma correção de workflow implanta o mesmo conteúdo a partir de outro commit, a consulta compara a árvore Git completa de `publicado/` antes de associar a nova execução ao recibo. Não deduz equivalência só pelo manifesto e não altera o recibo nem o repositório.
- A consulta real com o recibo original reconheceu a implantação recuperada e mostrou `Site publicado: implantação concluída com sucesso.`.

## Conferência do serviço público

Seis verificações HTTP confirmaram catálogo novo, página da Obra, capítulo e comic com resposta 200; `/obra-1/` e `/biblioteca/obra-1/` retornaram 404. O catálogo contém apenas a Obra nova, com uma novel de 84 palavras e uma comic de três quadros. Os headers mostraram resposta do GitHub, cache de até 600 segundos e conteúdo atualizado em 2026-12-06 às 11:43, horário da Bahia.

Oito percursos passaram em Chrome separado contra o endereço público, sem desativar TLS:

1. Biblioteca com uma mesma Obra oferecendo Novel + Comic.
2. Abertura do capítulo e presença das oito marcações semânticas.
3. Auxílios para interlocutores, pensamento e resposta.
4. Ficha do Farol da Enseada e retorno da relação à fala correspondente.
5. Comic com três quadros, imagens carregadas e balões.
6. Leitura quadro a quadro e transcrição.
7. Retorno da comic à novel e à página da Obra.
8. Ausência de exceções da página e de recursos de leitura indisponíveis; o favicon implícito não integra esse contrato.

## Conferência da interface GTK

A primeira passagem focal encontrou os botões de confirmação abaixo da tela após expandir a comparação de arquivos. A confirmação foi colocada acima do formulário, com os botões lado a lado. A nova passagem em Xvfb 1440×1080 passou: conectar conta fictícia, vincular destino, preparar, comparar, abrir e cancelar a confirmação, confirmar o envio, consultar sucesso, desconectar e reabrir o Projeto com o destino preservado. O cancelamento foi conferido pela retirada efetiva do controle e pela ausência de alterações remotas. Nenhum Gtk-CRITICAL foi registrado na passagem corrigida com `G_DEBUG=fatal-criticals`.

## Validação e artefatos

- Build de `inde_web_bridge`, `inde_github_probe`, `inde_github_studio` e `inde-especial` concluído.
- `inde_github_native_tests`: onze casos aprovados, 68,19 segundos. Cobrem os estados de implantação, falha ao buscar detalhes, isolamento de artefatos por tentativa e recuperação por conteúdo idêntico; outra árvore pública não pode ser confundida com o recibo original.
- O teste focal de nomes dos artefatos foi repetido depois de retirar uma dependência de teste desnecessária: aprovado em 6,70 segundos.
- O atalho de desktop local aponta para `Abrir-INDE-especial.sh` deste checkout, cujos binários foram atualizados. Os arquivos `.tar.gz` anteriores não foram substituídos nem reapresentados como novos.
- O arquivo de demonstração `A luz de volta.inde` conservou seu SHA-256 `5a27f84463522a76a0185f9344bd3ecec01e8a6cc7027cdb8d576ef7d41c54cd`.

SHA-256 dos binários atuais:

```text
29198527c01c7611c0a48d7c36a0d90e963ec483a7575e7d87dd94247fe23f95  inde-especial
e0cf13e08ced394279a66aeca6a727eb017a7a73dcf44a899554210ab69ec5e4  inde_web_bridge
```

Evidências em [evidencias-pages-atualizacao-2026-12-06](evidencias-pages-atualizacao-2026-12-06/): `resultado-remoto.json`, workflows antes/depois, erros sanitizados, configuração do Pages, `consulta-nativa-real.txt`, `web-verificacao.json`, `web-browser/conferencia-browser.json`, screenshots e `gtk-corrigido/checkpoints.json`. Perfis e provedores fictícios permanecem privados e não fazem parte da distribuição.

A rodada global continua adiada. Esta entrega é a recuperação real do site e uma validação focal da publicação; não constitui uma nova release pública do aplicativo. As demais alterações pré-existentes do checkout foram preservadas.
