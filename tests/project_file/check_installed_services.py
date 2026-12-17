"""Conferência pontual do pacote extraído, com HOME e barramento D-Bus privados."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('archive', type=Path)
parser.add_argument('output', type=Path)
args = parser.parse_args()
archive = args.archive.resolve()
output = args.output.resolve()
output.mkdir(parents=True, exist_ok=False)
with tempfile.TemporaryDirectory(prefix='inde-extraido-') as temporary:
    root = Path(temporary)
    with tarfile.open(archive) as package:
        package.extractall(root / 'extraído com espaços', filter='data')
    installed, = (root / 'extraído com espaços').iterdir()
    manifest = json.loads((installed / 'MANIFESTO.json').read_text())
    for name, digest in manifest['files'].items():
        assert hashlib.sha256((installed / name).read_bytes()).hexdigest() == digest, name
    github = json.loads((installed / 'share/inde/recursos/servicos/github-app.json').read_text())
    assert github['client_id'] and github['app_slug'] == 'inde-github'
    assert not any(k in github for k in ('client_secret', 'private_key', 'access_token', 'refresh_token'))
    tools = root / 'tools'
    tools.mkdir()
    (tools / 'python3').symlink_to(sys.executable)
    (tools / 'xdg-open').symlink_to('/usr/bin/xdg-open')
    (tools / 'zip').symlink_to('/usr/bin/zip')
    runtime = root / 'runtime'
    runtime.mkdir(mode=0o700)
    home = root / 'home'
    home.mkdir(mode=0o700)
    # No activation directories: an absent provider must actually be detected.
    config = root / 'bus.xml'
    config.write_text('<busconfig><type>session</type><listen>unix:tmpdir=' + str(runtime) +
                      '</listen><auth>EXTERNAL</auth><policy context="default">'
                      '<allow send_destination="*"/><allow receive_sender="*"/>'
                      '<allow own="*"/></policy></busconfig>')
    bus = subprocess.Popen(['/usr/bin/dbus-daemon', '--nofork', '--print-address=1',
                            '--config-file=' + str(config)], stdout=subprocess.PIPE, text=True)
    address = bus.stdout.readline().strip()
    assert address
    env = dict(HOME=str(home), PATH=str(tools), LANG='C.UTF-8',
               XDG_CONFIG_HOME=str(root / 'config'), XDG_DATA_HOME=str(root / 'data'),
               XDG_STATE_HOME=str(root / 'state'), XDG_CACHE_HOME=str(root / 'cache'),
               XDG_RUNTIME_DIR=str(runtime), XDG_DATA_DIRS='/usr/share',
               DBUS_SESSION_BUS_ADDRESS=address, GTK_A11Y='none', GTK_USE_PORTAL='0',
               GSK_RENDERER='cairo', GDK_BACKEND='x11', G_DEBUG='fatal-criticals')
    keyring = None
    def check():
        result = subprocess.run([str(installed / 'bin/inde'), '--verificar-servicos'],
                                cwd=home, env=env, capture_output=True, text=True, timeout=15)
        report = json.loads(result.stdout)
        assert result.returncode == (0 if report['ready'] else 1), result.stderr
        return report
    try:
        missing = check()
        assert [c['check'] for c in missing['checks'] if not c['passed']] == ['vault'], missing
        (output / 'sem-cofre.json').write_text(json.dumps(missing, indent=2, ensure_ascii=False))
        assert not (root / 'config').exists(), 'A conferência criou um perfil'
        with (output / 'keyring.log').open('w') as log:
            keyring = subprocess.Popen(['/usr/bin/gnome-keyring-daemon', '--foreground',
                                        '--components=secrets'], env=env, cwd=home, stdout=log, stderr=log)
        deadline = time.monotonic() + 15
        while True:
            ready = check()
            if ready['ready']:
                break
            assert keyring.poll() is None, 'Cofre privado encerrou'
            assert time.monotonic() < deadline, ready
            time.sleep(.1)
        assert not ready['credentials_read'] and not ready['credentials_written']
        (output / 'ambiente-pronto.json').write_text(json.dumps(ready, indent=2, ensure_ascii=False))
        # Remove a resource in this disposable extraction, then restore it.
        migration = installed / 'share/inde/servicos/comentarios/migrations/0004_moderator_devices.sql'
        content = migration.read_bytes()
        migration.unlink()
        try:
            broken = check()
            assert [c['check'] for c in broken['checks'] if not c['passed']] == ['comments_package']
            (output / 'pacote-incompleto.json').write_text(json.dumps(broken, indent=2, ensure_ascii=False))
        finally:
            migration.write_bytes(content)
        bridge = installed / 'share/inde/build-nativo/inde_web_bridge'
        fixture = root / 'ficção'
        with (output / 'fixture.log').open('w') as log:
            subprocess.run([str(bridge), '--demo-catalogo', str(fixture)], env=env,
                           cwd=home, stdout=log, stderr=log, check=True, timeout=30)
        assert 'DISPLAY' in os.environ, 'Execute em um display X11 isolado'
        env['DISPLAY'] = os.environ['DISPLAY']
        if 'XAUTHORITY' in os.environ:
            env['XAUTHORITY'] = os.environ['XAUTHORITY']
        with (output / 'aplicativo-instalado.log').open('w') as log:
            app = subprocess.run([str(installed / 'bin/inde'), '--pub02b-smoke',
                                  str(fixture / 'Publicacao.inde'), str(output / 'catalogo-instalado.png')],
                                 cwd=home, env=env, stdout=log, stderr=log, timeout=90)
        assert app.returncode == 0, (output / 'aplicativo-instalado.log').read_text()
        log = (output / 'aplicativo-instalado.log').read_text()
        assert 'PUB-02B GTK:' in log and 'CRITICAL' not in log, log
        report = dict(passed=True, manifest_files=len(manifest['files']),
                      installed_real_binary=True, private_home=True, private_dbus=True,
                      native_path_entries=['python3', 'xdg-open', 'zip'],
                      absent_provider_detected=True, provider_detected_without_unlock=True,
                      incomplete_package_detected=True, public_catalog_generated=True,
                      editor_return_and_reopen=True, real_cloudflare_accessed=False,
                      clean_os_tested=False, global_round='deferred')
        (output / 'resultado.json').write_text(json.dumps(report, indent=2))
        print(json.dumps(report), flush=True)
    finally:
        for process in (keyring, bus):
            if process is not None:
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
