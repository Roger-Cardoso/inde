#!/usr/bin/env python3
"""Abre uma amostra fictícia de ordem de leitura, percursos e projeção narrativa."""
import argparse,json,os
from pathlib import Path
import subprocess,sys,time
REPO=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(REPO))
from ambiente import native_environment
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--pasta',type=Path,default=REPO/'docs/validacao/evidencias-marcos-na-face-2026-12-05'/('demo-'+time.strftime('%Y%m%d-%H%M%S')))
p.add_argument('--conferir',action='store_true')
p.add_argument('--conferir-marcos',action='store_true')
a=p.parse_args();root=a.pasta.resolve();root.mkdir(parents=True,exist_ok=False)
env=native_environment(root/'perfil',REPO)
env.update(XDG_STATE_HOME=str(root/'estado'),XDG_CACHE_HOME=str(root/'cache'),XDG_DATA_HOME=str(root/'dados'))
with (root/'fixture.log').open('w') as log:
 subprocess.run([str(REPO/'build-nativo/inde_visual_planning_tests'),str(root/'amostra')],env=env,stdout=log,stderr=log,check=True)
fixture=json.loads((root/'amostra/fixture.json').read_text())
env.update(GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_USE_PORTAL='0');env.setdefault('DISPLAY',':0')
command=[sys.executable,str(REPO/('tests/project_file/check_face_points.py' if a.conferir_marcos else 'tests/project_file/check_visual_planning.py')),str(root)] if (a.conferir or a.conferir_marcos) else [str(REPO/'build-nativo/inde-especial'),'--visual-planning-studio',fixture['project'],str(root/'widgets.json')]
print('Projeto fictício:',fixture['project'],flush=True)
raise SystemExit(subprocess.run(command,env=env,cwd=REPO).returncode)
