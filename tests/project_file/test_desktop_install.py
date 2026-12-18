"""Stage the actual CMake install, then probe its desktop command in isolation."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
from elf_identity import same_installed_elf

build = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix='inde-install-') as temporary:
    root = Path(temporary)
    prefix = Path('/opt/INDE com espaços')
    staged = root / 'stage'
    installed = staged / prefix.relative_to('/')
    resources = installed / 'share/inde'
    data = installed / 'share'
    env = dict(os.environ, DESTDIR=str(staged), XDG_DATA_HOME=str(data),
               XDG_CONFIG_HOME=str(root / 'config'), XDG_STATE_HOME=str(root / 'state'),
               XDG_CACHE_HOME=str(root / 'cache'), XDG_DATA_DIRS='/usr/share',
               INDE_DESKTOP_PROBE=str(root / 'dispatch.json'))
    result = subprocess.run(['cmake', '--install', str(build), '--prefix', str(prefix)],
                            env=env, capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError(result.stdout + result.stderr)
    # DESTDIR neither refreshes host caches nor associates the user's MIME handler.
    assert not (data / 'mime/mime.cache').exists()
    assert not (root / 'config').exists()
    assert not list(resources.rglob('__pycache__'))
    for required in ('applications/io.github.inde.desktop', 'mime/packages/io.github.inde.xml',
                     'icons/hicolor/scalable/mimetypes/application-x-inde-project.svg',
                     'icons/hicolor/256x256/apps/inde.png'):
        assert (data / required).is_file(), 'Distribuível sem integração obrigatória: ' + required
    # A direct install into the same temporary prefix refreshes its own caches.
    env.pop('DESTDIR')
    direct = subprocess.run(['cmake', '--install', str(build), '--prefix', str(installed)],
                            env=env, capture_output=True, text=True)
    assert direct.returncode == 0, direct.stdout + direct.stderr
    assert 'CMake Warning' not in direct.stderr, direct.stderr
    assert (data / 'mime/mime.cache').is_file()
    assert 'application/x-inde-project=io.github.inde.desktop;' in (data / 'applications/mimeinfo.cache').read_text()
    assert (data / 'icons/hicolor/icon-theme.cache').is_file()
    real_project = root / 'projeto-sem-extensao'
    subprocess.run([str(build / 'inde_project_file'), 'demonstrar', str(real_project)], env=env,
                   check=True, capture_output=True)
    recognized = subprocess.run(['gio', 'info', '-a', 'standard::content-type,standard::icon', str(real_project)],
                                env=env, check=True, capture_output=True, text=True).stdout
    assert 'standard::content-type: application/x-inde-project' in recognized, recognized
    assert 'application-x-inde-project' in recognized, recognized
    native = installed / 'bin/inde-especial'
    assert same_installed_elf(build / 'inde-especial', native, root), 'Installed executable payload differs'
    for required in ('ambiente.py', 'publicacao.py', 'crud.py', 'ponte_inde.py',
                     'identidade_publica.py', 'importacao.py', 'importar_obra.py',
                     'build-nativo/inde_web_bridge', 'motor/gerar_site.py',
                     'recursos/modelos/leitor.html', 'math/.clatexmath-res_root',
                     'recursos/servicos/cloudflare-oauth.json',
                     'recursos/servicos/github-app.json',
                     'servicos/comentarios/src/worker.mjs',
                     'servicos/comentarios/migrations/0001_comments.sql',
                     'servicos/comentarios/migrations/0002_spoilers.sql',
                     'servicos/comentarios/migrations/0003_reactions.sql',
                     'servicos/comentarios/migrations/0004_moderator_devices.sql'):
        assert (resources / required).is_file(), required
    # Execute the real installed binary before replacing it for desktop dispatch.
    # No display, live bus, checkout working directory or author credentials.
    clean = dict(env, HOME=str(root / 'clean-home'),
                 DBUS_SESSION_BUS_ADDRESS='unix:path=' + str(root / 'no-session-bus'),
                 XDG_CONFIG_HOME=str(root / 'clean-config'))
    for name in ('DISPLAY', 'WAYLAND_DISPLAY', 'INDE_PUBLICACAO_RECURSOS',
                 'INDE_PUBLICACAO_AMBIENTE_DESKTOP', 'INDE_SERVICES_DEMO_CONFIG'):
        clean.pop(name, None)
    check = subprocess.run([str(installed / 'bin/inde'), '--verificar-servicos'],
                           cwd=root, env=clean, capture_output=True, text=True, timeout=15)
    assert check.returncode == 1, check.stdout + check.stderr
    try:
        report = json.loads(check.stdout)
    except json.JSONDecodeError as error:
        raise AssertionError(f"Diagnóstico instalado sem JSON: rc={check.returncode}; stdout={check.stdout!r}; stderr={check.stderr!r}") from error
    assert not report['ready'] and not report['cloudflare_accessed']
    assert not report['credentials_read'] and not report['credentials_written']
    failures = [c['check'] for c in report['checks'] if not c['passed']]
    assert failures == ['vault'], report
    assert not (root / 'clean-config').exists(), 'Diagnóstico criou um perfil'
    # An incomplete installed package must be detected before OAuth opens.
    migration = resources / 'servicos/comentarios/migrations/0004_moderator_devices.sql'
    original = migration.read_bytes()
    migration.unlink()
    try:
        broken = subprocess.run([str(installed / 'bin/inde'), '--verificar-servicos'],
                                cwd=root, env=clean, capture_output=True, text=True, timeout=15)
        assert broken.returncode == 1
        failures = [c['check'] for c in json.loads(broken.stdout)['checks'] if not c['passed']]
        assert failures == ['comments_package', 'vault'], broken.stdout
    finally:
        migration.write_bytes(original)
    subprocess.run(['desktop-file-validate', str(data / 'applications/io.github.inde.desktop')], check=True)
    # Replace only the staged binary, after comparing it to the real native target.
    native.write_text('#!' + sys.executable + '\nimport os,sys,json\nfrom pathlib import Path\n' +
                      'Path(os.environ["INDE_DESKTOP_PROBE"]).write_text(json.dumps(' +
                      '{"argv":sys.argv[1:],"resources":os.environ.get("INDE_PUBLICACAO_RECURSOS"),'
                      '"config":os.environ.get("XDG_CONFIG_HOME")}))\n')
    env['PATH'] = str(installed / 'bin') + os.pathsep + env['PATH']
    target = root / 'Árvore " $ % `história`.inde'
    target.write_text('literal')
    script = ('from gi.repository import Gio; import sys; '
              'a=Gio.DesktopAppInfo.new_from_filename(sys.argv[1]); assert a; '
              'assert a.launch([Gio.File.new_for_path(p) for p in sys.argv[2:]],None)')
    for paths in ([str(target)], []):
        probe = root / 'dispatch.json'
        probe.unlink(missing_ok=True)
        subprocess.run(['/usr/bin/python3', '-c', script,
                        str(data / 'applications/io.github.inde.desktop'), *paths], env=env, check=True)
        for _ in range(100):
            if probe.exists() and probe.stat().st_size:
                break
            time.sleep(.05)
        packet = json.loads(probe.read_text())
        assert packet['argv'] == paths, packet
        assert packet['resources'] == str(resources), packet
        assert packet['config'] == str(root / 'config/inde'), packet
    assert not (installed / 'demo-nativa').exists()
    print('CMake/DESTDIR, resources, real native service diagnostics, incomplete package, '
          'desktop dispatch and empty launch: OK')
