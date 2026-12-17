#!/usr/bin/env bash
set -euo pipefail
if [[ $# != 0 ]]; then
  printf '%s\n' 'Esta demonstração cria somente projetos fictícios novos, sem argumentos.' >&2
  exit 2
fi
section_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$section_root"
python3 verificar_base.py --integrado --extrair
cmake -S cpp -B build-nativo -G Ninja -DCMAKE_BUILD_TYPE=Release -DINDE_BUILD_CORE_TESTS=ON
cmake --build build-nativo --target inde inde_narrative_sections_tests --parallel 2
mkdir -p dados
section_demo="$section_root/dados/secoes-demo-$(date +%Y%m%d-%H%M%S)-$RANDOM"
build-nativo/inde_narrative_sections_tests "$section_demo"
export XDG_STATE_HOME="$section_demo/perfil/estado"
export XDG_DATA_HOME="$section_demo/perfil/dados"
export XDG_CACHE_HOME="$section_demo/perfil/cache"
printf '%s\n' 'DEMONSTRAÇÃO NATIVA — Seções Narrativas' \
  'Abra Conversa na cozinha — visual e escolha a especialidade Seções Narrativas.' \
  'Use a árvore à esquerda e edite o contexto diretamente nos cabeçalhos.' \
  'Edite POV, Tempo e Lugar nos controles dos cabeçalhos da própria folha.' \
  'Rascunho livre está vazio: basta escrever. Ctrl+Enter abre outra seção; Ctrl+Alt+Enter uma subseção; Ctrl+Shift+Enter encerra.' \
  "Projeto fictício: $section_demo/Projeto.inde"
exec python3 ambiente.py --perfil "$section_demo/perfil" --recursos "$section_root" \
  "$section_root/build-nativo/inde-especial" "$section_demo/Projeto.inde"
