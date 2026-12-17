"""Real input: empty ancestors and exactly one section per creation gesture."""
import json,os,shutil,signal,sqlite3,subprocess,sys,time
from pathlib import Path
BASE=Path(__file__).resolve().parents[2];sys.path.insert(0,str(BASE))
from ambiente import native_environment
root=Path(sys.argv[1]).absolute();root.mkdir(parents=True,exist_ok=False)
launcher=os.environ.get('INDE_KEYS_LAUNCHER')
env=dict(os.environ) if launcher else native_environment(root/'profile',BASE)
binary=Path(launcher).resolve() if launcher else BASE/'build-nativo/inde-especial'
env.update(GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_A11Y='none',GTK_USE_PORTAL='0',G_DEBUG='fatal-criticals',XDG_STATE_HOME=str(root/'state'),XDG_CONFIG_HOME=str(root/'config'),XDG_DATA_HOME=str(root/'data'),XDG_CACHE_HOME=str(root/'cache'))
model=os.environ.get('INDE_HIERARCHY_MODEL')
if model:
    (root/'fixture').mkdir();shutil.copyfile(model,root/'fixture/Projeto.inde')
else:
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
def open_document(name):
    click(name='writing-library');click(label=name);click(name='specialty-text')
    wait(lambda s:any(c.get('value')==name for c in controls(s,name='writing-title')),'Documento '+name)
try:
    with (root/'wm.log').open('w') as out:wm=subprocess.Popen(['xfwm4','--compositor=off'],env=env,stdout=out,stderr=out)
    time.sleep(.7);start('create');click(name='specialty-text')
    open_document('Rascunho livre')
    expected='';count=0
    for i in range(5):
        value='I'+str(i);expected+='\n'+value
        x('key','--delay',0,'ctrl+Return','type','--clearmodifiers','--delay',0,value)
        s=wait(lambda s:s.get('content')==expected,'Criacao irma e escrita imediata '+str(i))
        count+=1
        check(len(s['narrative']['sections'])==count and len(path(s))==1,'Gesto de criar irma '+str(i)+' produz exatamente uma secao')
    for i in range(4):
        value='F'+str(i);expected+='\n'+value
        x('key','--delay',0,'ctrl+alt+Return','type','--clearmodifiers','--delay',0,value)
        s=wait(lambda s:s.get('content')==expected,'Criacao filha e escrita imediata '+str(i))
        count+=1
        check(len(s['narrative']['sections'])==count and len(path(s))==i+2,'Gesto de criar filha '+str(i)+' produz exatamente uma subsecao')
    x('keydown','Control_L','keydown','Return');time.sleep(1.1);x('keyup','Return','keyup','Control_L');time.sleep(.7)
    s=state();count+=1
    check(len(s['narrative']['sections'])==count,'Manter Ctrl Enter pressionado cria somente uma secao')
    screenshot('criacao.png')
    open_document('Pai sem texto próprio');parent_id=section('Pai sem prosa')
    original=state()['content'];old_ids=[p['paragraph'] for p in state()['objects']['paragraphs']]
    point('Dentro.',2);x('key','alt+Up')
    s=wait(lambda s:path(s)==['Raiz do contêiner','Pai sem prosa'],'Subir sem ignorar pai sem prosa')
    check(s['content']==original and s['cursor']==8,'Alt cima entra no pai sem campo proprio antes de chegar a raiz')
    click(name='writing-undo');wait(lambda s:path(s)==['Raiz do contêiner','Pai sem prosa','Filha com prosa'],'Desfazer promocao ao pai')
    click(name='narrative-input-'+parent_id);x('type','--clearmodifiers','--delay',0,'Pai.')
    s=wait(lambda s:s.get('content')=='Raiz.\nPai.\nDentro.\nResto.','Escrever diretamente no pai sem prosa')
    check(len(s['narrative']['sections'])==3 and path(s)==['Raiz do contêiner','Pai sem prosa'],'Entrada no cabecalho cria paragrafo no pai e conserva as tres secoes')
    check(all(any(p['paragraph']==old and p['text']==text for p in s['objects']['paragraphs']) for old,text in zip(old_ids,['Raiz.','Dentro.','Resto.'])),'Criar escrita propria no pai conserva identidades dos blocos existentes')
    screenshot('pai-com-escrita.png')
    x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar escrita do pai')
    open_document('Cabeçalho vazio — irmãs');empty_id=section('Vazia preservada')
    click(name='narrative-input-'+empty_id);before_delete=state()['content'];x('key','Delete');time.sleep(.3)
    check(state()['content']==before_delete and len(state()['narrative']['sections'])==2,'Delete na entrada vazia nao apaga texto da secao vizinha')
    x('key','BackSpace');wait(lambda s:len(s.get('narrative',{}).get('sections',[]))==1,'Backspace na entrada retira apenas agrupamento')
    check(state()['content']==before_delete,'Backspace na entrada vazia remove somente a secao')
    click(name='writing-undo');wait(lambda s:len(s.get('narrative',{}).get('sections',[]))==2,'Desfazer retirada da secao vazia')
    click(name='narrative-input-'+empty_id);x('type','--clearmodifiers','--delay',0,'Nova.')
    s=wait(lambda s:s.get('content')=='Nova.\nVizinha.','Escrever na irma vazia coincidente')
    check(len(s['narrative']['sections'])==2 and path(s)==['Vazia preservada'],'Cabecalho vazio escreve na propria secao sem criar irma duplicada')
    x('key','--delay',0,'ctrl+Return','type','--clearmodifiers','--delay',0,'Irma.')
    s=wait(lambda s:s.get('content')=='Nova.\nIrma.\nVizinha.','Criar irma apos recuperar escrita vazia')
    check(len(s['narrative']['sections'])==3,'Atalho apos escrever no cabecalho cria somente uma nova irma')
    x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar cabecalho vazio')
    x('key','ctrl+q');check(app.wait(timeout=60)==0,'Encerramento normal');log.close()
    start('reopen');open_document('Cabeçalho vazio — irmãs')
    check(state()['content']=='Nova.\nIrma.\nVizinha.' and len(state()['narrative']['sections'])==3,'Reabrir conserva escrita da secao vazia sem duplicacao')
    open_document('Pai sem texto próprio')
    check(state()['content']=='Raiz.\nPai.\nDentro.\nResto.' and len(state()['narrative']['sections'])==3,'Reabrir conserva pai filho e escrita propria')
    x('key','ctrl+q');check(app.wait(timeout=60)==0,'Segundo encerramento normal');log.close()
    check(not any(t in (root/'create.log').read_text() for t in ['Gtk-CRITICAL','Gdk-CRITICAL','GLib-GObject-CRITICAL']),'Sem criticos GTK')
    check(not any(t in (root/'reopen.log').read_text() for t in ['Gtk-CRITICAL','Gdk-CRITICAL','GLib-GObject-CRITICAL']),'Sem criticos GTK na reabertura')
    (root/'resultado.json').write_text(json.dumps({'passed':passed},ensure_ascii=False,indent=2)+'\n')
except Exception:
    (root/'falha.json').write_text(json.dumps(state(),ensure_ascii=False,indent=2))
    if app and app.poll() is None:screenshot('falha.png')
    raise
finally:
    if app and app.poll() is None:os.killpg(app.pid,signal.SIGTERM);app.wait(timeout=10)
    if log and not log.closed:log.close()
    if wm and wm.poll() is None:wm.terminate();wm.wait(timeout=10)
