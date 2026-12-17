#!/usr/bin/env python3
"""Demo compartilhada de publicação: API GitHub fictícia e objetos Git reais locais."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import time

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))
from ambiente import native_environment


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--pasta', type=Path, default=REPO / 'docs/validacao/evidencias-github-nativo-2026-12-04' / ('demo-' + time.strftime('%Y%m%d-%H%M%S')))
    p.add_argument('--conferir', action='store_true', help='Executa o roteiro GTK nesta sessão X11')
    args = p.parse_args()
    root = args.pasta.resolve(); root.mkdir(parents=True, exist_ok=False)
    env = native_environment(root / 'perfil', REPO)
    env.pop('INDE_SERVICES_DEMO_CONFIG', None)
    env.update(XDG_STATE_HOME=str(root / 'estado'), XDG_CACHE_HOME=str(root / 'cache'), XDG_DATA_HOME=str(root / 'dados'))
    with (root / 'provider.log').open('w') as log:
        provider = subprocess.Popen([sys.executable, str(REPO / 'servicos/github/tests/provider_fixture.py'), str(root / 'provider-private')], stdout=log, stderr=log)
        try:
            config = root / 'provider-private/provider.json'
            deadline = time.monotonic() + 15
            while not config.exists():
                if provider.poll() is not None: raise RuntimeError('O serviço fictício encerrou; consulte provider.log')
                if time.monotonic() > deadline: raise RuntimeError('Serviço fictício não iniciou')
                time.sleep(.05)
            env['INDE_GITHUB_DEMO_CONFIG'] = str(config)
            project = root / 'amostra/Objetos.inde'
            subprocess.run([str(REPO / 'build-nativo/inde_object_publication_tests'), str(project.parent)], env=env, check=True)
            env.update(GDK_BACKEND='x11', GSK_RENDERER='cairo', GTK_USE_PORTAL='0')
            env.setdefault('DISPLAY', ':0')
            (root / 'DEMONSTRACAO.json').write_text(json.dumps({'dados': 'ficticios', 'projeto': str(project), 'github_real': False, 'git_local_real': True}, ensure_ascii=False, indent=2) + '\n')
            print('DEMO LOCAL: nenhum envio ao GitHub real. Projeto:', project, flush=True)
            command = [sys.executable, str(REPO / 'tests/project_file/check_github_ui.py'), str(root), '--project', str(project), '--provider', str(config)] if args.conferir else [str(REPO / 'build-nativo/inde_github_studio'), str(project)]
            return subprocess.run(command, env=env, cwd=REPO).returncode
        finally:
            provider.terminate()
            try: provider.wait(timeout=5)
            except subprocess.TimeoutExpired: provider.kill(); provider.wait()


if __name__ == '__main__': raise SystemExit(main())
