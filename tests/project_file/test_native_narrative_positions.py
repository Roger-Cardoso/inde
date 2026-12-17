"""Real input: cleaning a blank in Text preserves a returnable section slot."""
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
    time.sleep(.7);start('create')
    records=[]
    for name,scope_name,prefix,expected,context in [
        ('Último bloco — seção','Seção de origem','', 'Vizinho.\nAlvo.', ['Seção de origem']),
        ('Último bloco — subseção','Subseção de origem','Antes.\n', 'Antes.\nDepois.\nAlvo.', ['Pai','Subseção de origem'])]:
        open_document(name);scope=section(scope_name);point('Alvo.',2);x('key','alt+Down')
        s=wait(lambda s:s.get('content')==prefix+'\n'+('Vizinho.' if not prefix else 'Depois.')+'\nAlvo.','Reserva inicial')
        filler=blank(s)['paragraph'];before_count=len(s['narrative']['sections'])
        click(name='specialty-text');click(name='editor-clean-reading');click(name='writing-paragraph-'+filler);x('key','Home','Delete')
        s=wait(lambda s:s.get('content')==expected,'Apagar linha reservada pela especialidade Texto')
        check(len(s['narrative']['sections'])==before_count,'Limpar vazio em Texto conserva agrupamento: '+scope_name)
        check(all(p['text'] for p in rows(s)),'Texto nao precisa manter linha de preenchimento: '+scope_name)
        check(not any(c.get('mapped') and c['name'].startswith('narrative-header-') for c in s['controls']),'Texto nao expoe cabecalhos narrativos: '+scope_name)
        target='Vizinho.' if not prefix else 'Depois.'
        click(name='writing-undo');wait(lambda s:s.get('content')==prefix+'\n'+target+'\nAlvo.','Desfazer limpeza')
        point(target);x('key','BackSpace');s=wait(lambda s:s.get('content')==expected,'Limpar pela linha seguinte em Texto')
        check(len(s['narrative']['sections'])==before_count,'Backspace em Texto conserva agrupamento oculto: '+scope_name)
        target_id=point(target,2)
        check(path(state())==([] if not prefix else ['Pai']),'Limpar vazio nao captura o vizinho: '+scope_name)
        click(name='editor-clean-reading');click(name='specialty-text')
        wait(lambda s:bool(controls(s,name='narrative-input-'+scope)),'Entrada explicita sem paragrafo de preenchimento')
        check(True,'Secao vazia conserva entrada propria no cabecalho: '+scope_name)
        point(target,2);x('key','alt+Up')
        s=wait(lambda s:s.get('content')==expected and path(s)==context,'Voltar ao destino sem preenchimento')
        check(next(p for p in rows(s) if p['text']==target)['paragraph']==target_id,'Reordenar para secao vazia conserva ID e prosa: '+scope_name)
        check(s['cursor']==len(prefix)+2,'Retorno conserva deslocamento do cursor: '+scope_name)
        click(name='writing-undo');wait(lambda s:s.get('content')==expected and path(s)==([] if not prefix else ['Pai']),'Desfazer apenas pertencimento')
        check(len(rows(state()))==len(expected.split('\n')),'Desfazer retorno nao fabrica linha vazia: '+scope_name)
        click(name='writing-redo');wait(lambda s:path(s)==context,'Refazer apenas pertencimento')
        check(state()['content']==expected,'Refazer retorno nao fabrica linha vazia: '+scope_name)
        records.append((name,target,target_id,context,expected));x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar retorno')
        screenshot('retorno-'+('raiz' if not prefix else 'filha')+'.png')
    x('key','ctrl+q');check(app.wait(timeout=60)==0,'Encerramento normal');log.close()
    start('reopen')
    for name,target,target_id,context,expected in records:
        open_document(name);point(target,2)
        check(state()['content']==expected and path(state())==context and next(p for p in rows(state()) if p['text']==target)['paragraph']==target_id,'Reabrir conserva retorno sem preenchimento: '+name)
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
