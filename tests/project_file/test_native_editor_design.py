"""New editorial/presentation commands exercised through actual X11 input.
Run on an isolated Xvfb. This driver observes widgets and edits only fixtures.
"""
import json,os,re,signal,sqlite3,subprocess,sys,time
from pathlib import Path
BASE=Path(__file__).resolve().parents[2];sys.path.insert(0,str(BASE))
from ambiente import native_environment
root=Path(sys.argv[1]).resolve();root.mkdir(parents=True,exist_ok=False)
env=native_environment(root/'profile',BASE)
env.update(GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_A11Y='none',GTK_USE_PORTAL='0',G_DEBUG='fatal-criticals')
for key,leaf in [('XDG_CONFIG_HOME','config'),('XDG_DATA_HOME','data'),('XDG_STATE_HOME','state'),('XDG_CACHE_HOME','cache')]:env[key]=str(root/leaf)
fixture=subprocess.run([str(BASE/'build-nativo/inde_editor_design_tests')],env=env,check=True,capture_output=True,text=True)
(root/'fixture.log').write_text(fixture.stdout+fixture.stderr)
source=Path(re.search(r'"(/tmp/inde-design-[^"]+)"',fixture.stdout).group(1))/'fixture.inde'
packet=root/'Projeto.inde';subprocess.run([str(BASE/'build-nativo/inde_project_file'),'converter-blocos',str(source),str(packet)],env=env,check=True,capture_output=True)
observer=root/'widgets.json';app=log=wm=None;checks=[]
def state():
 try:return json.loads(observer.read_text())
 except (FileNotFoundError,json.JSONDecodeError):return {}
def wait(predicate,why,timeout=45):
 end=time.monotonic()+timeout
 while time.monotonic()<end:
  if app.poll() is not None:raise RuntimeError('Aplicativo encerrou: '+why+'; '+(root/'app.log').read_text()[-4000:])
  s=state()
  if predicate(s):return s
  time.sleep(.08)
 raise RuntimeError(why+'; status='+str(state().get('status')))
