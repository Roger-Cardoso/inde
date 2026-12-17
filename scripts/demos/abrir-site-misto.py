#!/usr/bin/env python3
"""Abre uma biblioteca fictícia com a mesma Obra em novel e comic."""
import argparse,hashlib,json,os,subprocess,sys,time
from pathlib import Path
REPO=Path(__file__).resolve().parents[2];sys.path.insert(0,str(REPO))
from ambiente import native_environment
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--pasta',type=Path,default=REPO/'docs/validacao/evidencias-sites-mistos-2026-12-05'/('demo-'+time.strftime('%Y%m%d-%H%M%S')));p.add_argument('--preparar',action='store_true');p.add_argument('--site',action='store_true',help='Abre a prévia do site no navegador em vez do Projeto');a=p.parse_args();root=a.pasta.resolve();root.mkdir(parents=True,exist_ok=False)
env=native_environment(root/'perfil',REPO);env.update(XDG_STATE_HOME=str(root/'estado'),XDG_DATA_HOME=str(root/'dados'),XDG_CACHE_HOME=str(root/'cache'))
with (root/'fixture.log').open('w') as log:subprocess.run([str(REPO/'build-nativo/inde_site_publication_tests'),str(root/'amostra')],env=env,stdout=log,stderr=log,check=True)
source=root/'amostra/misto.json';site=root/'geracao/site';subprocess.run([str(REPO/'build-nativo/inde_web_bridge'),'--gerar-literario',str(source),str(site),str(REPO/'recursos'),hashlib.sha256(source.read_bytes()).hexdigest()],env=env,check=True)
project=root/'Biblioteca-mista.inde';subprocess.run([str(REPO/'build-nativo/inde_project_file'),'converter-blocos',str(root/'amostra/Biblioteca.inde'),str(project)],env=env,check=True,capture_output=True)
(root/'DEMONSTRACAO.json').write_text(json.dumps(dict(project=str(project),site=str(site),synthetic=True,remote_writes=False),indent=2)+'\n');print('Projeto fictício:',project,flush=True);print('Site misto:',site,flush=True)
if not a.preparar:
 if a.site:
  subprocess.run([str(REPO/'build-nativo/inde_web_bridge'),'--servir-previa',str(site),str(root/'geracao/previa-servidor.json')],env=env,check=True)
 else:
  env.update(GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_USE_PORTAL='0');env.setdefault('DISPLAY',':0');raise SystemExit(subprocess.run([str(REPO/'build-nativo/inde-especial'),str(project)],env=env).returncode)
