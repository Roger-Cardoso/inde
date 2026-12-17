#!/usr/bin/env python3
"""Demo isolada: Worker e SQLite reais, com Turnstile simulado apenas em loopback."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import time

REPO=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(REPO))
from ambiente import native_environment

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--pasta',type=Path,default=REPO/'docs/validacao/evidencias-comentarios-studio-2026-12-03'/('demo-uso-'+time.strftime('%Y%m%d-%H%M%S')))
    a=p.parse_args();root=a.pasta.resolve();root.mkdir(parents=True,exist_ok=False)
    env=native_environment(root/'perfil',REPO)
    env.update(XDG_STATE_HOME=str(root/'estado'),XDG_DATA_HOME=str(root/'dados'),XDG_CACHE_HOME=str(root/'cache'),GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_USE_PORTAL='0')
    env.setdefault('DISPLAY',':0')
    with (root/'worker.log').open('w') as log:
        worker=subprocess.Popen(['node',str(REPO/'servicos/comentarios/tests/fixture.mjs'),str(root/'servico')],stdout=log,stderr=log,env=env)
    try:
        config=root/'servico/fixture.json'
        for _ in range(100):
            if config.is_file():break
            if worker.poll() is not None:raise RuntimeError('Confira worker.log: o serviço local não iniciou.')
            time.sleep(.1)
        if not config.is_file():raise RuntimeError('O serviço local não ficou pronto.')
        print('Demonstração fictícia:',root,flush=True)
        print('Clique em Conectar moderação. A verificação Turnstile é simulada somente nesta demo local.',flush=True)
        return subprocess.run([str(REPO/'build-nativo/inde_comments_studio'),str(config)],env=env,cwd=REPO).returncode
    finally:
        worker.terminate()
        try:worker.wait(timeout=10)
        except subprocess.TimeoutExpired:worker.kill();worker.wait()

if __name__=='__main__':raise SystemExit(main())
