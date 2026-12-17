"""Targeted integration: native manager, fake control plane, real Worker/SQLite."""
import argparse
import json
import os
import sqlite3
import hashlib
from pathlib import Path
import subprocess
import tempfile
import time
from urllib.request import urlopen

REPO = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
output = a.output.resolve()
output.mkdir(parents=True, exist_ok=False)
checks = []
with tempfile.TemporaryDirectory(prefix='inde-services-native-') as temporary:
    private = Path(temporary)
    with (output / 'provider.log').open('w') as log:
        provider = subprocess.Popen(['node', str(REPO / 'servicos/comentarios/tests/provider-fixture.mjs'),
                                     str(private / 'provider')], stdout=log, stderr=log)
    try:
        config_path = private / 'provider/provider.json'
        for _ in range(100):
            if config_path.exists():
                break
            if provider.poll() is not None:
                raise RuntimeError('Provedor não iniciou; confira provider.log')
            time.sleep(.1)
        config = json.loads(config_path.read_text())
        state = private / 'shared/state.json'
        for phase, profile in [('install', 'first'), ('reconnect', 'second'),
                               ('revoke', 'first'), ('verify-second', 'second'), ('legacy', 'third')]:
            env = dict(os.environ, XDG_CONFIG_HOME=str(private / profile),
                       INDE_SERVICES_DEMO_CONFIG=str(config_path), PATH='/nonexistent')
            with (output / (phase + '.log')).open('w') as log:
                process = subprocess.run([str(REPO / 'build-nativo/inde_service_manager_tests'),
                                          phase, str(REPO), str(config_path), str(state)],
                                         env=env, stdout=log, stderr=log, timeout=120)
            if process.returncode:
                raise RuntimeError('Falhou: ' + phase + '; confira o log')
            checks.append(phase)
        legacy = json.loads(Path(str(state) + '.legacy.json').read_text())
        backup = next((private / 'third/inde/services/backups').glob('*.sql'))
        assert backup.stat().st_mode & 0o077 == 0
        assert hashlib.sha256(backup.read_bytes()).hexdigest() == legacy['backup_sha256']
        restored = sqlite3.connect(':memory:')
        restored.executescript(backup.read_text())
        assert restored.execute('SELECT count(*) FROM comments').fetchone()[0] == 1
        assert restored.execute('SELECT count(*) FROM d1_migrations').fetchone()[0] == 3
        checks.append('legacy_backup_restored_in_memory')
        origin = config['api'].removesuffix('/client/v4')
        with urlopen(origin + '/demo/status', timeout=10) as response:
            status = json.load(response)
        (output / 'control-plane-calls.json').write_text(json.dumps(status, indent=2))
        result = {'passed': True, 'control_plane': 'explicit loopback emulator',
                  'data_plane': 'real Worker and SQLite', 'global_round': 'deferred',
                  'native_child_path': '/nonexistent', 'phases': checks,
                  'codex_mcp_wrangler_node_required_by_native_child': False}
        (output / 'resultado.json').write_text(json.dumps(result, indent=2))
        print(json.dumps(result), flush=True)
    finally:
        provider.terminate()
        try:
            provider.wait(timeout=10)
        except subprocess.TimeoutExpired:
            provider.kill()
            provider.wait()
