# Correção dos diálogos GTK — CSV e acervo real

Em 3 de dezembro de 2026, a origem do `Gtk-CRITICAL` observado na [conferência anterior](VALIDACAO-ATLAS-DINAMICA-GTK-2026-12-03.md) foi isolada, corrigida e reconferida no display `:0`, com cópias de projeto fictício e perfil separado. A regressão final terminou normalmente sob GDB e `G_DEBUG=fatal-criticals`, sem mensagens `CRITICAL`, `WARNING`, sinal fatal ou aviso de diálogo sem janela pai.

**A rodada global continua adiada.** O resultado fecha esta pendência técnica no percurso testado; o aceite humano e a avaliação global permanecem separados.

## Origem isolada

O caso mínimo “abrir dinâmica, exportar CSV, fechar” não reproduziu o problema. A sequência que inclui edição do cenário, consulta, descarte e adição/retirada de regime reproduziu o erro ao fechar a dinâmica. A mesma sequência também produziu a pilha fatal **sem abrir o seletor CSV**.

As pilhas estão em:

- [Sequência completa com exportação](evidencias-dialogos-gtk-2026-12-03/baseline-completa/gdb.log).
- [Sequência completa sem exportação](evidencias-dialogos-gtk-2026-12-03/baseline-completa-sem-exportar/gdb.log).

O caminho da thread principal passa por `GrowthPanel::~GrowthPanel`, liberação de um `Gtk::Box`, descarte/remoção de páginas do notebook, troca da página, tentativa de mover o foco para a nova página e `gtk_window_get_focus`. O painel já havia sido retirado da janela pelo overlay. O notebook conservava o indicador de foco dentro de uma página e tentava usá-lo durante a desmontagem, quando as páginas já não tinham janela raiz.

