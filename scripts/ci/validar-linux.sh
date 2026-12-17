#!/usr/bin/env bash
# Only synthetic data and private XDG directories; never install into the host.
set -euo pipefail
evidence=${INDE_CI_EVIDENCE:?Set INDE_CI_EVIDENCE to a new writable directory}
mkdir -p "$evidence"
exec > >(tee "$evidence/validation.log") 2>&1
test "$(id -u)" -ne 0 # Permission-denial tests are meaningless as root.
export HOME="$evidence/home"
mkdir -p "$HOME"
export XDG_CONFIG_HOME="$HOME/config" XDG_DATA_HOME="$HOME/data"
export XDG_STATE_HOME="$HOME/state" XDG_CACHE_HOME="$HOME/cache"
export P5_REQUIRE_COMMA_LOCALE=1
{
  cat /etc/os-release
  uname -m
  id
  c++ --version
  pkg-config --modversion gtk4 gtkmm-4.0 glib-2.0 sqlite3 icu-uc
} > "$evidence/platform.txt"
python3 scripts/manutencao/restaurar-recursos-release.py
python3 verificar_base.py --extrair
python3 verificar_base.py --integrado --extrair
cmake -S cpp -B build-nativo -G Ninja -DCMAKE_BUILD_TYPE=Release -DINDE_BUILD_CORE_TESTS=ON
cmake --build build-nativo --parallel 2
ctest --test-dir build-nativo --output-on-failure -j2
python3 tests/project_file/test_prediction_model.py -v
python3 tests/test_release_resources.py -v
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  sh -c 'xfwm4 --compositor=off >"$INDE_CI_EVIDENCE/wm-navigation.log" 2>&1 & python3 tests/project_file/test_native_focused_navigation.py "$INDE_CI_EVIDENCE/navigation" --extended'
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  sh -c 'xfwm4 --compositor=off >"$INDE_CI_EVIDENCE/wm-layout.log" 2>&1 & python3 tests/project_file/test_native_page_structure.py "$INDE_CI_EVIDENCE/layout" --extended'
INDE_AUDIT_ROUTES=biblioteca INDE_AUDIT_FONT='Sans 12' INDE_AUDIT_SIZES=960x700 \
  xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  sh -c 'xfwm4 --compositor=off >"$INDE_CI_EVIDENCE/wm-font.log" 2>&1 & python3 tests/project_file/test_native_page_structure.py "$INDE_CI_EVIDENCE/font12" --extended'
