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
python3 tests/test_elf_identity.py -v
python3 scripts/manutencao/restaurar-recursos-release.py
python3 verificar_base.py --extrair
python3 verificar_base.py --integrado --extrair
cmake_options=()
if [ "$(. /etc/os-release; echo "$ID-$VERSION_ID")" = debian-12 ]; then
  python3 scripts/ci/preparar-icu-privada.py --saida "$evidence/icu74"
  private_icu="$evidence/icu74/runtime"
  export PKG_CONFIG_PATH="$private_icu/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
  export LD_LIBRARY_PATH="$private_icu/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
  python3 tests/test_private_icu_binding.py -v
  cmake_options+=("-DINDE_PRIVATE_ICU_PREFIX=$private_icu")
fi
cmake -S cpp -B build-nativo -G Ninja -DCMAKE_BUILD_TYPE=Release -DINDE_BUILD_CORE_TESTS=ON "${cmake_options[@]}"
# The frozen base is EXCLUDE_FROM_ALL (its install rules must stay excluded).
# Build its executable and regression targets explicitly in a clean checkout.
# Large hosted runners can use four workers; retain the two-worker memory
# budget on smaller machines. Leave at least several GiB for the linker/OS.
build_jobs=2
if [ "$(nproc)" -ge 4 ] && [ "$(awk '/MemAvailable:/ {print $2}' /proc/meminfo)" -ge 12000000 ]; then
  build_jobs=4
fi
echo "C++ build workers: $build_jobs"
cmake --build build-nativo --parallel "$build_jobs" --target all inde-base/all -- -k 0
case "$(. /etc/os-release; echo "$ID-$VERSION_ID")" in
  ubuntu-24.04) abi_base=ubuntu-24.04 ;;
  debian-12) abi_base=debian-12 ;;
  *) echo 'Base Linux sem perfil de ABI registrado'; exit 1 ;;
esac
python3 scripts/manutencao/verificar-abi-linux.py --base "$abi_base" \
  build-nativo/inde-especial build-nativo/inde_web_bridge build-nativo/inde_implementation_demo > "$evidence/abi.json"
validation_failed=0
run_gate() {
  if "$@"; then
    return 0
  else
    validation_failed=1
    printf 'FAILED validation gate: %s\n' "$*"
    return 0 # Collect independent diagnostics; never generate a candidate below.
  fi
}
run_gate ctest --test-dir build-nativo --output-on-failure -j2
run_gate python3 tests/project_file/test_prediction_model.py -v
run_gate python3 tests/test_release_resources.py -v
run_gate python3 tests/test_linux_abi.py -v
run_gate python3 tests/test_safe_source_extract.py -v
run_gate python3 tests/test_ambiente_importacao.py -v
cmake -S tests/project_file -B build-linux-sanitize -G Ninja -DCMAKE_BUILD_TYPE=Debug -DP5_SANITIZE=ON
cmake --build build-linux-sanitize --parallel 2
run_gate env ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build-linux-sanitize --output-on-failure
run_gate xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  sh -c 'xfwm4 --compositor=off >"$INDE_CI_EVIDENCE/wm-navigation.log" 2>&1 & python3 tests/project_file/test_native_focused_navigation.py "$INDE_CI_EVIDENCE/navigation" --extended'
run_gate xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  sh -c 'xfwm4 --compositor=off >"$INDE_CI_EVIDENCE/wm-layout.log" 2>&1 & python3 tests/project_file/test_native_page_structure.py "$INDE_CI_EVIDENCE/layout" --extended'
run_gate env INDE_AUDIT_ROUTES=biblioteca INDE_AUDIT_FONT='Sans 12' INDE_AUDIT_SIZES=960x700 \
  xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  sh -c 'xfwm4 --compositor=off >"$INDE_CI_EVIDENCE/wm-font.log" 2>&1 & python3 tests/project_file/test_native_page_structure.py "$INDE_CI_EVIDENCE/font12" --extended'

if [ "$validation_failed" -ne 0 ]; then
  echo 'Validation failed; no candidate will be generated.'
  exit 1
fi

# Build a transportable candidate after the source and sanitizer gates passed.
mkdir -p "$evidence/package"
python3 scripts/manutencao/montar-pacote-linux.py --build build-nativo \
  --base-linux "$abi_base" --saida "$evidence/package/INDE-$abi_base-$(uname -m)-candidato.tar.gz" \
  --demo-secoes "$evidence/navigation/fixture/DEMONSTRACAO.inde" --corte-secoes IR-01 \
  --roteiro-secoes docs/roteiros/IMPLEMENTACAO-E-REPARO-IR01.md
# Exercise the installed launcher and its own resources, independent of the build.
python3 - "$evidence" <<'PY_EXTRACT'
import sys,tarfile
from pathlib import Path
from inde_safe_files import resource_parent,restore_file
root=Path(sys.argv[1])
archive,=(root/'package').glob('*.tar.gz')
with tarfile.open(archive) as tar:
    for member in tar:
        if member.isdir():continue
        path=Path(member.name)
        if not member.isfile() or path.is_absolute() or '..' in path.parts:
            raise ValueError('Unexpected candidate member')
        with resource_parent(root/'installed',path) as parent:
            restore_file(tar,member,parent,path.name,None,0o755 if member.mode & 0o111 else 0o644)
PY_EXTRACT
export INDE_TEST_EXECUTABLE="$evidence/installed/INDE-linux-$(uname -m)-candidato/bin/inde"
unset LD_LIBRARY_PATH
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' dbus-run-session -- \
  sh -ec 'xfwm4 --compositor=off >"$INDE_CI_EVIDENCE/wm-installed.log" 2>&1 & python3 tests/project_file/test_native_focused_navigation.py "$INDE_CI_EVIDENCE/installed-navigation" --extended; python3 tests/project_file/test_native_page_structure.py "$INDE_CI_EVIDENCE/installed-layout" --extended'
