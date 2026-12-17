#!/usr/bin/env python3
"""Demo nativa isolada: provedor Cloudflare fictício e Worker/SQLite reais."""
import argparse
import json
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
    p.add_argument('--pasta',type=Path,default=REPO/'docs/validacao/evidencias-servicos-cloudflare-2026-12-04'/('demo-'+time.strftime('%Y%m%d-%H%M%S')))
    a=p.parse_args();root=a.pasta.resolve();root.mkdir(parents=True,exist_ok=False)
    with (root/'provider.log').open('w') as log:
        provider=subprocess.Popen(['node',str(REPO/'servicos/comentarios/tests/provider-fixture.mjs'),str(root/'provider-private')],stdout=log,stderr=log)
    try:
        config=root/'provider-private/provider.json'
        for _ in range(100):
            if config.exists():break
            if provider.poll() is not None:raise RuntimeError('Provedor fictício não iniciou; confira provider.log')
            time.sleep(.1)
        d=json.loads(config.read_text());site=root/'site-ficticio.json';site.write_text(json.dumps({'site_origin':d['site_origin'],'api_url':''}))
        print('Demo fictícia:',root,flush=True)
        for profile in ('computador-1','computador-2'):
            env=native_environment(root/profile,REPO)
            env.update(DISPLAY=os.environ.get('DISPLAY',':0'),GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_USE_PORTAL='0',
                       INDE_SERVICES_DEMO_CONFIG=str(config),XDG_DATA_HOME=str(root/(profile+'-dados')),XDG_STATE_HOME=str(root/(profile+'-estado')),XDG_CACHE_HOME=str(root/(profile+'-cache')))
            print('Abrindo perfil limpo:',profile,flush=True)
            result=subprocess.run([str(REPO/'build-nativo/inde_services_studio'),str(site)],env=env)
            if result.returncode:return result.returncode
        return 0
    finally:
        provider.terminate()
        try:provider.wait(timeout=10)
        except subprocess.TimeoutExpired:provider.kill();provider.wait()

if __name__=='__main__':raise SystemExit(main())