def x(*args):subprocess.run(['xdotool',*map(str,args)],env=env,check=True,capture_output=True,timeout=10)
def controls(s,name=None,label=None):return [c for c in s.get('controls',[]) if c.get('mapped') and c.get('hittable') and c.get('sensitive') and ((name and c['name']==name) or (label and c['label']==label))]
def click(name=None,label=None,button=1):
 last=None;tick=None;stable=0
 def ready(s):
  nonlocal last,tick,stable
  found=controls(s,name,label)
  if not found:
   target=next((c for c in s.get('controls',[]) if c.get('mapped') and ((name and c['name']==name) or (label and c['label']==label))),None)
   pane=next((c for c in s.get('controls',[]) if c['name']=='native-context-scroll' and c.get('mapped')),None)
   if target and pane and target.get('window')==pane.get('window'):
    x('mousemove','--window',pane.get('window',s['window']),pane['x']+pane['width']//2,pane['y']+pane['height']//2,'click',4 if target['y']<pane['y'] else 5)
   return False
  if tick==s.get('observer_tick'):return False
  tick=s.get('observer_tick');c=found[0];coords=tuple(c[k] for k in ['x','y','width','height']);stable=stable+1 if coords==last else 0;last=coords;return stable>=2
 s=wait(ready,'Controle '+str(name or label));c=controls(s,name,label)[0];x('mousemove','--window',c.get('window',s['window']),c['x']+max(1,c['width']//2),c['y']+max(1,c['height']//2),'click',button)
def reveal(name):
 for _ in range(90):
  if controls(state(),name=name):return
  s=state();target=next((c for c in s.get('controls',[]) if c['name']==name and c.get('mapped')),None)
  pane=next((c for c in s.get('controls',[]) if c['name']=='native-edit-scroll' and c.get('mapped')),None)
  if not target or not pane:raise RuntimeError('Campo ausente '+name)
  x('mousemove','--window',s['window'],pane['x']+pane['width']//2,pane['y']+pane['height']//2,'click',4 if target['y']<pane['y'] else 5);time.sleep(.08)
 raise RuntimeError('Campo fora da tela '+name)
def fill(name,value):reveal(name);click(name=name);x('key','ctrl+a');x('type','--clearmodifiers','--delay',5,str(value))
def choose(name,key):reveal(name);click(name=name);x('key',key,'Return');time.sleep(.2)
def check(ok,message):
 if not ok:raise AssertionError(message)
 checks.append(message);print('INDE-DESIGN-CHECK '+message,flush=True)
def design(s):return s['objects']['design']
def apply():click(name='native-apply');wait(lambda s:not s.get('draft') and not s.get('busy'),'Aplicar formulário')
def shot(name):time.sleep(.4);subprocess.run(['import','-window','root',str(root/(name+'.png'))],env=env,check=True,timeout=10)
def theme(dark):
 click(name='editor-command-search');wait(lambda s:'Enter executa' in ' '.join(s.get('labels',[])),'Comandos');x('type','--clearmodifiers','--delay',8,'Tema escuro' if dark else 'Tema claro');x('key','Return');wait(lambda s:s.get('theme_dark')==dark,'Tema')
try:
 with (root/'wm.log').open('w') as out:wm=subprocess.Popen(['xfwm4','--compositor=off'],env=env,stdout=out,stderr=out)
 time.sleep(.6);log=(root/'app.log').open('w');app=subprocess.Popen([str(BASE/'build-nativo/inde-especial'),'--arquivo-usabilidade',str(packet),str(observer)],env=env,stdout=log,stderr=log,start_new_session=True)
 s=wait(lambda s:'window' in s and not s.get('file_task',{}).get('active') and (s.get('objects') or any(c.get('mapped') and c.get('label')=='Documento compartilhado' for c in s.get('controls',[]))),'Abrir projeto');x('windowactivate','--sync',s['window']);x('windowsize',s['window'],1550,1100)
 if not s.get('objects'):click(label='Documento compartilhado')
 s=wait(lambda s:bool(s.get('objects')),'Folha compartilhada');original=s['content'];ids=[p['paragraph'] for p in s['objects']['paragraphs']]
 library=controls(s,name='writing-library')[0];file=next(c for c in s['controls'] if c.get('mapped') and c.get('label')=='Arquivo');check(library['x']<file['x'],'Biblioteca aparece antes de Arquivo')
 check(any(c.get('role')=='expander' and c.get('label')=='1 · Original' for c in s['controls']),'Manuscrito mostra hierarquia editorial')
 before_view=next(c['value'] for c in state()['controls'] if c['name']=='editorial-view-selector');click(name='editorial-view-selector');x('key','Down','Return')
 wait(lambda s:any(c['name']=='editorial-view-selector' and c.get('value')!=before_view for c in s['controls']),'Selecionar outra organização')
 check(True,'Selecionar outra organização muda a árvore')
 check(state()['content']==original,'Trocar organização não altera a escrita')
 click(name='editor-ruler-properties');wait(lambda s:s.get('draft'),'Guias');fill('native-field-guide-x','120; 360');fill('native-field-guide-y','200');fill('native-field-guide-grid','12');apply()
 wait(lambda s:design(s)['vertical_guides']==[120,360],'Guias persistidas');check(True,'Réguas, guias e passo da grade têm edição real')
 first=state()['objects']['paragraphs'][0];click(name='writing-paragraph-'+first['paragraph']);x('key','Home');click(name='editor-paragraph-properties');wait(lambda s:s.get('draft'),'Parágrafo');fill('native-field-design-p_after','24');fill('native-field-design-p_first_line','18');fill('native-field-design-p_line','1.5');apply()
 wait(lambda s:any(p.get('p_after')==24 for p in design(s)['objects'].values()),'Espaçamento aplicado');check(state()['content']==original,'Parágrafo recebe recuo e espaçamento sem reescrever a prosa')
 click(name='writing-undo');wait(lambda s:not any(p.get('p_after')==24 for p in design(s)['objects'].values()),'Desfazer aparência');check(state()['content']==original,'Desfazer aparência usa o histórico da composição');click(name='writing-redo');wait(lambda s:any(p.get('p_after')==24 for p in design(s)['objects'].values()),'Refazer aparência')
 second=state()['objects']['paragraphs'][1];click(name='writing-paragraph-'+second['paragraph'],button=3);click(name='native-design-'+second['id']);wait(lambda s:s.get('draft'),'Aparência do objeto')
 reveal('native-field-design-mode');click(name='native-field-design-mode');x('key','Down','Down','Return');reveal('native-field-design-wrap');click(name='native-field-design-wrap');x('key','Down','Down','Return')
 for key,value in [('x',420),('y',180),('width',250),('height',100)]:fill('native-field-design-'+key,value)
 apply();wait(lambda s:design(s)['objects'].get(second['id'],{}).get('mode')=='free','Objeto flutuante')
 check(state()['content']==original,'Objeto flutuante preserva texto e sequência autoral')
 def motion(dx,dy,resize=False,cancel=False):
  s=wait(lambda s:controls(s,name='writing-paragraph-'+second['paragraph']),'Objeto para arrastar');c=controls(s,name='writing-paragraph-'+second['paragraph'])[0];sx=c['x']+c['width']//2;sy=c['y']+c['height']//2
  x('keydown','Control_L');
  if resize:x('keydown','Shift_L')
  x('mousemove','--window',s['window'],sx,sy,'mousedown',1)
  try:
   for fraction in [.25,.5,.75,1]:x('mousemove','--window',s['window'],round(sx+dx*fraction),round(sy+dy*fraction));time.sleep(.12)
   if cancel:x('key','Escape')
  finally:
   x('mouseup',1)
   if resize:x('keyup','Shift_L')
   x('keyup','Control_L')
 motion(60,36);wait(lambda s:design(s)['objects'][second['id']].get('x')==480 and design(s)['objects'][second['id']].get('y')==216,'Movimentar com precisão')
 check(state()['content']==original,'Ctrl arrastar move com encaixe sem alterar a escrita')
 motion(48,24,resize=True);wait(lambda s:design(s)['objects'][second['id']].get('width')==300,'Redimensionar objeto')
 check(design(state())['objects'][second['id']]['height']==120,'Ctrl Shift arrastar preserva a proporção')
 before_cancel=design(state())['objects'][second['id']].copy();motion(48,24,cancel=True);time.sleep(.3);check(design(state())['objects'][second['id']]==before_cancel,'Escape cancela a movimentação sem gravar')
 for dark in [False,True]:
  theme(dark);shot('folha-'+str(dark));click(name='editor-paper-prepare');wait(lambda s:any(c.get('mapped') and c['name']=='editor-paper-page' for c in s['controls']),'Prévia de páginas');shot('papel-'+str(dark));check(state()['content']==original,'Prévia de impressão preserva o manuscrito no tema '+str(dark));click(name='editor-output-close')
 click(name='editor-html-prepare');wait(lambda s:controls(s,name='editor-html-browser-preview'),'Prévia HTML');check(not any(c.get('mapped') and c['name']=='editor-html-source' for c in state()['controls']),'Preparação HTML apresenta leitura, sem editor de código');shot('html');click(name='editor-output-close')
 check([p['paragraph'] for p in state()['objects']['paragraphs']]==ids,'Identidades dos parágrafos permanecem estáveis')
 first=state()['objects']['paragraphs'][0];click(name='writing-paragraph-'+first['paragraph']);x('key','End','Return');x('type','--clearmodifiers','--delay',0,'Continuacao.')
 expected=original.split('\n')[0]+'\nContinuacao.\n'+'\n'.join(original.split('\n')[1:]);wait(lambda s:s['content']==expected,'Escrever imediatamente no parágrafo estilizado')
 new=next(p for p in state()['objects']['paragraphs'] if p['text']=='Continuacao.');check(design(state())['objects'][new['id']].get('p_after')==24 and design(state())['objects'][new['id']].get('p_line')==1.5,'Enter herda a tipografia e mantém a escrita no novo bloco');original=expected

 x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar arquivo');time.sleep(1);x('key','ctrl+q');check(app.wait(timeout=60)==0,'Encerramento normal após editar e preparar saída')
 subprocess.run([str(BASE/'build-nativo/inde_project_file'),'reabrir',str(packet),str(root/'confirmed')],env=env,check=True,capture_output=True)
 with sqlite3.connect(f'file:{root}/confirmed/data/project.sqlite3?mode=ro',uri=True) as db:
  check(db.execute('PRAGMA integrity_check').fetchone()[0]=='ok' and not db.execute('PRAGMA foreign_key_check').fetchall(),'Arquivo único preserva integridade e vínculos')
  check(db.execute("SELECT content FROM documents WHERE title='Documento compartilhado'").fetchone()[0]==original,'Arquivo único conserva texto exato')
 check(not any(t in (root/'app.log').read_text() for t in ['CRITICAL','Theme parser error','Segmentation fault']),'Sem críticos GTK ou erros de tema')
 (root/'resultado.json').write_text(json.dumps({'passed':checks},ensure_ascii=False,indent=2)+'\n')
finally:
 if app and app.poll() is None:os.killpg(app.pid,signal.SIGTERM);app.wait(timeout=10)
 if log:log.close()
 if wm and wm.poll() is None:wm.terminate();wm.wait(timeout=10)
