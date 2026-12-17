"""Real input: last-block movement reserves a fresh blank without adopting neighbors."""
import json,os,shutil,signal,sqlite3,subprocess,sys,time
from pathlib import Path
BASE=Path(__file__).resolve().parents[2];sys.path.insert(0,str(BASE))
from ambiente import native_environment
root=Path(sys.argv[1]).absolute();root.mkdir(parents=True,exist_ok=False)
launcher=os.environ.get('INDE_KEYS_LAUNCHER')
env=dict(os.environ) if launcher else native_environment(root/'profile',BASE)
binary=Path(launcher).resolve() if launcher else BASE/'build-nativo/inde-especial'
env.update(GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_A11Y='none',GTK_USE_PORTAL='0',G_DEBUG='fatal-criticals',XDG_STATE_HOME=str(root/'state'),XDG_CONFIG_HOME=str(root/'config'),XDG_DATA_HOME=str(root/'data'),XDG_CACHE_HOME=str(root/'cache'))
subprocess.run([str(BASE/'build-nativo/inde_narrative_sections_tests'),str(root/'fixture')],env=env,check=True)
packet=root/'fixture/Projeto.inde';observer=root/'widgets.json';app=wm=log=None;passed=[]
def state():
    try:return json.loads(observer.read_text())
    except (FileNotFoundError,json.JSONDecodeError):return {}
def wait(test,why,timeout=40):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        if app.poll() is not None:raise RuntimeError('Aplicativo encerrou: '+why)
        s=state()
        if test(s):return s
        time.sleep(.07)
    raise RuntimeError(why+'; cursor='+str(state().get('cursor'))+'; contexto='+str(state().get('narrative')))
