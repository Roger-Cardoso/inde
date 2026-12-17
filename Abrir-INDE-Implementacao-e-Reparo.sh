#!/usr/bin/env sh
set -eu
INDE_DEMO_ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec python3 "$INDE_DEMO_ROOT/scripts/demos/abrir-implementacao-reparo.py" "$@"
