"""Shared native sheet: simultaneous narrative and structural views in all specialties."""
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
    passed.append(label);print('INDE-SHARED-CHECK '+label,flush=True)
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
SPECIALTIES=['text','semantic','structure','composition']
def mapped(s,prefix):return [c for c in s.get('controls',[]) if c.get('mapped') and c['name'].startswith(prefix)]
def pick(name):return controls(state(),name=name)[0]
def value(s,name):return next((c.get('value') for c in s.get('controls',[]) if c['name']==name and c.get('mapped')),None)
def select(specialty):
    click(name='specialty-'+specialty)
    return wait(lambda s:controls(s,name='specialty-'+specialty) and controls(s,name='specialty-'+specialty)[0].get('active'),'Especialidade '+specialty)
def theme(dark):
    click(name='editor-command-search');wait(lambda s:'Enter executa' in ' '.join(s.get('labels',[])),'Busca de comandos')
    x('type','--clearmodifiers','--delay',10,'Tema escuro' if dark else 'Tema claro');x('key','Return')
    wait(lambda s:s.get('theme_dark')==dark,'Tema aplicado');time.sleep(.3)
def body_and_ids(s):return s['content'],[(p['id'],p['paragraph']) for p in s['objects']['paragraphs']]
def instances(s):return {c['name']:c['instance'] for c in s['controls'] if c['name'].startswith('writing-paragraph-')}
def reveal(name):
    for _ in range(24):
        if controls(state(),name=name):return
        s=state();target=next(c for c in s['controls'] if c['name']==name and c.get('mapped'))
        area=next(c for c in s['controls'] if c['name']=='native-sheet-scroll' and c.get('mapped'))
        x('mousemove','--window',s['window'],area['x']+area['width']//2,area['y']+area['height']//2,'click',4 if target['y']<area['y'] else 5)
        time.sleep(.15)
    raise RuntimeError('Revelar '+name)
def drag(source,target,direction,cancel=False):
    h=pick('native-reading-handle-'+source)
    t=next(c for c in state()['controls'] if c['name']=='native-reading-unit-'+target and c.get('mapped'))
    sx,sy=h['x']+h['width']//2,h['y']+h['height']//2
    tx=t['x']+t['width']//2 if direction in ['before','after'] else t['x']+t['width']-6
    ty=t['y']+3 if direction=='before' else t['y']+t['height']-3 if direction=='after' else t['y']+t['height']//2
    x('mousemove','--window',state()['window'],sx,sy,'mousedown',1)
    try:
        for f in [.25,.5,.75,1]:
            x('mousemove','--window',state()['window'],round(sx+(tx-sx)*f),round(sy+(ty-sy)*f));time.sleep(.08)
        wait(lambda s:any(c['name']=='native-reading-unit-'+target and c.get('drop')==direction for c in s['controls']),'Indicador '+direction)
        screenshot('indicador-'+direction+'.png')
        if cancel:x('key','Escape');wait(lambda s:not any(c.get('drop') for c in s['controls']),'Cancelar arrasto')
    finally:x('mouseup',1)
try:
    with (root/'wm.log').open('w') as out:wm=subprocess.Popen(['xfwm4','--compositor=off'],env=env,stdout=out,stderr=out)
    time.sleep(.7);start('create');x('windowsize',state()['window'],1650,1450)
    original=body_and_ids(state());original_views=instances(state())
    initial_sections=[v['id'] for v in state()['narrative']['sections']]
    for dark in [False,True]:
        theme(dark)
        for specialty in SPECIALTIES:
            s=select(specialty)
            wait(lambda s:len(mapped(s,'narrative-header-'))==3 and len(mapped(s,'native-reading-handle-'))==4,'Vistas simultaneas '+specialty)
            check(body_and_ids(s)==original and instances(s)==original_views,'Mesma prosa, IDs e vistas sem reconstrucao '+specialty+' '+str(dark))
            check(len(mapped(state(),'narrative-header-'))==3 and len(mapped(state(),'native-reading-handle-'))==4,'Cabecalhos e reordenacao simultaneos '+specialty+' '+str(dark))
            if specialty in ['text','narrative','structure','tables']:screenshot(('escuro-' if dark else 'claro-')+specialty+'.png')
        # A view choice survives specialty changes and is not a document edit.
        before=state()['objects'];click(name='editor-clean-reading')
        for specialty in SPECIALTIES:
            s=select(specialty)
            wait(lambda s:not mapped(s,'narrative-header-') and not mapped(s,'native-reading-handle-'),'Leitura limpa '+specialty)
            check(body_and_ids(s)==original and s['objects']['revision']==before['revision'] and instances(s)==original_views,'Leitura limpa preserva documento e vistas '+specialty+' '+str(dark))
        click(name='editor-clean-reading');wait(lambda s:len(mapped(s,'narrative-header-'))==3,'Restaurar estrutura')
        check(state()['objects']['revision']==before['revision'],'Restaurar vistas nao cria edicao '+str(dark))
    theme(False);select('text')
    # Header editing/focus and inheritance work without selecting Narrative.
    child=section('Filha');root_id=section('Base');deep=section('Profunda')
    point('Raiz.',end=True)
    stops=['narrative-title-'+child]+['narrative-field-'+k+'-'+child for k in ['pov','time','place']]
    for name in stops:x('key','ctrl+Tab');wait(lambda s:focused(s,name),'Foco compartilhado '+name)
    check(True,'Ctrl Tab percorre titulo e tres campos na especialidade Texto')
    x('key','ctrl+a');x('type','--clearmodifiers','--delay',20,'Jardim');x('key','ctrl+Tab')
    wait(lambda s:value(s,'narrative-field-place-'+child)=='Jardim','Editar contexto no cabecalho')
    check(pick('narrative-field-place-'+deep)['value']=='Sala','Edicao no filho preserva lugar independente do neto em Texto')
    point('Filho.',2);check(state()['narrative']['values'][2]=='Jardim','Contexto efetivo acompanha o cursor em Texto')
    click(name='writing-undo');wait(lambda s:value(s,'narrative-field-place-'+child) not in (None,'Jardim'),'Desfazer campo')
    click(name='narrative-field-pov-'+child);x('key','ctrl+a');x('type','--clearmodifiers','--delay',20,'Mara');x('key','Return')
    wait(lambda s:value(s,'narrative-field-pov-'+deep)=='Mara','Heranca do POV no neto')
    point('Fundo',2);check(state()['narrative']['values'][0]=='Mara','Edicao no filho propaga campo herdado ao neto em Texto')
    click(name='writing-undo');wait(lambda s:value(s,'narrative-field-pov-'+deep)=='Lia','Desfazer independencia do POV')
    # Structural dragging preserves existing scopes. A move that fragments a
    # protected scope stays refused; Alt+arrows remain the contextual operation.
    p=next(p for p in state()['objects']['paragraphs'] if p['text']=='Solto.')
    click(name='native-reading-handle-'+p['id']);x('key','ctrl+Up')
    wait(lambda s:'grupo textual protegido' in s.get('status',''),'Recusa estrutural explicada')
    check(state()['content']==original[0],'Movimento estrutural recusado preserva secoes protegidas')
    point('Raiz.',end=True);x('key','Return');x('type','--clearmodifiers','--delay',30,'Vizinha.')
    wait(lambda s:'Raiz.\nVizinha.\nFilho.' in s['content'],'Dois blocos no mesmo escopo')
    check(True,'Enter seguido de digitacao imediata escreve no paragrafo novo')
    movement_body=state()['content']
    # Existing movement/undo must be available in every specialty, from real handles.
    for specialty in SPECIALTIES:
        select(specialty);p=next(p for p in state()['objects']['paragraphs'] if p['text']=='Vizinha.')
        before=state()['content'];click(name='native-reading-handle-'+p['id']);x('key','ctrl+Up')
        wait(lambda s:s['content']!=before and not s.get('busy'),'Mover pela alca '+specialty)
        check(any(v['paragraph']==p['paragraph'] and v['text']=='Vizinha.' for v in state()['objects']['paragraphs']),'Mover bloco real preserva identidade '+specialty)
        click(name='writing-undo');wait(lambda s:s['content']==before,'Desfazer movimento '+specialty)
    select('semantic');point('Solto.')
    for names in [['Base'],['Base','Filha'],['Base','Filha','Profunda']]:
        x('key','BackSpace');wait(lambda s:path(s)==names,'Backspace compartilhado '+str(names))
    check(state()['content']==movement_body,'Backspace incorpora por niveis sem apagar prosa em Vinculos')
    for depth in [2,1,0]:click(name='writing-undo');wait(lambda s:len(path(s))==depth,'Desfazer incorporacao compartilhada')
    select('composition');p=next(p for p in state()['objects']['paragraphs'] if p['text']=='Vizinha.')
    target=next(p for p in state()['objects']['paragraphs'] if p['text']=='Raiz.')
    before=state()['content'];drag(p['id'],target['id'],'before',cancel=True)
    check(state()['content']==before,'Arrasto cancelado em Tabelas nao altera prosa')
    drag(p['id'],target['id'],'before');wait(lambda s:s['content']!=before,'Arrasto fora de Estrutura')
    check(True,'Arrasto vertical aplica reordenacao com indicador em Tabelas')
    click(name='writing-undo');wait(lambda s:s['content']==before,'Desfazer arrasto')
    select('composition');p=next(p for p in state()['objects']['paragraphs'] if p['text']=='Vizinha.')
    before=state()['content'];drag(p['id'],target['id'],'right')
    wait(lambda s:bool(s['objects']['rows']),'Compor linha fora de Estrutura')
    check(state()['content']==before,'Arrasto lateral em Matematica cria linha sem mudar ordem de leitura')
    click(name='writing-undo');wait(lambda s:not s['objects']['rows'],'Desfazer linha')
    check(state()['content']==before,'Desfazer linha pelo botao comum preserva a ultima escrita')
    click(name='writing-redo');wait(lambda s:bool(s['objects']['rows']),'Refazer linha pelo historico comum')
    click(name='writing-undo');wait(lambda s:not s['objects']['rows'],'Desfazer linha refeita')
    check(state()['content']==before,'Refazer e desfazer linha permanecem no historico da composicao')
    # Creating/closing sections never changes the current specialty.
    select('text');point('Solto.',end=True);count=len(state()['narrative']['sections'])
    x('key','ctrl+Return');wait(lambda s:len(s['narrative']['sections'])==count+1,'Criar secao em Texto')
    check(pick('specialty-text')['active'],'Criar secao mantem especialidade Texto')
    x('type','--clearmodifiers','--delay',30,'Nova escrita.');wait(lambda s:s['content'].endswith('Nova escrita.'),'Escrever na nova secao')
    new_section=state()['narrative']['path'][-1];x('key','Return');x('type','--clearmodifiers','--delay',30,'Continuacao.')
    wait(lambda s:s['content'].endswith('Nova escrita.\nContinuacao.') and s['narrative']['path'][-1]==new_section,'Enter conserva pertencimento')
    check(True,'Enter escreve outro paragrafo na secao em Texto')
    x('key','ctrl+shift+Return');wait(lambda s:not path(s),'Encerrar em Texto')
    x('type','--clearmodifiers','--delay',30,'Depois.');wait(lambda s:s['content'].endswith('Depois.'),'Escrever depois de encerrar')
    check(pick('specialty-text')['active'],'Encerrar secao nao muda especialidade')
    # New object insertion keeps headers and handles together.
    click(name='editor-insert');click(name='editor-insert-table');wait(lambda s:s.get('draft'),'Formulario de tabela')
    click(name='native-apply');wait(lambda s:not s.get('draft') and s['objects'].get('tables'),'Tabela inserida')
    table=state()['objects']['tables'][0]['id']
    reveal('native-reading-handle-'+table)
    check(bool(mapped(state(),'narrative-header-')) and bool(controls(state(),name='native-reading-handle-'+table)),'Tabela recebe alca com cabecalhos presentes em Texto')
    expected=state()['content'];expected_sections=[s['id'] for s in state()['narrative']['sections']]
    x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar projeto');time.sleep(.8)
    screenshot('final-texto.png');x('key','ctrl+q');check(app.wait(timeout=60)==0,'Encerramento normal');log.close()
    start('reopen');select('text')
    check(state()['content']==expected and [s['id'] for s in state()['narrative']['sections']]==expected_sections,'Reabrir conserva texto e identidades de secoes')
    check(bool(mapped(state(),'narrative-header-')) and bool(mapped(state(),'native-reading-handle-')),'Reabrir mostra ambas as vistas por padrao')
    x('key','ctrl+q');check(app.wait(timeout=60)==0,'Segundo encerramento normal');log.close()
    subprocess.run([str(BASE/'build-nativo/inde_project_file'),'reabrir',str(packet),str(root/'confirmed')],env=env,check=True,capture_output=True)
    with sqlite3.connect(f'file:{root}/confirmed/data/project.sqlite3?mode=ro',uri=True) as db:
        check(db.execute('PRAGMA integrity_check').fetchone()[0]=='ok' and not db.execute('PRAGMA foreign_key_check').fetchall(),'SQLite e referencias integros apos salvar e reabrir')
    for name in ['create.log','reopen.log']:check(not any(t in (root/name).read_text() for t in ['CRITICAL','Theme parser error','Segmentation fault']),'Sem criticos ou erro de tema '+name)
    (root/'resultado.json').write_text(json.dumps({'passed':passed,'expected':expected,'sections':expected_sections},ensure_ascii=False,indent=2)+'\n')
except Exception:
    (root/'falha.json').write_text(json.dumps(state(),ensure_ascii=False,indent=2))
    if app and app.poll() is None:
        try:screenshot('falha.png')
        except (subprocess.TimeoutExpired,subprocess.CalledProcessError):pass
    raise
finally:
    if app and app.poll() is None:os.killpg(app.pid,signal.SIGTERM);app.wait(timeout=10)
    if log and not log.closed:log.close()
    if wm and wm.poll() is None:wm.terminate();wm.wait(timeout=10)
