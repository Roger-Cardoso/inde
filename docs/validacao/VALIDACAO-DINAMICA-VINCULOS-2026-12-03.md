# Dinâmica de atributo no fluxo de personagens e entidades

Validação pontual `DYN-LINK-01`, em 3 de dezembro de 2026. O corte anterior havia confirmado o cenário sem vínculos. Este corte verifica catálogo preenchido, vínculos locais e retomada, inicia a conexão com o planejamento e habilita referências externas sem exigir cadastro. A simulação econômica continua dependendo de domínio próprio. A rodada global permanece adiada.

## Implementação

- **Planejar → Personagens e mundo → detalhe do elemento → Dinâmica deste elemento…** abre a Dinâmica com os cenários relacionados à identidade local selecionada. Um cenário novo recebe o vínculo correspondente, ainda sem gravação.
- A opção **Mostrar todos os cenários do Projeto** mantém o acesso ao restante do trabalho. Retirar os vínculos locais e salvar um cenário externo faz a lista passar para todos os cenários, mantendo-o acessível. O título da lista distingue o escopo atual de sua entidade de entrada.
- Os seletores de personagem e de entidade da atividade oferecem referências externas com nome e origem opcional. Também continuam permitindo ausência de vínculo e combinações de local/externo.
- O payload versão 2 guarda os IDs locais, os nomes no momento do salvamento e os campos externos. O leitor aceita o payload anterior, versão 1. O schema autoral continua em 37.
- Vínculos locais são validados transacionalmente; revisões e troca de Projeto são conferidas antes da gravação. Um vínculo removido permanece legível e precisa de decisão explícita para ser substituído, retirado ou convertido em referência externa.

O [contrato da ponte](../arquitetura/DINAMICA-VINCULOS-PLANEJAMENTO.md) explicita os papéis, as autoridades, o formato e os limites.

## Ensaios nativos

Compilação `Release` do aplicativo, com C++20 e `-Werror`. O executável `inde_attribute_growth_link_tests` prepara um Projeto fictício com 209 entidades, incluindo duas personagens e duas entidades de contexto nomeadas. O catálogo ultrapassa a página de 200 registros usada pelos seletores da Dinâmica. Uma obra e uma composição contextual referenciam Ana pelo mesmo ID utilizado no cenário.

Os nove grupos aprovados cobrem:

| Grupo | Evidência |
| --- | --- |
| Preparação | Catálogo paginado preenchido; entrada pelo planejamento sem criar a tabela de cenários. |
| Vínculos | Personagem e entidade de atividade gravados por identidade; filtro contextual; recusa de tipo errado e de ID ausente. |
| Concorrência | Retomada e recusa de revisão desatualizada. |
| Renomeação | Mesma identidade após mudança de nome; retrato do nome atualizado ao salvar. |
| Externos | Nomes e fontes externos e combinação de local/externo, sem criar entidade; recusa de representações simultâneas e de nome inválido. |
| Compatibilidade | Leitura de payload versão 1 de cenário sem vínculos. |
| Persistência | Salvar, fechar, reabrir e continuar; vínculos, regimes e fontes mantidos; referência contextual do planejamento preservada; integridade SQLite e chaves estrangeiras. |
| Catálogo vazio | Referências externas salvas, reabertas e recuperadas num Projeto sem entidades cadastradas. |
| Vínculo removido | ID e nome conservados; recusa de vínculo inexistente; continuação mediante escolha explícita de referência externa, sem recriar entidade. |

Comandos focados:

```bash
cmake --build build-nativo --target inde-especial inde_attribute_growth_link_tests -j2
build-nativo/inde_attribute_growth_link_tests PASTA_NOVA
```

Logs: [build do aplicativo](evidencias-dinamica-vinculos-2026-12-03/build.log), [ensaio nativo final](evidencias-dinamica-vinculos-2026-12-03/native-final.log) e [resultado nativo](evidencias-dinamica-vinculos-2026-12-03/native-final-result.json). O teste é executado diretamente, sem rodada CTest global.

## Percurso na janela GTK

O roteiro `tests/project_file/check_attribute_links.py` opera por teclado e ponteiro reais no display `:0`, com X11/Cairo e `G_DEBUG=fatal-criticals`. O observador descreve controles e valores; não executa handlers para produzir o resultado. As consultas ao SQLite do `.inde` aberto são feitas em modo de leitura. Perfil, cache, dados e área privada ficam isolados da sessão autoral.