A leitura dos símbolos e da desmontagem do GTK instalado foi cruzada com o [código oficial de GtkNotebook no GTK 4.14.5](https://github.com/GNOME/gtk/blob/4.14.5/gtk/gtknotebook.c#L5023): a troca de página conserva o indicador interno quando não encontra foco na raiz e usa esse indicador para decidir se deve mover o foco. O setter de filho focado permite limpar esse estado. O GTK local é 4.14.5; gtkmm é 4.10.0.

A associação temporal anterior com CSV foi, portanto, esclarecida: a exportação havia terminado; o problema era disparado pelo fechamento/destruição do formulário depois do uso das páginas. Não foi necessário alterar a geração do CSV nem o formato do cenário.

## Alteração implementada

- Em [attribute_growth_ui.cpp](../../cpp/attribute_growth_ui.cpp), o destrutor de `GrowthPanel` limpa o filho focado do notebook e retira suas páginas explicitamente, enquanto todos os controles C++ ainda estão vivos. Isso impede que o descarte posterior tente transferir foco entre páginas sem raiz.
- O seletor CSV já recebia a janela do INDE como pai e já era modal. Sua resposta agora agenda a devolução do foco ao botão Exportar CSV, tanto na confirmação quanto no cancelamento. A tarefa é vinculada ao tempo de vida do painel e só atua se o botão continua mapeado e disponível.
- Em [earth_reference.cpp](../../cpp/cartography/earth_reference.cpp), o seletor de acervo recebe a janela raiz do INDE como pai e é modal. A resposta é vinculada ao tempo de vida do workspace e devolve o foco ao botão Localizar acervo real. Sem janela raiz, o seletor não é aberto.
- Em [object_usage_probe.cpp](../../cpp/object_usage_probe.cpp), o observador registra o caminho do foco e, para os seletores nativos visíveis, título, modalidade e janela pai. Essa observação só atua no modo de teste existente. Não executa os handlers de seleção nem força o foco de volta para aprovar a verificação.

Uma tentativa intermediária de resolver apenas pela ordem dos membros não eliminou o problema e não faz parte da solução final. A correção usa a limpeza explícita do estado de foco e das páginas.

## Reconferência no display real

O [driver pontual](../../tests/project_file/check_dialog_focus.py) opera teclado e mouse X11, lê o observador, captura as janelas e verifica a janela ativa. A execução final foi feita com o INDE maximizado em 1920 × 1080, backend X11, renderizador Cairo, projeto sintético copiado e diretórios XDG exclusivos. Os comandos gráficos tiveram aprovação pontual para execução fora do sandbox.

| Percurso | Verificação | Resultado |
| --- | --- | --- |
| CSV: abrir | Seletor visível, modal e com janela pai igual à janela principal. | Passou |
| CSV: confirmar | Arquivo gravado com 1.001 amostras, de 0 a 1000 h; mensagem de sucesso. | Passou |
| CSV: devolver foco após confirmar | Foco GTK no botão `attribute-growth-export` e janela principal ativa, sem ativação forçada após a resposta. | Passou |
| CSV: cancelar por botão | Seletor fecha, arquivo anterior conserva o SHA-256 e foco volta ao botão Exportar. | Passou |
| CSV: cancelar por Escape | Mesmo retorno de foco e preservação do arquivo. | Passou |
| Dinâmica: sequência original | Edição do cenário, consulta, descarte, adição/retirada de regime, exportação e fechamento. | Passou sem Gtk-CRITICAL |
| Dinâmica: fechar em cada aba | Aberturas e fechamentos separados em Parâmetros, Regimes e Cenário. | Passou |
| Acervo: abrir | Seletor visível, modal e vinculado à janela principal. | Passou sem aviso de janela pai |
| Acervo: confirmar | Caminho exato da pasta conferido no campo antes de Usar pasta; preferência grava a pasta correta e atlas termina de carregar. | Passou |
| Acervo: devolver foco após confirmar | Foco GTK no botão `earth-reference-locate` e janela principal ativa. | Passou |
| Acervo: cancelar por botão | Seletor fecha, preferências permanecem idênticas e foco volta a Localizar acervo real. | Passou |
| Acervo: cancelar por Escape | Mesmo retorno de foco e preservação das preferências. | Passou |
| Encerramento | Saída normal do aplicativo registrada pelo GDB e ausência dos diagnósticos recusados. | Passou |

O resultado estruturado contém 19 checkpoints de observação e está em [resultado.json](evidencias-dialogos-gtk-2026-12-03/verificacao-final-isolada/resultado.json). As capturas e os estados dos controles estão em [verificacao-final-isolada](evidencias-dialogos-gtk-2026-12-03/verificacao-final-isolada). O [log final do GDB](evidencias-dialogos-gtk-2026-12-03/verificacao-final-isolada/gdb.log) registra o encerramento normal. O [CSV final](evidencias-dialogos-gtk-2026-12-03/verificacao-final-isolada/curva.csv) tem SHA-256 `19bd9f6630f6f142e3f25e5f1aa09a226079e21aadbe11c18b096185e580d680`.

## Base, reprodução e limites

- Branch `feature/inde-p5-single-file`, HEAD `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`, com o trabalho local preexistente preservado. Nenhum commit, publicação ou rodada global foi executado.
- Build restrito ao alvo `inde`, concluído com as opções existentes de Release e `-Werror`. Executável final `build-nativo/inde-especial`, SHA-256 `71b5de646d1d3c522c27e63a4eab430d9add9d365357b67cdfc673b9db71c8e1`.
- A pasta `/home/roger/Documents/Projects/mapa` foi consultada como acervo; projetos, cenários e arquivos de saída usados para persistência são fictícios. Os hashes de origem dos laboratórios foram preservados: representam a proveniência, não o hash do código atual corrigido.
- As pastas `baseline`, `baseline-regimes-sem-exportar`, `baseline-completa`, `baseline-completa-sem-exportar`, `corrigido`, `corrigido-desmontagem` e `verificacao-final` preservam tentativas e diagnósticos intermediários. Não são aprovações finais.
- Uma tentativa intermediária escolheu uma subpasta pela conclusão automática do campo de caminho ao pressionar Enter; o driver passou a observar o caminho exato e confirmar por Usar pasta. Outra execução do driver foi encerrada com sinal 143, sem novo erro GTK, enquanto INDE/GDB permaneceram abertos. A execução final foi iniciada em processo separado da sessão de comandos e completou todos os checkpoints.
- A prova cobre o GTK 4.14.5/gtkmm 4.10.0 instalados, com seletores nativos GTK e `GTK_USE_PORTAL=0`. Não é uma prova adicional do backend de portal, de outros desktops ou de toda a aplicação. Não foram executados sanitizadores nesta rodada.
- A instância final do teste encerrou normalmente. Os projetos sintéticos e as evidências foram mantidos para revisão.

Para repetir, usar **uma nova pasta de saída** e aprovar explicitamente o acesso ao display real:

```sh
python3 -u tests/project_file/check_dialog_focus.py \
  /tmp/inde-dialogos-nova-rodada \
  --fixture docs/validacao/evidencias-atlas-dinamica-2026-12-03/fixture/Projeto-portatil.inde \
  --maps-root /home/roger/Documents/Projects/mapa
```

O manifesto desta correção é [manifesto.json](evidencias-dialogos-gtk-2026-12-03/manifesto.json). O relatório e os hashes da conferência anterior permanecem como histórico da falha original.
