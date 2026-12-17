"""Conferência focal dos widgets reais de catálogo misto e correção de endereço."""
import argparse,json,os,shutil,subprocess,sys
from pathlib import Path
REPO=Path(__file__).resolve().parents[2];sys.path.insert(0,str(REPO))
from ambiente import native_environment
p=argparse.ArgumentParser(description=__doc__);p.add_argument('fixture',type=Path);p.add_argument('output',type=Path);a=p.parse_args();out=a.output.resolve();out.mkdir(parents=True,exist_ok=False);project=out/'amostra/Biblioteca.inde';shutil.copytree(a.fixture/'Biblioteca.inde',project)
env=native_environment(out/'perfil',REPO);env.update(G_DEBUG='fatal-criticals',GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_USE_PORTAL='0',GTK_A11Y='none',XDG_STATE_HOME=str(out/'estado'),XDG_DATA_HOME=str(out/'dados'),XDG_CACHE_HOME=str(out/'cache'))
r=subprocess.run([str(REPO/'build-nativo/inde_site_ui_smoke'),str(project),str(out)],env=env,cwd=REPO,capture_output=True,text=True,timeout=75);(out/'gtk.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stderr;assert 'CRITICAL' not in r.stderr,r.stderr;assert json.loads((out/'resultado.json').read_text())['passed'];print('GTK: seleção, descartar, corrigir endereço, salvar e gerar novel + comic passaram.')
