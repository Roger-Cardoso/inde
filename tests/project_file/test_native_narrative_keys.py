"""Real input: ordinary Enter, progressive Backspace and Alt+arrows across scopes."""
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
def open_document(name):
    click(name='writing-library');click(label=name);click(name='specialty-text')
    wait(lambda s:any(c.get('value')==name for c in controls(s,name='writing-title')),'Documento '+name)
try:
    with (root/'wm.log').open('w') as out:wm=subprocess.Popen(['xfwm4','--compositor=off'],env=env,stdout=out,stderr=out)
    time.sleep(.7);start('create');click(name='specialty-text')
    original=state()['content'];check(original=='Raiz.\nFilho.\nFundo\nSolto.','Fixture contem bloco orfao apos tres niveis')
    ids=[s['id'] for s in state()['narrative']['sections']]
    check(not any(c.get('mapped') and 'Texto livre permanente' in c.get('label','') for c in state()['controls']),'Mensagem de demonstracao removida da interface')
    base_id=section('Base');child_id=section('Filha');deep_id=section('Profunda')
    check(not any(c.get('mapped') and c.get('label')=='Passagens' for c in state()['controls']),'Arvore exibe subsecoes diretamente sem grupo Passagens')
    def arrow(id):
        s=wait(lambda s:controls(s,name='narrative-tree-expand-'+id) and controls(s,name='narrative-tree-go-'+id),'Seta da propria secao')
        a=controls(s,name='narrative-tree-expand-'+id)[0];title=controls(s,name='narrative-tree-go-'+id)[0]
        x('mousemove','--window',s['window'],a['x']+8,title['y']+title['height']//2,'click',1)
    arrow(base_id);wait(lambda s:not controls(s,name='narrative-tree-go-'+child_id),'Recolher filhos diretos')
    arrow(base_id);wait(lambda s:controls(s,name='narrative-tree-go-'+deep_id),'Expandir filhos diretos')
    check(state()['content']==original,'Seta da secao recolhe e expande a hierarquia sem alterar texto')
    root_paragraph=point('Raiz.',end=True)
    child_paragraph=next(p['paragraph'] for p in state()['objects']['paragraphs'] if p['text']=='Filho.')
    forward=['narrative-title-'+child_id]+['narrative-field-'+k+'-'+child_id for k in ['pov','time','place']]+['writing-paragraph-'+child_paragraph]
    for stop in forward:
        x('key','ctrl+Tab');wait(lambda s:focused(s,stop),'Ctrl Tab para '+stop)
    check(state()['cursor']==6,'Ctrl Tab percorre titulo POV tempo lugar e devolve foco ao texto')
    reverse=list(reversed(forward[:-1]))+['writing-paragraph-'+root_paragraph]
    for stop in reverse:
        x('key','ctrl+shift+Tab');wait(lambda s:focused(s,stop),'Ctrl Shift Tab para '+stop)
    check(state()['cursor']==5,'Ctrl Shift Tab percorre o caminho inverso dentro da folha')
    x('key','ctrl+Tab');wait(lambda s:focused(s,forward[0]),'Titulo para editar')
    x('key','ctrl+a');x('type','--clearmodifiers','--delay',40,'Filha nova');x('key','ctrl+Tab')
    wait(lambda s:focused(s,forward[1]) and any(c.get('label')=='Filha nova' for c in controls(s,name='narrative-tree-go-'+child_id)),'Renomear sem perder campo seguinte')
    x('key','ctrl+a');x('type','--clearmodifiers','--delay',40,'Mara');x('key','ctrl+Tab')
    wait(lambda s:focused(s,forward[2]),'Tempo apos editar POV');x('key','ctrl+Tab')
    wait(lambda s:focused(s,forward[3]),'Lugar apos tempo herdado');x('key','ctrl+a');x('type','--clearmodifiers','--delay',40,'Jardim');x('key','ctrl+Tab')
    wait(lambda s:focused(s,forward[4]) and s['narrative']['values']==['Mara','Ontem','Jardim'],'Campos confirmados ao navegar pelo cabecalho')
    check(True,'Ctrl Tab confirma edicoes do cabecalho e preserva foco durante atualizacoes')
    for _ in range(3):click(name='writing-undo')
    wait(lambda s:any(c.get('value')=='Filha' for c in controls(s,name=forward[0])) and any(c.get('value')=='Lia' for c in controls(s,name=forward[1])),'Desfazer edicoes de cabecalho')
    check(state()['content']==original,'Desfazer campos navegados por Ctrl Tab conserva manuscrito')
    open_document('Subseção parcial — movimento');partial_id=section('Subseção parcial')
    promoted_id=point('Dois.',2);x('key','alt+Up')
    wait(lambda s:s.get('content')=='Dois.\nUm.\nTres.\nQuatro.' and visual_text(s)==s['content'].split('\n'),'Mover bloco de subsecao com limite interno')
    check(len(state()['narrative']['sections'])==2,'Alt cima move paragrafo de subsecao parcial mantendo o contexto restante')
    click(name='writing-undo');wait(lambda s:s.get('content')=='Um.\nDois.\nTres.\nQuatro.','Desfazer movimento parcial')
    point('Dois.',2);s=wait(lambda s:controls(s,name='narrative-title-'+partial_id),'Cabecalho para remover')
    c=controls(s,name='narrative-title-'+partial_id)[0];x('mousemove','--window',s['window'],c['x']+c['width']//2,c['y']+c['height']//2,'click',3)
    click(label='Remover seção');wait(lambda s:len(s.get('narrative',{}).get('sections',[]))==1,'Subsecao retirada')
    point('Dois.',2);x('key','alt+Up');s=wait(lambda s:s.get('content')=='Dois.\nUm.\nTres.\nQuatro.' and visual_text(s)==s['content'].split('\n'),'Mover bloco promovido apos retirar subsecao')
    check(any(p['paragraph']==promoted_id and p['text']=='Dois.' for p in s['objects']['paragraphs']),'Remover subsecao libera bloco promovido sem trocar sua identidade')
    click(name='writing-undo');wait(lambda s:s.get('content')=='Um.\nDois.\nTres.\nQuatro.','Desfazer movimento promovido')
    point('Dois.',end=True);x('key','Return');wait(lambda s:s.get('cursor')==10,'Paragrafo descendente da antiga subsecao')
    x('type','--clearmodifiers','--delay',40,'Novo.');wait(lambda s:s.get('content')=='Um.\nDois.\nNovo.\nTres.\nQuatro.','Escrita descendente')
    point('Novo.',2);x('key','alt+Up');wait(lambda s:s.get('content')=='Um.\nNovo.\nDois.\nTres.\nQuatro.' and visual_text(s)==s['content'].split('\n'),'Mover descendente da antiga subsecao')
    check(True,'Paragrafo criado por Enter no bloco promovido tambem se move')
    poison_final=state()['content'];screenshot('subsecao-retirada.png');x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar caso de subsecao retirada')
    open_document('Movimento — subseção removida');point('Dois.',2);x('key','alt+Up')
    wait(lambda s:s.get('content')=='Dois.\nUm.\nTres.\nQuatro.','Mover com registro historico preexistente')
    check(True,'Registro de subsecao removida preexistente nao bloqueia a reordenacao')
    open_document('Teclado — seções')
    orphan=point('Solto.')
    for level,names in enumerate([['Base'],['Base','Filha'],['Base','Filha','Profunda']],1):
        x('key','BackSpace');s=wait(lambda s:path(s)==names,'Incorporacao nivel '+str(level))
        check(s['content']==original and s['cursor']==19 and [s['id'] for s in s['narrative']['sections']]==ids,'Backspace incorpora nivel '+str(level)+' sem apagar texto nem secoes')
    for depth in [2,1,0]:click(name='writing-undo');wait(lambda s:len(path(s))==depth,'Desfazer incorporacao')
    check(state()['content']==original,'Desfazer incorporacoes restaura bloco orfao')
    open_document('Limite final — seções')
    terminal_original=state()['content'];terminal_ids=[s['id'] for s in state()['narrative']['sections']]
    terminal_paragraph=point('Solto.',2)
    for names in [['Base final','Filha final'],['Base final'],[]]:
        x('key','alt+Down');s=wait(lambda s:path(s)==names and s.get('cursor')==21,'Sair pelo limite final '+str(names))
        check(s['content']==terminal_original and [v['id'] for v in s['narrative']['sections']]==terminal_ids and any(p['paragraph']==terminal_paragraph and p['text']=='Solto.' for p in s['objects']['paragraphs']) and visual_text(s)==s['content'].split('\n'),'Alt baixo no fim deixa '+str(len(names))+' niveis sem mudar prosa ID ou cursor')
    screenshot('limite-final-orfa.png')
    click(name='writing-undo');wait(lambda s:path(s)==['Base final'],'Desfazer saida da raiz')
    click(name='writing-redo');wait(lambda s:not path(s),'Refazer saida da raiz')
    check(state()['content']==terminal_original,'Desfazer e refazer saida terminal restaura pertencimento')
    x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar orfao no fim')
    open_document('Limite final — bloco único');point('Á😀.',end=True)
    x('key','alt+Down');s=wait(lambda s:not path(s) and s.get('cursor')==4,'Retirar unico bloco da raiz')
    check(s['content']=='\nÁ😀.' and len(s['narrative']['sections'])==1,'Bloco unico sai da raiz mantendo paragrafo vazio proprio e texto Unicode')
    click(name='writing-undo');wait(lambda s:path(s)==['Única'],'Restaurar raiz unica')
    point('Á😀.',end=True);x('key','Return');wait(lambda s:s.get('content')=='Á😀.\n' and s.get('cursor')==4 and path(s)==['Única'],'Ultimo paragrafo vazio dentro da raiz')
    x('key','alt+Down');s=wait(lambda s:not path(s) and s.get('cursor')==4,'Retirar paragrafo vazio no fim')
    check(s['content']=='Á😀.\n' and len(s['narrative']['sections'])==1,'Ultimo paragrafo vazio sai da secao sem apagar ou acrescentar linhas')
    open_document('Teclado — seções')
    point('Solto.',2);x('key','alt+Up')
    s=wait(lambda s:s.get('content')=='Raiz.\nFilho.\nSolto.\nFundo' and len(path(s))==3 and s.get('cursor')==15,'Subir e entrar na secao')
    check(s['cursor']==15 and any(p['paragraph']==orphan and p['text']=='Solto.' for p in s['objects']['paragraphs']) and visual_text(s)==s['content'].split('\n'),'Alt cima move bloco entra no contexto e conserva ID e cursor')
    screenshot('bloco-subiu.png')
    click(name='writing-undo');wait(lambda s:s.get('content')==original,'Desfazer subida')
    point('Fundo',2);x('key','alt+Down')
    s=wait(lambda s:s.get('content')=='Raiz.\nFilho.\n\nSolto.\nFundo' and not path(s) and s.get('cursor')==23,'Descer e sair da secao')
    check(s['cursor']==23 and len(s['narrative']['sections'])==3 and visual_text(s)==s['content'].split('\n'),'Alt baixo sai da secao e deixa um paragrafo vazio proprio')
    screenshot('bloco-desceu.png')
    click(name='writing-undo');wait(lambda s:s.get('content')==original,'Desfazer saida')
    point('Filho.',2);x('key','Return')
    expected='Raiz.\nFi\nlho.\nFundo\nSolto.'
    wait(lambda s:s.get('content')==expected and s['cursor']==9 and path(s)==['Base','Filha'],'Enter no meio do bloco')
    x('type','--clearmodifiers','--delay',40,'Novo')
    wait(lambda s:s.get('content')=='Raiz.\nFi\nNovolho.\nFundo\nSolto.' and s['cursor']==13,'Digitacao direta apos Enter')
    check(True,'Enter mantem contexto e leva foco real ao novo paragrafo')
    # Return to the fixture through actual history, then exercise blank lines.
    point('Fundo',end=True);before=state()['content'];position=state()['cursor']
    x('key','Return');wait(lambda s:s['cursor']==position+1 and len(path(s))==3,'Primeiro Enter no fim')
    x('key','Return');wait(lambda s:s['cursor']==position+2 and len(path(s))==3,'Segundo Enter no fim')
    x('type','--clearmodifiers','--delay',40,'Novo')
    wait(lambda s:s.get('content')==before[:position]+'\n\nNovo'+before[position:] and len(path(s))==3,'Escrita depois dos paragrafos vazios')
    check(True,'Enters consecutivos e escrita seguinte ficam na mesma secao profunda')
    x('key','Home','BackSpace')
    wait(lambda s:s.get('content')==before[:position]+'\nNovo'+before[position:] and len(path(s))==3,'Apagar paragrafo vazio')
    check(len(state()['narrative']['sections'])==3,'Apagar paragrafo vazio nao remove a secao')
    click(name='specialty-text');point('Novo',end=True);position=state()['cursor'];before=state()['content'];x('key','Return')
    wait(lambda s:s.get('content')==before[:position]+'\n'+before[position:] and len(path(s))==3,'Enter na especialidade Texto')
    check(True,'Enter na especialidade Texto conserva a mesma jurisdicao')
    click(name='specialty-text');screenshot('teclado-final.png');final=state()['content']
    x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar');x('key','ctrl+q');check(app.wait(timeout=60)==0,'Encerramento normal apos operacoes de teclado');log.close()
    start('reopen');click(name='specialty-text')
    s=wait(lambda s:s.get('content')==final and len(s.get('narrative',{}).get('sections',[]))==3,'Reabrir estrutura final')
    check([s['id'] for s in s['narrative']['sections']]==ids,'Reabrir arquivo unico conserva texto e identidades das secoes')
    open_document('Subseção parcial — movimento')
    wait(lambda s:s.get('content')==poison_final and len(s['narrative']['sections'])==1,'Reabrir caso promovido')
    check(True,'Reabrir conserva movimento dos blocos de origem retirada sem secao fantasma')
    open_document('Limite final — seções');point('Solto.',2)
    check(not path(state()) and state()['content']==terminal_original and [s['id'] for s in state()['narrative']['sections']]==terminal_ids,'Reabrir conserva ultimo bloco orfao e as secoes anteriores')
    x('key','ctrl+q');check(app.wait(timeout=60)==0,'Segundo encerramento normal');log.close()
    for name in ['create.log','reopen.log']:check(not any(t in (root/name).read_text() for t in ['Gtk-CRITICAL','Gdk-CRITICAL','GLib-GObject-CRITICAL']),'Sem criticos em '+name)
    (root/'resultado.json').write_text(json.dumps({'passed':passed},ensure_ascii=False,indent=2)+'\n')
except Exception:
    (root/'falha.json').write_text(json.dumps(state(),ensure_ascii=False,indent=2));
    if app and app.poll() is None:screenshot('falha.png')
    raise
finally:
    if app and app.poll() is None:os.killpg(app.pid,signal.SIGTERM);app.wait(timeout=10)
    if log and not log.closed:log.close()
    if wm and wm.poll() is None:wm.terminate();wm.wait(timeout=10)
