#!/usr/bin/env sh
set -eu
PASTA_DEMO_LINUX=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
exec python3 "$PASTA_DEMO_LINUX/scripts/demos/abrir-implementacao-reparo.py" --revisao-linux "$@"
