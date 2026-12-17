"""Actual relocated Linux delivery: hashes, demo entry, editing, save and quit."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import sqlite3
import subprocess
import sys
import time

package=Path(sys.argv[1]).resolve();root=Path(sys.argv[2]).resolve()
root.mkdir(parents=True,exist_ok=False)
env=dict(os.environ,GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_A11Y='none',
         GTK_USE_PORTAL='0',G_DEBUG='fatal-criticals',PYTHONDONTWRITEBYTECODE='1')
for key,leaf in [('XDG_CONFIG_HOME','config'),('XDG_STATE_HOME','state'),
                 ('XDG_DATA_HOME','data'),('XDG_CACHE_HOME','cache')]:env[key]=str(root/leaf)
manifest=json.loads((package/'MANIFESTO.json').read_text())
for name,digest in manifest['files'].items():
    assert hashlib.sha256((package/name).read_bytes()).hexdigest()==digest,name
assert (package/'bin/inde-especial').open('rb').read(4)==b'\x7fELF'
assert os.access(package/'bin/inde-especial',os.X_OK)
probe=subprocess.run([str(package/'bin/inde'),'--verificar-servicos'],env=env,
                     capture_output=True,text=True,timeout=30)
(root/'servicos.json').write_text(probe.stdout+probe.stderr)
assert probe.returncode==0,probe.stdout+probe.stderr
app=wm=log=None;passed=['Manifesto completo e ELF compilado conferidos',
                       'Entrada instalada localiza recursos e diagnosticos']
def x(*args):return subprocess.run(['xdotool',*map(str,args)],env=env,capture_output=True,text=True,check=True,timeout=10).stdout
def wait(test,why,timeout=40):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        if app.poll() is not None:raise RuntimeError('Aplicativo encerrou: '+why)
        result=test()
        if result:return result
        time.sleep(.08)
    raise RuntimeError(why)
observer=root/'widgets.json'
def state():
    try:return json.loads(observer.read_text())
    except (FileNotFoundError,json.JSONDecodeError):return {}
def controls(name=None,label=None):
    return [c for c in state().get('controls',[]) if c.get('mapped') and c.get('hittable') and c.get('sensitive') and
            ((name and c['name']==name) or (label and c['label']==label))]
def click(name=None,label=None):
    wait(lambda:controls(name,label),'Controle '+str(name or label));time.sleep(.25)
    c=controls(name,label)[0]
    x('mousemove','--window',c.get('window',state()['window']),c['x']+c['width']//2,c['y']+c['height']//2,'click',1)
def screenshot(name):
    subprocess.run(['import','-window','root',str(root/name)],env=env,check=True,timeout=10)
try:
    with (root/'wm.log').open('w') as output:wm=subprocess.Popen(['xfwm4','--compositor=off'],env=env,stdout=output,stderr=output)
    time.sleep(.7)
    log=(root/'demo.log').open('w')
    previous=set((package/'testes').glob('*')) if (package/'testes').exists() else set()
    app=subprocess.Popen([str(package/'Abrir-INDE-Seções')],env=env,stdout=log,stderr=log,start_new_session=True)
    def window():
        r=subprocess.run(['xdotool','search','--onlyvisible','--pid',str(app.pid),'--name','INDE'],env=env,capture_output=True,text=True)
        return r.stdout.splitlines()[0] if r.returncode==0 and r.stdout.strip() else None
    win=wait(window,'Janela da entrada de demonstracao')
    x('windowactivate','--sync',win);time.sleep(1);screenshot('entrada-demonstracao.png')
    x('key','ctrl+q');assert app.wait(timeout=60)==0;log.close()
    created=set((package/'testes').glob('*'))-previous
    assert len(created)==1
    run=created.pop();assert (run/'Projeto.inde').is_file() and (run/'perfil').is_dir()
    shutil.move(str(run),root/'demonstracao-isolada')
    passed.append('Entrada de demonstracao abre o binario e encerra com copia e perfil isolados')
    packet=root/'Edicao.inde';shutil.copyfile(package/'DEMONSTRACAO.inde',packet)
    log=(root/'edicao.log').open('w')
    app=subprocess.Popen([str(package/'bin/inde'),'--arquivo-usabilidade',str(packet),str(observer)],env=env,stdout=log,stderr=log,start_new_session=True)
    s=wait(lambda:state() if 'window' in state() and controls(label='Rascunho livre') else None,'Biblioteca instalada')
    x('windowactivate','--sync',s['window']);x('windowsize',s['window'],1500,1100)
    click(label='Dividir e unir — laboratório');click(name='specialty-text')
    paragraph=wait(lambda:next((p for p in state().get('objects',{}).get('paragraphs',[]) if p['text']=='Lembrança da festa.'),None),'Segundo paragrafo do laboratorio')
    click(name='writing-paragraph-'+paragraph['paragraph']);x('key','Home')
    wait(lambda:state().get('cursor')==len('Árvore na cozinha.\n'),'Fronteira de divisao instalada')
    head=wait(lambda:next((c for c in state().get('controls',[]) if c['name'].startswith('narrative-title-') and c.get('value')=='Uma cena' and c.get('hittable')),None),'Cabecalho do laboratorio')
    x('mousemove','--window',state()['window'],head['x']+head['width']//2,head['y']+head['height']//2,'click',3)
    click(label='Dividir no cursor…')
    wait(lambda:controls(name='narrative-structure-summary'),'Previa instalada');time.sleep(.8)
    screenshot('previa-instalada.png');click(label='Cancelar')
    wait(lambda:not controls(name='narrative-structure-summary'),'Cancelar previa instalada')
    passed.append('Comando estrutural e previa visivel funcionam no pacote instalado')
    click(name='writing-library')
    click(label='Rascunho livre');click(name='specialty-text')
    target=wait(lambda:next((c['name'] for c in state().get('controls',[]) if c['name'].startswith('writing-paragraph-') and c.get('hittable')),None),'Folha instalada')
    click(name=target);x('type','--clearmodifiers','--delay',15,'Entrega nativa SN-02.')
    wait(lambda:state().get('content')=='Entrega nativa SN-02.' and any(c['name'].startswith('narrative-title-') for c in state().get('controls',[])),'Escrita instalada e secao automatica')
    screenshot('edicao-instalada.png');x('key','ctrl+s')
    wait(lambda:not state().get('file_task',{}).get('active'),'Salvar instalado')
    x('key','ctrl+q');assert app.wait(timeout=60)==0;log.close()
    cli=Path(__file__).resolve().parents[2]/'build-nativo/inde_project_file'
    subprocess.run([str(cli),'reabrir',str(packet),str(root/'confirmed')],env=env,check=True,capture_output=True)
    with sqlite3.connect(f'file:{root}/confirmed/data/project.sqlite3?mode=ro',uri=True) as db:
        assert db.execute('PRAGMA integrity_check').fetchone()[0]=='ok'
        assert db.execute("SELECT content FROM documents WHERE title='Rascunho livre'").fetchone()[0]=='Entrega nativa SN-02.'
    passed.append('Pacote deslocado com espacos edita, cria secao, salva e reabre arquivo integro')
    for name in ['demo.log','edicao.log']:
        data=(root/name).read_text();assert not any(s in data for s in ['Gtk-CRITICAL','Gdk-CRITICAL','GLib-GObject-CRITICAL']),name
    passed.append('Dois encerramentos normais sem criticos GTK')
    (root/'resultado.json').write_text(json.dumps({'passed':passed,'manifest_files':len(manifest['files'])},ensure_ascii=False,indent=2)+'\n')
    print(json.dumps({'passed':passed,'manifest_files':len(manifest['files'])},ensure_ascii=False))
finally:
    if app and app.poll() is None:os.killpg(app.pid,signal.SIGTERM);app.wait(timeout=10)
    if log and not log.closed:log.close()
    if wm and wm.poll() is None:wm.terminate();wm.wait(timeout=10)
