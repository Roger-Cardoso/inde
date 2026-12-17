"""Real X11 input: write inside nested free-text contexts in the shared editor."""
import json
import os
from pathlib import Path
import signal
import shutil
import sqlite3
import subprocess
import sys
import time
BASE=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(BASE))
from ambiente import native_environment
root=Path(sys.argv[1]).absolute();root.mkdir(parents=True,exist_ok=False)
env=native_environment(root/'profile',BASE)
env.update(GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_A11Y='none',GTK_USE_PORTAL='0',G_DEBUG='fatal-criticals',XDG_STATE_HOME=str(root/'state'),XDG_CONFIG_HOME=str(root/'config'),XDG_DATA_HOME=str(root/'data'),XDG_CACHE_HOME=str(root/'cache'))
subprocess.run([str(BASE/'build-nativo/inde_narrative_sections_tests'),str(root/'fixture')],env=env,check=True)
packet=root/'fixture/Projeto.inde';observer=root/'widgets.json'
app=manager=log=None;passed=[]
def observed():
    try:return json.loads(observer.read_text())
    except (FileNotFoundError,json.JSONDecodeError):return {}
def wait(test,why,timeout=40):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        if app.poll() is not None:raise RuntimeError('Aplicativo encerrou: '+why)
        value=observed()
        if test(value):return value
        time.sleep(.06)
    raise RuntimeError(why+': '+json.dumps(observed(),ensure_ascii=False)[:14000])
def input_(*args):subprocess.run(['xdotool',*map(str,args)],env=env,check=True,capture_output=True,timeout=10)
def controls(s,name=None,label=None):
    return [c for c in s.get('controls',[]) if c.get('mapped') and c.get('hittable') and c.get('sensitive') and ((name and c['name']==name) or (label and c['label']==label))]