O percurso usa três sessões do aplicativo e confirma:

1. Abrir Ana pelo planejamento, preparar cenário novo, escolher a entidade da atividade e gravar ambos os IDs.
2. Confirmar o `.inde`, encerrar normalmente, reabrir e retomar o cenário. Alterar descrição da atividade e carga semanal para 14 horas, salvar nova revisão e conservar os dois vínculos.
3. Abrir Oficina do Norte e encontrar o mesmo cenário pela entidade da atividade.
4. Partir de Bia, escolher referências externas para os dois papéis, preencher nomes e fontes e salvar. Conferir que os IDs locais foram retirados e que a quantidade de entidades do catálogo permaneceu em 209.
5. Confirmar o arquivo, encerrar e reabrir. Escolher todos os cenários, recuperar o cenário externo, revisar a fonte e salvar nova revisão. Encerrar normalmente.

Os três logs de aplicativo são examinados para `CRITICAL`, `WARNING` e seletor sem janela pai. As capturas permitem conferir os campos efetivos e o contexto de planejamento ao fundo. A demonstração fica em [DEMO.md](evidencias-dinamica-vinculos-2026-12-03/DEMO.md).

A rodada final terminou com código zero: [resultado e checkpoints](evidencias-dinamica-vinculos-2026-12-03/gtk-entrega/resultado.json), [driver](evidencias-dinamica-vinculos-2026-12-03/gtk-entrega-driver.log) e [build final](evidencias-dinamica-vinculos-2026-12-03/build-entrega-result.json). Os três encerramentos foram normais, sem os diagnósticos GTK procurados. As capturas mostram o [cenário com os dois vínculos](evidencias-dinamica-vinculos-2026-12-03/gtk-entrega/02-cenario-com-vinculos.png), a [retomada após reabrir](evidencias-dinamica-vinculos-2026-12-03/gtk-entrega/03-retomada-vinculada.png), a [entrada pela atividade](evidencias-dinamica-vinculos-2026-12-03/gtk-entrega/04-retomada-pela-atividade.png) e os [externos reabertos](evidencias-dinamica-vinculos-2026-12-03/gtk-entrega/06-externos-reabertos.png).

## Tentativas intermediárias

O primeiro preparo fictício usou uma chave de categoria com sublinhado, recusada pela validação existente; a chave foi corrigida para hífen. O segundo ensaio manteve um cursor de teste aberto durante a confirmação/fechamento do banco; o teste passou a finalizar a consulta antes desse passo. Nenhuma dessas falhas foi mascarada como sucesso de persistência.

A primeira navegação gráfica leu uma alocação anterior do cartão enquanto o catálogo de 100 cartões terminava de montar. O roteiro passou a aguardar o layout antes de ativá-lo. A rodada `gtk-vinculos` concluiu o percurso completo. Depois da inspeção das capturas, o título da lista foi ajustado para indicar claramente quando **Mostrar todos** está ativo; a rodada de entrega reconfere esse ajuste.

As pastas e logs intermediários permanecem preservados. A confirmação de nomes e IDs usa o banco real do Projeto fictício e a geometria de interface observada, sem alteração do catálogo por consultas de teste gráfico.

## Estado e limites

A base é `feature/inde-p5-single-file`, HEAD `e357e113ea3a7bd7c194a7d7eede4cafd4f84fb8`, com o trabalho local anterior preservado. A alteração é aplicada aos fontes e transformações do checkout; a base congelada não foi editada. Não houve commit nem publicação.

Esta é a ponte inicial de navegação, vínculo e retomada. O atributo acompanhado continua livre; a curva não altera fatos, características canônicas ou estados temporais das entidades. Referências externas são dados do cenário, sem resolução automática de identidade ou abertura de fontes. Recursos e transações econômicas mantêm seu domínio próprio pendente.

A rodada global, sanitizers e aceite humano não são promovidos por estes ensaios. O [manifesto final](evidencias-dinamica-vinculos-2026-12-03/manifesto.json) registra a versão exata dos fontes, binário, demonstração, capturas e resultados deste corte. O lançador da demonstração foi conferido em modo de preparação, sem abrir uma sessão autoral.
