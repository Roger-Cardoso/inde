# Modelo contextual de português do INDE

`pt-context-v1.lm` é uma adaptação estatística de frases em português de **Tatoeba**, fornecidas por seus colaboradores sob **Creative Commons Attribution 2.0 France (CC BY 2.0 FR)**.

- Projeto e termos de download: https://tatoeba.org/en/downloads
- Exportação de frases: https://downloads.tatoeba.org/exports/per_language/por/por_sentences.tsv.bz2
- Exportação de autoria: https://downloads.tatoeba.org/exports/per_language/por/por_sentences_detailed.tsv.bz2
- Snapshot: 12 de dezembro de 2026; download e processamento: 16 de dezembro de 2026.
- Licença e condições: https://creativecommons.org/licenses/by/2.0/fr/
- Autoria: colaboradores identificados em `CONTRIBUTORS.txt`, preservados do campo de usuário do export detalhado. Perfis públicos: https://tatoeba.org/en/user/profile/NOME_DO_USUARIO . A marca `\N` no export indica autoria não informada.

Modificações feitas pelo INDE: deduplicação, segmentação em frases/orações, normalização Unicode, contagem de sequências de uma a cinco palavras, separação de teste, poda de sequências raras e limitação de alternativas por contexto. Não há endosso do Tatoeba ao INDE ou a este modelo. O corpus contém variantes do português, traduções, nomes recorrentes e possíveis erros; não é exclusivamente pt-BR nem um corpus representativo da prosa literária.

`manifest.json` registra hashes, parâmetros, tamanho e separação dos dados. O arquivo de créditos e este aviso devem acompanhar o modelo. Estes dados e créditos de terceiros conservam sua licença; a licença original do código do INDE não substitui estes termos. O `.lm` é um modelo de contagens, não pesos de uma rede neural nem um leitor de ARPA de probabilidades logarítmicas.