def click(name=None,label=None):
    previous=None;last_tick=None;stable=0
    def ready(s):
        nonlocal previous,last_tick,stable
        found=controls(s,name,label)
        if not found:return False
        tick=s.get('observer_tick',0)
        if tick==last_tick:return False
        last_tick=tick;c=found[0]
        signature=tuple(c.get(k) for k in ['name','x','y','width','height','window'])
        stable=stable+1 if signature==previous else 0;previous=signature
        return stable>=2
    s=wait(ready,'Controle estabilizado '+str(name or label));c=controls(s,name,label)[0]
    with (root/'clicks.jsonl').open('a') as stream:stream.write(json.dumps({'name':name,'label':label,'x':c['x'],'y':c['y'],'tick':s.get('observer_tick')},ensure_ascii=False)+'\n')
    input_('mousemove','--window',c.get('window',s['window']),c['x']+c['width']//2,c['y']+(8 if c.get('role')=='expander' else c['height']//2),'click',1)
def fill(name,value):
    click(name=name);input_('key','ctrl+a')
    if value:input_('type','--clearmodifiers','--delay',40,value)
    else:input_('key','BackSpace')
    wait(lambda s:any(c.get('value')==value for c in controls(s,name=name)),'Entrada '+name)
def context(s):
    return next((c.get('label','') for c in s.get('controls',[]) if c.get('name')=='narrative-context' and c.get('mapped')),'')
def check(test,label):
    if not test:raise AssertionError(label)
    passed.append(label);print('INDE-SECTIONS-CHECK '+label,flush=True)
def start(tag):
    global app,log
    observer.unlink(missing_ok=True);log=(root/(tag+'.log')).open('w')
    app=subprocess.Popen([str(BASE/'build-nativo/inde-especial'),'--arquivo-usabilidade',str(packet),str(observer)],env=env,stdout=log,stderr=log,start_new_session=True)
    s=wait(lambda s:'window' in s and not s.get('file_task',{}).get('active'),'Projeto aberto');input_('windowactivate','--sync',s['window'])
    input_('windowsize',s['window'],1500,1100)
    s=wait(lambda s:s.get('objects') or controls(s,label='Rascunho livre'),'Biblioteca ou documento restaurado')
    if not s.get('objects'):click(label='Rascunho livre')
    wait(lambda s:s.get('objects') and not s.get('busy') and any(c.get('name')=='writing-title' and c.get('value')=='Rascunho livre' for c in s.get('controls',[])),'Rascunho aberto')
def screenshot(name):
    if shutil.which('import'):
        subprocess.run(['import','-window','root',str(root/name)],env=env,capture_output=True,timeout=8)
def form(name,values):
    click(name='narrative-new')
    if name=='Conversa':
        click(label='Aplicar seção')
        wait(lambda s:controls(s,name='narrative-name') and any(c.get('label') for c in controls(s,name='narrative-error')),'Validacao preserva formulario')
        check(True,'Validacao conserva formulario e valores em vez de bloquear ou encerrar')
    fill('narrative-name',name)
    for key,value in values.items():click(name='narrative-local-'+key);fill('narrative-value-'+key,value)
    if name=='Conversa':screenshot('formulario.png')
    click(label='Aplicar seção');wait(lambda s:not controls(s,name='narrative-name') and name in context(s),'Seção aplicada')
def type_text(value):
    s=wait(lambda s:any(c['name'].startswith('writing-paragraph-') and c.get('hittable') for c in s.get('controls',[])),'Parágrafo')
    target=[c for c in s['controls'] if c['name'].startswith('writing-paragraph-') and c.get('hittable')][-1]
    click(name=target['name']);tick=observed().get('observer_tick',0);input_('key','ctrl+End')
    before=wait(lambda s:s.get('observer_tick',0)>tick,'Cursor de insercao observado')
    position=before['cursor'];expected=before['content'][:position]+value+before['content'][position:]
    for line in value.splitlines(keepends=True):
        if line.rstrip('\n'):input_('type','--clearmodifiers','--delay',20,line.rstrip('\n'))
        if line.endswith('\n'):input_('key','Return')
    wait(lambda s:s.get('content','')==expected,'Escrita no ponto observado')
def saved():
    target=root/'confirmed'
    subprocess.run([str(BASE/'build-nativo/inde_project_file'),'reabrir',str(packet),str(target)],env=env,check=True,capture_output=True)
    with sqlite3.connect(f'file:{target}/data/project.sqlite3?mode=ro',uri=True) as db:
        doc=db.execute("SELECT id,content FROM documents WHERE title='Rascunho livre'").fetchone()
        payload=json.loads(db.execute('SELECT payload FROM document_semantics WHERE document_id=?',(doc[0],)).fetchone()[0])
    return doc[1],payload
def titles(s):
    return [c for c in s.get('controls',[]) if c['name'].startswith('narrative-title-')]
def section_id(value):
    s=wait(lambda s:any(c.get('value')==value for c in titles(s)),'Cabeçalho '+value)
    return next(c['name'].removeprefix('narrative-title-') for c in titles(s) if c.get('value')==value)
def rename(id,value):
    fill('narrative-title-'+id,value);input_('key','Return')
    wait(lambda s:any(c.get('label')==value for c in s.get('controls',[]) if c['name']=='narrative-tree-go-'+id),'Nome salvo no cabeçalho')
def go(id):
    click(name='narrative-tree-go-'+id)
    wait(lambda s:any(c.get('focus') and c['name'].startswith('writing-paragraph-') for c in s['controls']),'Cursor na folha')
def key(value,expected):
    input_('key',value);wait(lambda s:s.get('content')==expected,'Conteudo apos '+value)
def set_field(id,key,value):
    fill('narrative-field-'+key+'-'+id,value);input_('key','Return')
    wait(lambda s:not s.get('busy') and not s.get('error'),'Campo salvo no cabecalho')
def header_menu(id,navigate=True):
    if navigate:go(id)
    c=wait(lambda s:controls(s,name='narrative-title-'+id),'Cabecalho acessivel para menu')
    v=controls(c,name='narrative-title-'+id)[0]
    input_('mousemove','--window',c['window'],v['x']+v['width']//2,v['y']+v['height']//2,'click',3)
    wait(lambda s:controls(s,label='Remover seção') and controls(s,label='Encerrar seção'),'Menu proprio do cabecalho')
try:
    with (root/'wm.log').open('w') as output:manager=subprocess.Popen(['xfwm4','--compositor=off'],env=env,stdout=output,stderr=output)
    time.sleep(.8);start('create');click(name='specialty-text')
    check(not any(c.get('mapped') and c['name'] in ['narrative-new','narrative-inspector'] for c in observed()['controls']),'Sem botao de cadastro ou painel de contexto')
    type_text('\n');s=wait(lambda s:len(titles(s))==1,'Secao automatica ao digitar')
    first=titles(s)[0]['name'].removeprefix('narrative-title-')
    check(True,'Primeiro Enter cria uma secao sem cadastro')
    fields=[c for c in observed()['controls'] if c['name'] in ['narrative-field-'+k+'-'+first for k in ['pov','time','place']]]
    check(len(fields)==3 and len({c['y'] for c in fields})==1,'Tres campos de contexto alinhados em uma unica linha')
    check(not any(c.get('mapped') and c['name'].startswith(('narrative-inherit-','narrative-close-','narrative-remove-')) for c in observed()['controls']),'Cabecalho sem botoes Herdar Encerrar ou X')

    type_text('x');key('BackSpace','\n');key('BackSpace','')
    check(any(c['name']=='narrative-title-'+first and c.get('sensitive') for c in titles(observed())),'Enter escrever apagar e voltar ao paragrafo vazio conserva secao editavel')
    key('ctrl+Return','\n');s=wait(lambda s:len(titles(s))==2,'Atalho abre outra secao')
    second=next(c['name'].removeprefix('narrative-title-') for c in titles(s) if c['name']!='narrative-title-'+first)
    type_text('z');key('BackSpace','\n');key('BackSpace','\n')
    wait(lambda s:len(titles(s))==1,'Backspace retirou o agrupamento')
    check(True,'Backspace na primeira linha remove somente a secao e preserva a prosa')
    click(name='writing-undo');wait(lambda s:len(titles(s))==2,'Desfazer retirada pelo teclado')
    check(observed()['content']=='\n','Desfazer restaura a secao sem alterar o manuscrito')
    fill('narrative-title-'+second,'Conversa');go(second)
    wait(lambda s:any(c['name']=='narrative-tree-go-'+second and c.get('label')=='Conversa' for c in s['controls']),'Nome guardado ao sair do cabecalho')
    check(True,'Sair do nome guarda a edicao sem engolir o clique de navegacao')
    set_field(second,'pov','Lia');go(second);type_text('Inicio.')
    check(section_id('Conversa')==second,'Cabecalho nome e POV editados diretamente')
    key('ctrl+alt+Return','\nInicio.\n');s=wait(lambda s:len(titles(s))==3,'Subsecao pelo teclado')
    child=next(c['name'].removeprefix('narrative-title-') for c in titles(s) if c['name'] not in ['narrative-title-'+first,'narrative-title-'+second])
    rename(child,'Lembranca');set_field(child,'time','Noite anterior');go(child);type_text('Memoria.')
    check(any(c['name']=='narrative-field-pov-'+child and c.get('value')=='Lia' for c in observed()['controls']),'Subsecao herda POV no proprio cabecalho')
    click(name='narrative-field-pov-'+child);input_('key','Return');go(second);set_field(second,'pov','Mara')
    wait(lambda s:any(c['name']=='narrative-field-pov-'+child and c.get('value')=='Mara' for c in s['controls']),'Heranca continua apos apenas focar o campo')
    check(True,'Focar sem editar mantem a heranca automatica')
    set_field(second,'pov','Lia');go(child);input_('key','End')

    key('ctrl+shift+Return','\nInicio.\nMemoria.\n');type_text('Volta.')
    check(len(titles(observed()))==3,'Encerrar retoma o pai sem criar outra secao ao escrever dentro dele')
    key('ctrl+Return','\nInicio.\nMemoria.\nVolta.\n');s=wait(lambda s:len(titles(s))==4,'Nova irma ao final')
    sibling=next(c['name'].removeprefix('narrative-title-') for c in titles(s) if c['name'] not in ['narrative-title-'+first,'narrative-title-'+second,'narrative-title-'+child])
    rename(sibling,'Outra cena');go(sibling);type_text('Fora.')
    original=observed()['content'];click(name='writing-undo');wait(lambda s:s.get('content')!=original,'Desfazer escrita')
    click(name='writing-redo');wait(lambda s:s.get('content')==original,'Refazer escrita')
    check(True,'Desfazer e refazer conservam as secoes')
    go(sibling);input_('key','End')
    click(name='specialty-composition');wait(lambda s:controls(s,name='native-new-equation'),'Ferramentas matematicas');click(name='native-new-equation');click(name='native-apply')
    wait(lambda s:not s.get('draft') and len(s.get('objects',{}).get('equations',[]))==1,'Equacao criada dentro da secao')
    equation=observed()['objects']['equations'][0]['id']
    check(True,'Elemento matematico criado na jurisdicao da secao')
    click(name='specialty-text');go(sibling);header_menu(sibling);click(label='Encerrar seção')
    wait(lambda s:s['content']==original+'\n','Fechar ultima secao')
    click(name='specialty-composition');wait(lambda s:controls(s,name='native-new-equation'),'Ferramentas matematicas');click(name='native-new-equation');click(name='native-apply')
    wait(lambda s:not s.get('draft') and len(s.get('objects',{}).get('equations',[]))==2,'Elemento apos encerramento')
    outside_equation=next(e['id'] for e in observed()['objects']['equations'] if e['id']!=equation)
    click(name='specialty-text');screenshot('escrita-direta.png')
    check(not any(c.get('mapped') and c['name'].startswith('narrative-cursor-') for c in observed()['controls']),'Contexto editado no cabecalho sem inspector lateral')
    click(name='specialty-text');click(name='editor-clean-reading');wait(lambda s:not any(c.get('mapped') for c in titles(s)),'Instrumentos ocultos na leitura limpa')
    check(observed()['content']==original+'\n','Outras especialidades conservam o mesmo manuscrito')
    click(name='editor-clean-reading');click(name='specialty-text');input_('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvamento')
    input_('key','ctrl+q');check(app.wait(timeout=60)==0,'Encerramento normal');log.close()
    text,payload=saved();annotations=[a for a in payload['annotations'] if a['type']=='inde.author.narrative-section' and a.get('status')!='archived']
    members=[v for a in annotations for v in a.get('fields',{}).get('objects',{}).get('values',[])]
    check(text==original+'\n' and len(annotations)==4,'Arquivo unico conserva prosa e secoes vazias')
    inherited=next(a for a in annotations if a['id']==child)
    check(inherited['fields']['pov-local']['values']==['false'],'Arquivo preserva heranca implicita sem copiar declaracao para o filho')

    check(equation in members and outside_equation not in members,'Arquivo salvo conserva pertencimento e recusa captura fora do escopo')
    start('reopen');click(name='specialty-text');wait(lambda s:len(titles(s))==4,'Reabrir secoes')
    check(all(c.get('sensitive') for c in titles(observed())),'Reabrir conserva todos os cabecalhos editaveis sem fantasma acinzentado')
    click(name='writing-library');click(label='Conversa na cozinha — visual');click(name='specialty-text')
    kitchen=section_id('Conversa na cozinha');memory=section_id('Lembrança da festa');porch=section_id('Varanda')
    go(memory);set_field(memory,'pov','Mara')
    wait(lambda s:any(c['name']=='narrative-field-pov-'+porch and c.get('value')=='Mara' for c in s['controls']),'Heranca a partir da ultima edicao independente')
    go(kitchen);set_field(kitchen,'pov','Eva')
    wait(lambda s:any(c['name']=='narrative-field-pov-'+porch and c.get('value')=='Mara' for c in s['controls']),'Definicao intermediaria prevalece')
    check(True,'Edicao intermediaria orienta a heranca de toda a cadeia subordinada')
    go(porch);set_field(porch,'pov','Solo');go(memory);set_field(memory,'pov','Outra')
    wait(lambda s:any(c['name']=='narrative-field-pov-'+porch and c.get('value')=='Solo' for c in s['controls']),'Campo editado ficou independente')
    check(True,'Editar o campo herdado cria independencia sem botao')
    body=observed()['content'];header_menu(memory);click(label='Remover seção')
    wait(lambda s:len(titles(s))==3,'Filhos promovidos ao pai')
    check(observed()['content']==body and any(c['name']=='narrative-field-time-'+porch and c.get('value')=='Manhã seguinte' for c in observed()['controls']),'Remover secao promove os filhos e reconecta os campos herdados')
    header_menu(kitchen);click(label='Remover seção');wait(lambda s:len(titles(s))==2,'Filhos liberados na raiz do documento')
    check(observed()['content']==body and any(c['name']=='narrative-field-pov-'+porch and c.get('value')=='Solo' for c in observed()['controls']),'Remover raiz conserva prosa e valores independentes dos filhos')
    screenshot('promocao-filhos.png')
    click(name='writing-library');click(label='Dividir e unir — laboratório');click(name='specialty-text')
    structural=section_id('Uma cena');structural_child=section_id('Outro olhar');original_structure=observed()['content']
    paragraph=next(p for p in observed()['objects']['paragraphs'] if p['text']=='Lembrança da festa.')
    click(name='writing-paragraph-'+paragraph['paragraph']);input_('key','Home')
    boundary=original_structure.index('Lembrança')
    wait(lambda s:s['cursor']==boundary and s['bound']==boundary,'Cursor no inicio do segundo paragrafo')
    header_menu(structural,False);click(label='Dividir no cursor…')
    wait(lambda s:controls(s,name='narrative-structure-summary') and 'duas seções irmãs' in controls(s,name='narrative-structure-summary')[0]['label'],'Previa de divisao')
    screenshot('divisao-previa.png');click(label='Cancelar')
    wait(lambda s:not controls(s,name='narrative-structure-summary'),'Cancelar divisao')
    check(observed()['content']==original_structure and len(titles(observed()))==2,'Cancelar divisao preserva texto e agrupamentos')
    header_menu(structural,False);click(label='Dividir no cursor…');click(label='Confirmar organização')
    continuation=section_id('Continuação')
    check(observed()['content']==original_structure and len(titles(observed()))==3,'Divisao real preserva a prosa e cria outra secao na fronteira escolhida')
    click(name='writing-undo');wait(lambda s:len(titles(s))==2,'Desfazer divisao')
    click(name='writing-redo');wait(lambda s:len(titles(s))==3,'Refazer divisao')
    check(section_id('Continuação')==continuation,'Desfazer e refazer divisao restauram as mesmas identidades')
    go(continuation);set_field(continuation,'place','Jardim')
    header_menu(structural);click(label='Unir à próxima seção…')
    wait(lambda s:controls(s,name='narrative-structure-summary') and 'passagem interna' in controls(s,name='narrative-structure-summary')[0]['label'],'Previa de uniao')
    screenshot('uniao-previa.png');click(label='Cancelar')
    wait(lambda s:not controls(s,name='narrative-structure-summary'),'Cancelar uniao')
    check(len(titles(observed()))==3 and observed()['content']==original_structure,'Cancelar uniao conserva contextos e estrutura')
    header_menu(structural);click(label='Unir à próxima seção…');click(label='Confirmar organização')
    wait(lambda s:not controls(s,name='narrative-structure-summary'),'Uniao preservando transicao')
    go(continuation)
    check(observed()['content']==original_structure and any(c.get('value')=='Jardim' for c in controls(observed(),name='narrative-field-place-'+continuation)),'Uniao preserva a segunda identidade e seu contexto como passagem interna')
    click(name='writing-undo');wait(lambda s:len(titles(s))==3,'Desfazer uniao')
    header_menu(structural);click(label='Unir à próxima seção…')
    click(name='narrative-structure-inherit')
    wait(lambda s:'segundo agrupamento será retirado' in next((c['label'] for c in controls(s,name='narrative-structure-summary')),''),'Previa da escolha de herdar')
    click(label='Confirmar organização');wait(lambda s:len(titles(s))==2,'Uniao usando contexto da primeira')
    check(observed()['content']==original_structure and not any(c['name']=='narrative-title-'+continuation for c in titles(observed())),'Uniao com heranca promove filhos e retira somente o segundo agrupamento')
    input_('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar organizacao')
    screenshot('uniao-resultado.png')
    click(name='writing-library');click(label='Seção vazia para restaurar');click(name='specialty-text')
    recovery=section_id('Seção preservada')
    check(any(c['name']=='narrative-tree-go-'+recovery and c.get('sensitive') for c in observed()['controls']),'Secao antiga indisponivel continua navegavel e oferece restauracao')
    click(name='narrative-restore-'+recovery)
    wait(lambda s:not controls(s,name='narrative-restore-'+recovery),'Secao antiga restaurada explicitamente')
    go(recovery);type_text('Reparei.')
    check(len(titles(observed()))==1 and section_id('Seção preservada')==recovery,'Restauracao permite escrever sem duplicar a secao preservada')
    screenshot('recuperacao-secao.png')
    input_('key','ctrl+q');check(app.wait(timeout=60)==0,'Segundo encerramento normal');log.close()
    structural_confirmed=root/'structural-confirmed'
    subprocess.run([str(BASE/'build-nativo/inde_project_file'),'reabrir',str(packet),str(structural_confirmed)],env=env,check=True,capture_output=True)
    with sqlite3.connect(f'file:{structural_confirmed}/data/project.sqlite3?mode=ro',uri=True) as db:
        ident,body=db.execute("SELECT id,content FROM documents WHERE title='Dividir e unir — laboratório'").fetchone()
        stored=json.loads(db.execute('SELECT payload FROM document_semantics WHERE document_id=?',(ident,)).fetchone()[0])
    layers={a['id']:a for a in stored['annotations'] if a['type']=='inde.author.narrative-section'}
    check(body==original_structure and layers[continuation]['status']=='archived' and layers[structural_child]['fields']['parent']['values']==[structural],
          'Arquivo unico reaberto conserva a uniao, a prosa e os filhos promovidos')
    for name in ['create.log','reopen.log']:
        data=(root/name).read_text();check(not any(v in data for v in ['Gtk-CRITICAL','Gdk-CRITICAL','GLib-GObject-CRITICAL']),'Sem erros criticos em '+name)
    (root/'resultado.json').write_text(json.dumps({'passed':passed},ensure_ascii=False,indent=2)+'\n')
except Exception:
    screenshot('falha.png');(root/'falha-estado.json').write_text(json.dumps(observed(),ensure_ascii=False,indent=2)+'\n');raise
finally:
    if app and app.poll() is None:os.killpg(app.pid,signal.SIGTERM);app.wait(timeout=10)
    if log and not log.closed:log.close()
    if manager and manager.poll() is None:manager.terminate();manager.wait(timeout=10)