def x(*args):subprocess.run(['xdotool',*map(str,args)],env=env,check=True,capture_output=True,timeout=10)
def controls(s,name=None,label=None):return [c for c in s.get('controls',[]) if c.get('mapped') and c.get('hittable') and c.get('sensitive') and ((name and c['name']==name) or (label and c['label']==label))]
def click(name=None,label=None):
    last=None;tick=None;stable=0
    def ready(s):
        nonlocal last,tick,stable
        found=controls(s,name,label)
        if not found or tick==s.get('observer_tick'):return False
        tick=s.get('observer_tick');c=found[0];coords=tuple(c[k] for k in ['x','y','width','height'])
        stable=stable+1 if last==coords else 0;last=coords;return stable>=2
    s=wait(ready,'Controle '+str(name or label));c=controls(s,name,label)[0]
    x('mousemove','--window',c.get('window',s['window']),c['x']+c['width']//2,c['y']+c['height']//2,'click',1)
def point(text,offset=0,end=False):
    s=wait(lambda s:any(p['text']==text for p in s.get('objects',{}).get('paragraphs',[])),'Bloco '+text)
    p=next(p for p in s['objects']['paragraphs'] if p['text']==text)
    click(name='writing-paragraph-'+p['paragraph']);x('key','End' if end else 'Home')
    if offset:x('key','--repeat',offset,'Right')
    lines=s['content'].split('\n');row=lines.index(text)
    expected=sum(len(line)+1 for line in lines[:row])+(len(text) if end else offset)
    wait(lambda s:s.get('cursor')==expected and s.get('bound')==expected,'Cursor no bloco '+text)
    return p['paragraph']
def check(condition,label):
    if not condition:raise AssertionError(label)
    passed.append(label);print('INDE-KEYS-CHECK '+label,flush=True)
def path(s):return s.get('narrative',{}).get('path',[])
def visual_text(s):
    obj=s.get('objects',{});paragraphs={p['id']:p['text'] for p in obj.get('paragraphs',[])}
    return [paragraphs[i] for i in obj.get('visual_order',[]) if i in paragraphs]
def start(tag):
    global app,log
    observer.unlink(missing_ok=True);log=(root/(tag+'.log')).open('w')
    app=subprocess.Popen([str(binary),'--arquivo-usabilidade',str(packet),str(observer)],env=env,stdout=log,stderr=log,start_new_session=True)
    # Resize before requiring a library item to be hittable. New fixtures can
    # put its card below the initial small window's fold.
    s=wait(lambda s:'window' in s and not s.get('file_task',{}).get('active') and (s.get('objects') or any(c.get('mapped') and c.get('label')=='Teclado — seções' for c in s.get('controls',[]))),'Projeto aberto')
    x('windowactivate','--sync',s['window']);x('windowsize',s['window'],1500,1100)
    if not s.get('objects'):click(label='Teclado — seções')
    wait(lambda s:bool(s.get('objects')),'Folha aberta')
def screenshot(name):
    time.sleep(.5);subprocess.run(['import','-window','root',str(root/name)],env=env,check=True,timeout=10)
def focused(s,name):return any(w['name']==name for w in s.get('focus_path',[]))
def section(name):return next(v['id'] for v in state()['narrative']['sections'] if v['name']==name)
def rows(s):return s.get('objects',{}).get('paragraphs',[])
def ids(s):return {p['paragraph']:p['text'] for p in rows(s)}
def blank(s):return next(p for p in rows(s) if p['text']=='')
def open_document(name):
    click(name='writing-library')
    for _ in range(30):
        s=wait(lambda s:any(c.get('mapped') and c.get('label')==name for c in s.get('controls',[])),'Cartao '+name)
        card=next(c for c in s['controls'] if c.get('mapped') and c.get('label')==name)
        if card.get('hittable'):break
        x('mousemove','--window',s['window'],600,650,'click',4 if card['y']<250 else 5);time.sleep(.12)
    click(label=name);click(name='specialty-text')
    wait(lambda s:any(c.get('value')==name for c in controls(s,name='writing-title')),'Documento '+name)
try:
    with (root/'wm.log').open('w') as out:wm=subprocess.Popen(['xfwm4','--compositor=off'],env=env,stdout=out,stderr=out)
    time.sleep(.7);start('create');open_document('Último bloco — seção')
    root_scope=section('Seção de origem');original=ids(state());moved=point('Alvo.',2);neighbor=next(k for k,v in original.items() if v=='Vizinho.')
    x('key','alt+Down');s=wait(lambda s:s.get('content')=='\nVizinho.\nAlvo.' and s.get('cursor')==12,'Mover ultimo bloco da raiz')
    root_blank=blank(s)['paragraph']
    check(root_blank not in original and ids(s)[moved]=='Alvo.' and ids(s)[neighbor]=='Vizinho.','Raiz recebe vazio novo sem reutilizar IDs dos blocos existentes')
    check(not path(s) and visual_text(s)==s['content'].split('\n'),'Cursor permanece no bloco movido fora da raiz')
    point('Vizinho.');check(not path(state()),'Raiz esvaziada nao captura o vizinho seguinte')
    click(name='writing-paragraph-'+root_blank);x('key','Home');wait(lambda s:s.get('cursor')==0 and path(s)==['Seção de origem'],'Vazio pertence a raiz')
    check(True,'Novo vazio e um campo real de escrita da secao de origem')
    click(name='writing-undo');wait(lambda s:s.get('content')=='Alvo.\nVizinho.','Desfazer movimento e reserva juntos')
    check(ids(state())==original,'Um desfazer restaura texto e IDs e retira o vazio criado')
    click(name='writing-redo');s=wait(lambda s:s.get('content')=='\nVizinho.\nAlvo.','Refazer reserva')
    check(blank(s)['paragraph']==root_blank,'Refazer conserva o ID do vazio reservado')
    point('Alvo.',2);x('key','alt+Down');time.sleep(.3)
    check(state()['content']=='\nVizinho.\nAlvo.' and len(rows(state()))==3,'Mover novamente o orfao no fim nao cria vazios extras')
    screenshot('raiz-reservada.png');x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar raiz reservada')
    open_document('Último bloco — subseção');child_scope=section('Subseção de origem');child_original=ids(state());child_moved=point('Alvo.',2)
    x('key','alt+Up');s=wait(lambda s:s.get('content')=='Alvo.\nAntes.\n\nDepois.' and s.get('cursor')==2,'Subir ultimo bloco da subsecao')
    child_up_blank=blank(s)['paragraph']
    check(child_up_blank not in child_original and path(s)==['Pai'] and ids(s)[child_moved]=='Alvo.','Subsecao recebe vazio proprio ao subir seu ultimo bloco')
    point('Depois.');check(path(state())==['Pai'],'Subsecao vazia nao captura o bloco seguinte ao subir')
    click(name='writing-paragraph-'+child_up_blank);x('key','Home');wait(lambda s:path(s)==['Pai','Subseção de origem'],'Vazio da subsecao ao subir')
    check(True,'Vazio criado ao subir conserva a hierarquia da subsecao')
    click(name='writing-undo');wait(lambda s:s.get('content')=='Antes.\nAlvo.\nDepois.','Desfazer subida')
    check(ids(state())==child_original,'Desfazer subida remove somente o vazio novo')
    point('Alvo.',2);x('key','alt+Down');s=wait(lambda s:s.get('content')=='Antes.\n\nDepois.\nAlvo.' and s.get('cursor')==18,'Descer ultimo bloco da subsecao')
    child_down_blank=blank(s)['paragraph']
    check(child_down_blank not in child_original and path(s)==['Pai'],'Subsecao recebe vazio proprio ao descer seu ultimo bloco')
    point('Depois.');check(path(state())==['Pai'],'Subsecao vazia nao captura o bloco seguinte ao descer')
    click(name='writing-paragraph-'+child_down_blank);x('key','Home');wait(lambda s:path(s)==['Pai','Subseção de origem'],'Vazio da subsecao ao descer')
    check(True,'Vazio criado ao descer pertence a mesma subsecao')
    screenshot('subsecao-reservada.png');x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar subsecao reservada')
    open_document('Último bloco — vazio');empty_scope=section('Seção vazia');empty_source=rows(state())[0]['paragraph']
    click(name='writing-paragraph-'+empty_source);x('key','Home','alt+Down');s=wait(lambda s:s.get('content')=='\n' and s.get('cursor')==1 and not path(s),'Mover unico bloco vazio')
    replacement=next(p['paragraph'] for p in rows(s) if p['paragraph']!=empty_source)
    check(len(rows(s))==2 and all(p['text']=='' for p in rows(s)),'Mover um bloco vazio tambem cria substituto com ID independente')
    click(name='writing-paragraph-'+replacement);x('key','Home');wait(lambda s:path(s)==['Seção vazia'],'Vazio substituto e da origem')
    check(True,'Bloco vazio movido e substituto possuem pertencimentos distintos')
    x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar vazios distintos')
    x('key','ctrl+q');check(app.wait(timeout=60)==0,'Encerramento normal');log.close()
    start('reopen');open_document('Último bloco — seção')
    check(state()['content']=='\nVizinho.\nAlvo.' and blank(state())['paragraph']==root_blank,'Reabrir conserva o vazio da raiz e seu ID')
    point('Vizinho.');check(not path(state()),'Reabrir conserva o vizinho fora da raiz esvaziada')
    open_document('Último bloco — subseção')
    check(state()['content']=='Antes.\n\nDepois.\nAlvo.' and blank(state())['paragraph']==child_down_blank,'Reabrir conserva vazio e ID da subsecao')
    point('Depois.');check(path(state())==['Pai'],'Reabrir conserva o vizinho fora da subsecao esvaziada')
    x('key','ctrl+q');check(app.wait(timeout=60)==0,'Segundo encerramento normal');log.close()
    for name in ['create.log','reopen.log']:check(not any(t in (root/name).read_text() for t in ['Gtk-CRITICAL','Gdk-CRITICAL','GLib-GObject-CRITICAL']),'Sem criticos em '+name)
    (root/'resultado.json').write_text(json.dumps({'passed':passed},ensure_ascii=False,indent=2)+'\n')
except Exception:
    (root/'falha.json').write_text(json.dumps(state(),ensure_ascii=False,indent=2))
    if app and app.poll() is None:screenshot('falha.png')
    raise
finally:
    if app and app.poll() is None:os.killpg(app.pid,signal.SIGTERM);app.wait(timeout=10)
    if log and not log.closed:log.close()
    if wm and wm.poll() is None:wm.terminate();wm.wait(timeout=10)
