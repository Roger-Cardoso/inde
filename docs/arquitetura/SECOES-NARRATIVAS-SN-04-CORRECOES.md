# SN-04 — movimento após remoção, foco local e árvore direta

O relato foi reproduzido com uma subseção cujos limites estavam dentro de
parágrafos. Retirá-la conservava sua anotação arquivada e sua âncora para
proveniência. A reordenação continuava aplicando a esse histórico a proibição
de partir ou inverter um trecho ativo. Até parágrafos criados depois dentro
do antigo alcance herdavam o bloqueio.

Âncoras exclusivamente históricas de seções retiradas passam a acompanhar a
permutação por seus fragmentos sobreviventes. Se o envelope deixa de representar
o mesmo texto, a evidência fica ambígua e conserva a impressão digital anterior;
não se declara uma equivalência falsa. A anotação arquivada e seu identificador
continuam disponíveis para desfazer, refazer, persistir e recuperar.

O relaxamento não se aplica a uma âncora compartilhada com anotação ativa,
vinculada a entidade ou envolvida em relação semântica explícita. Referências
textuais recebidas de outro documento são consultadas antes da transação visual
e na atualização síncrona do serviço de escrita; uma permutação que alteraria
esse trecho é recusada antes de salvar. Digitação comum permanece no fluxo
normal de edição. Não há exclusão de metadados nem migração de schema.

Seções estruturais com limites internos a um parágrafo podem ceder o bloco
movido ao contexto de destino. As bordas dos membros que permanecem conservam
seus limites. Passagens parciais que seriam fragmentadas continuam protegidas.
O movimento usa as identidades dos blocos e preserva a posição do cursor.

Ctrl+Tab e Ctrl+Shift+Tab percorrem os campos e projeções de texto do canvas
na ordem visual, na especialidade Seções Narrativas. O controlador captura o
atalho antes de GTK transferir o foco para outros instrumentos. A sequência
é título, POV, Tempo, Lugar, conteúdo; o caminho inverso respeita os mesmos
elementos. O foco no conteúdo atualiza também a posição canônica do cursor.

Na árvore, o próprio item da seção contém sua expansão e seus filhos diretos.
O rótulo artificial “Passagens” foi removido. Recolher ou expandir afeta a
navegação, sem alterar a estrutura ou o conteúdo do documento.

O teste de entrada real da CI foi ampliado para esses casos, incluindo edição
de campos, reversão, criação por Enter a partir do bloco promovido e reabertura
do arquivo. O relatório SN-04 distingue execução local da CI remota.
