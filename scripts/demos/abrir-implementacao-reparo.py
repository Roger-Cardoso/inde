#!/usr/bin/env python3
"""Open/continue an isolated native IR-01 demo; never chooses an authorial project."""
import json,os,shutil,sys,tempfile
from pathlib import Path
script=Path(__file__).resolve()
packaged=(script.parent/'bin/inde').is_file()
base=script.parent if packaged else script.parents[2]
models=base if packaged else base/'entregas/Implementacao-e-Reparo-IR01/demonstracao'
if any(a not in ('--nova','--outro-projeto') for a in sys.argv[1:]):raise SystemExit('Use --nova ou --outro-projeto; esta entrada abre apenas dados fictícios.')
runs=models/'testes';runs.mkdir(parents=True,exist_ok=True)
current=runs/'atual.json';run=None
if '--nova' not in sys.argv and current.is_file():
 try:
  candidate=Path(json.loads(current.read_text())['pasta']).resolve()
  if candidate.parent==runs.resolve() and (candidate/'Projeto-A.inde').is_file():run=candidate
 except (OSError,ValueError,KeyError,TypeError):pass
if run is None:
 run=Path(tempfile.mkdtemp(prefix='ir01-',dir=runs))
 for original,name in [('DEMONSTRACAO.inde','Projeto-A.inde'),('OUTRO-PROJETO.inde','Projeto-B.inde')]:shutil.copyfile(models/original,run/name)
 config=run/'perfil/config/inde';config.mkdir(parents=True,exist_ok=True)
 if (models/'dictionaries.json').is_file():shutil.copyfile(models/'dictionaries.json',config/'dictionaries.json')
 temporary=current.with_suffix('.tmp');temporary.write_text(json.dumps({'pasta':str(run)},ensure_ascii=False));temporary.replace(current)
profile=run/'perfil'
if packaged:
 resources=base/'share/inde';sys.path.insert(0,str(resources));from ambiente import native_environment
 env=native_environment(profile/'config',resources);launcher=base/'bin/inde-especial'
else:
 sys.path.insert(0,str(base));from ambiente import native_environment
 env=native_environment(profile,base);launcher=base/'build-nativo/inde-especial'
for key,leaf in [('XDG_CONFIG_HOME','config'),('XDG_DATA_HOME','dados'),('XDG_STATE_HOME','estado'),('XDG_CACHE_HOME','cache')]:env[key]=str(profile/leaf)
project=run/('Projeto-B.inde' if '--outro-projeto' in sys.argv else 'Projeto-A.inde')
print('Demonstração nativa fictícia — retomando:',project,flush=True)
os.execve(launcher,[str(launcher),str(project)],env)
