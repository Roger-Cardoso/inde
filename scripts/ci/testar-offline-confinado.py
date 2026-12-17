#!/usr/bin/env python3
"""Exercise the real native application without network or host write access."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess

BASE = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--saida', type=Path, required=True)
args = parser.parse_args()
root = args.saida.absolute()
root.mkdir(parents=True, exist_ok=False)
for tool in ('bwrap', 'strace', 'xvfb-run', 'dbus-run-session', 'xfwm4'):
    if not shutil.which(tool):
        parser.error('Ferramenta de teste ausente: ' + tool)
env = dict(os.environ, HOME='/tmp/home', XDG_RUNTIME_DIR='/tmp/runtime',
           GTK_THEME='Adwaita', GSK_RENDERER='cairo', GTK_A11Y='none')
for key in ('DBUS_SESSION_BUS_ADDRESS', 'DISPLAY', 'WAYLAND_DISPLAY', 'XAUTHORITY'):
    env.pop(key, None)
command = ['bwrap', '--ro-bind', '/', '/', '--tmpfs', str(Path.home()),
           '--ro-bind', str(BASE), str(BASE), '--tmpfs', '/tmp', '--tmpfs', '/run',
           '--bind', str(root), '/tmp/evidence', '--dev', '/dev', '--proc', '/proc',
           '--unshare-net', '--unshare-pid', '--die-with-parent', '--new-session',
           '--chdir', str(BASE), 'bash', '-euc',
           "mkdir -m 700 /tmp/home /tmp/runtime; "
           "cat /proc/self/mountinfo > /tmp/evidence/mountinfo.txt; "
           "cat /proc/net/route > /tmp/evidence/network-routes.txt; "
           "strace -f -qq -e trace=%file,%network -o '|gzip -1 > /tmp/evidence/syscalls.log.gz' "
           "xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' "
           "dbus-run-session -- sh -ec '"
           "xfwm4 --compositor=off >/tmp/evidence/wm.log 2>&1 & "
           "python3 tests/project_file/test_native_focused_navigation.py /tmp/evidence/navigation --extended; "
           "python3 tests/project_file/test_native_page_structure.py /tmp/evidence/layout --extended'"]
with (root / 'sandbox.log').open('w') as log:
    result = subprocess.run(command, env=env, stdout=log, stderr=subprocess.STDOUT)
report = {'exit_code': result.returncode, 'network_namespace': True,
          'host_read_only': True, 'home_hidden': True,
          'writable': ['/tmp (temporary)', str(root)],
          'command': command}
(root / 'sandbox-result.json').write_text(json.dumps(report, ensure_ascii=False, indent=2))
raise SystemExit(result.returncode)
