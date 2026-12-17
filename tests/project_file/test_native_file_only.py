"""Real input: directory import, default file actions, recovery inventory/export."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import time
import uuid

BASE = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(BASE))
from ambiente import native_environment

root = Path(sys.argv[1]).absolute()
root.mkdir(parents=True, exist_ok=False)
env = native_environment(root / 'profile', BASE)
env.update(GDK_BACKEND='x11', GSK_RENDERER='cairo', GTK_A11Y='none',
           GTK_USE_PORTAL='0', G_DEBUG='fatal-criticals', P5_TRANSPORT_BLOCKS='1',
           XDG_STATE_HOME=str(root/'state'), XDG_DATA_HOME=str(root/'data'),
           XDG_CACHE_HOME=str(root/'cache'))
subprocess.run([str(BASE/'build-nativo/inde_project_file_native_tests'), str(root/'fixture')], env=env, check=True)
source = root/'fixture/Original-sintetico.inde'
target, new, copied, exported = [root/name for name in ['Importado.inde', 'Novo.inde', 'Copia.inde', 'Recuperacao.inde']]
observation, hold, entered = [root/name for name in ['widgets.json', 'file-task-hold', 'file-task-entered']]
app = manager = log = None
checks = []


def inventory(folder):
    return {str(p.relative_to(folder)): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in folder.rglob('*') if p.is_file()}


original = inventory(source)


def observed():
    try: return json.loads(observation.read_text())
    except (FileNotFoundError, json.JSONDecodeError): return {}


def wait(predicate, why, timeout=40):
    until = time.monotonic()+timeout
    while time.monotonic()<until:
        if app.poll() is not None: raise RuntimeError('Aplicativo encerrou: '+why)
        state = observed()
        if predicate(state): return state
        time.sleep(.05)
    raise RuntimeError(why+': '+json.dumps(observed(), ensure_ascii=False)[:12000])


def input_(*args):
    subprocess.run(['xdotool', *map(str,args)], env=env, check=True, capture_output=True, timeout=10)


def controls(s, label=None, name=None):
    return [c for c in s.get('controls',[]) if c.get('mapped') and c.get('hittable') and c.get('sensitive')
            and ((label and c.get('label')==label) or (name and c.get('name')==name))]


def click(label=None, name=None):
    s = wait(lambda s: controls(s,label,name), 'Controle '+str(label or name))
    c = controls(s,label,name)[0]
    input_('mousemove','--window',c.get('window',s['window']),c['x']+c['width']//2,c['y']+c['height']//2,'click','1')


def check(value, message):
    if not value: raise AssertionError(message)
    checks.append(message)
    print('INDE-FILE-ONLY-CHECK '+message, flush=True)


def start(path, tag):
    global app, log
    observation.unlink(missing_ok=True)
    log = (root/(tag+'.log')).open('w')
    app = subprocess.Popen([str(BASE/'build-nativo/inde-especial'),'--arquivo-usabilidade',str(path),str(observation)],
                           env=env, stdout=log, stderr=log, start_new_session=True)
    s = wait(lambda s: 'window' in s, 'Janela')
    input_('windowactivate','--sync',s['window'])


def header():
    return next((c['label'] for c in observed().get('controls',[]) if c['name']=='native-project-file' and c.get('mapped')),None)


def chooser(title):
    def find(s):
        return next((d for d in s.get('native_dialogs',[]) if d.get('title')==title),None)
    s = wait(find, 'Seletor '+title)
    if not find(s).get('modal'):
        raise AssertionError('Seletor não protege a janela principal: '+title)
    return find(s)['window']


def choose(path, title):
    window = chooser(title)
    input_('windowactivate','--sync',window)
    input_('key','ctrl+l','ctrl+a')
    subprocess.run(['xclip','-selection','clipboard','-in'], input=str(path), text=True,
                   env=env, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=5)
    input_('key','ctrl+v')
    wait(lambda s:any(c.get('value')==str(path) and c.get('window')==window for c in s.get('controls',[])), 'Destino no seletor')
    wait(lambda s:any(c.get('value')==str(path) and c.get('focus') and c.get('window')==window for c in s.get('controls',[])), 'Caminho digitado com foco')
    input_('windowactivate','--sync',window)
    input_('key','--delay','100','Return')
    wait(lambda s:not any(d.get('title')==title for d in s.get('native_dialogs',[])), 'Seletor fechado')


def adopted(path):
    wait(lambda s:header()==path.name and not s.get('file_task',{}).get('active'), 'Arquivo adotado '+path.name)
    check(path.is_file() and not path.is_dir(), 'Arquivo regular adotado: '+path.name)


def document():
    wait(lambda s:s.get('objects') or controls(s,label='Uma obra transportável'), 'Documento disponível')
    if not observed().get('objects'): click(label='Uma obra transportável')
    wait(lambda s:s.get('objects') and not s.get('busy'), 'Documento na folha')


def quit_():
    input_('key','ctrl+q')
    if app.wait(timeout=40)!=0: raise RuntimeError('Falha ao encerrar')
    log.close()


try:
    with (root/'wm.log').open('w') as output:
        manager=subprocess.Popen(['xfwm4','--compositor=off'], env=env, stdout=output, stderr=output)
    time.sleep(.8)
    if manager.poll() is not None: raise RuntimeError('Gerenciador privado não iniciou')
    start(source,'cancel-import')
    window=chooser('Salvar projeto importado')
    input_('windowactivate','--sync',window);input_('key','Escape')
    wait(lambda s:not s.get('native_dialogs'), 'Importação cancelada')
    check(header() is None and inventory(source)==original, 'Cancelar abertura antiga não vincula nem altera a pasta')
    quit_()

    start(source,'import')
    choose(target,'Salvar projeto importado');adopted(target);document()
    check(inventory(source)==original, 'Importação preserva todos os bytes da origem')
    # Create a preserved, closed synthetic area and its descriptor. The test
    # only writes inside its own disposable profile, never an author project.
    meta=next((root/'state').rglob('session.json'));v=json.loads(meta.read_text())
    working=meta.parent/v['working']
    previous=meta.parent/('work-'+str(uuid.uuid4())+'.inde')
    shutil.copytree(working,previous)
    reserved=dict(v,working=previous.name)
    (meta.parent/('reserved-'+str(uuid.uuid4())+'.json')).write_text(json.dumps(reserved))
    before=inventory(previous)
    hold.write_text('reading\nConsultando áreas de recuperação\n');entered.unlink(missing_ok=True)
    input_('key','ctrl+alt+r')
    s=wait(lambda s:s.get('file_task',{}).get('operation')=='Consultando áreas de recuperação' and entered.exists(), 'Consulta no trabalhador')
    tick=s['observer_tick'];wait(lambda s:s.get('observer_tick',0)>tick+3, 'Janela responde à consulta')
    hold.unlink()
    click(name='native-recovery-copy-'+previous.name)
    check(inventory(previous)==before, 'Consulta de áreas não altera a recuperação')
    choose(exported,'Salvar projeto importado');adopted(exported);document()
    check(inventory(previous)==before, 'Importar recuperação preserva a área anterior')
    input_('key','ctrl+shift+s');click(label='Copiar com o histórico')
    choose(copied,'Salvar cópia transportável do mesmo projeto')
    wait(lambda s:copied.exists() and not s.get('file_task',{}).get('active'), 'Cópia concluída')
    check(copied.is_file() and header()==exported.name, 'Salvar cópia padrão produz arquivo e conserva o projeto ativo')
    input_('key','ctrl+n');choose(new,'Criar arquivo único INDE');adopted(new)
    input_('key','ctrl+o');choose(target,'Abrir arquivo único INDE');adopted(target);document()
    check(inventory(source)==original, 'Novo, Abrir e Salvar cópia não reativam gravação na pasta antiga')
    input_('key','ctrl+alt+i');chooser('Importar projeto antigo em pasta');input_('key','Escape')
    wait(lambda s:not s.get('native_dialogs'), 'Seletor antigo cancelado')
    check(header()==target.name, 'Importação explícita pode ser cancelada mantendo o arquivo ativo')
    quit_()
    start(target,'reopen');adopted(target);document()
    check(inventory(source)==original, 'Reabertura do arquivo importado conserva a origem')
    quit_()
    criticals=['Gtk-CRITICAL','Gdk-CRITICAL','GLib-GObject-CRITICAL']
    check(not any(marker in p.read_text() for p in root.glob('*.log') for marker in criticals), 'Percurso sem erros críticos GTK')
    (root/'resultado.json').write_text(json.dumps({'passed':checks},ensure_ascii=False,indent=2)+'\n')
finally:
    hold.unlink(missing_ok=True)
    if app and app.poll() is None:
        try:
            subprocess.run(['import','-window','root',str(root/'falha.png')],env=env,capture_output=True,timeout=5)
        except (OSError,subprocess.TimeoutExpired): pass
        os.killpg(app.pid,signal.SIGKILL);app.wait(timeout=10)
    if log and not log.closed: log.close()
    if manager and manager.poll() is None: manager.terminate();manager.wait(timeout=10)
