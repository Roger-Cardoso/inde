"""Real keyboard/mouse prediction integration on the shared document sheet.
Run on a dedicated Xvfb or explicitly authorized display; no business state injection.
"""
import json,os,signal,sqlite3,subprocess,sys,time
from pathlib import Path
BASE=Path(__file__).resolve().parents[2];sys.path.insert(0,str(BASE))
from ambiente import native_environment
root=Path(sys.argv[1]).resolve();root.mkdir(parents=True,exist_ok=False)
env=native_environment(root/'profile',BASE)
env.update(INDE_PROBE_FAST='1',GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_A11Y='none',GTK_USE_PORTAL='0',G_DEBUG='fatal-criticals')
for key,leaf in [('XDG_CONFIG_HOME','config'),('XDG_DATA_HOME','data'),('XDG_STATE_HOME','state'),('XDG_CACHE_HOME','cache')]:env[key]=str(root/leaf)
# Dedicated Xvfb: start from a known physical keymap before GTK caches it.
subprocess.run(['setxkbmap','-layout','us'],env=env,check=True,capture_output=True)
subprocess.run([str(BASE/'build-nativo/inde_narrative_sections_tests'),str(root/'fixture')],env=env,check=True)
packet=root/'fixture/Projeto.inde';observer=root/'widgets.json';app=log=None;checks=[];states={}
def state():
 try:return json.loads(observer.read_text())
 except (FileNotFoundError,json.JSONDecodeError):return {}
def wait(predicate,why,timeout=35):
 end=time.monotonic()+timeout
 while time.monotonic()<end:
  if (root/'app.log').exists() and (root/'app.log').stat().st_size>1_000_000:raise RuntimeError('Log GTK excedeu limite do teste')
  if app.poll() is not None:raise RuntimeError('Aplicativo encerrou: '+why+'; '+(root/'app.log').read_text()[-2500:])
  s=state()
  if predicate(s):return s
  time.sleep(.08)
 raise RuntimeError(why)
def x(*args):subprocess.run(['xdotool',*map(str,args)],env=env,check=True,capture_output=True,timeout=10)
def controls(s,name=None,label=None):return [c for c in s.get('controls',[]) if c.get('mapped') and c.get('hittable') and c.get('sensitive') and ((name and c['name']==name) or (label and c['label']==label))]
def click(name=None,label=None,button=1):
 last=None;tick=None;stable=0
 def ready(s):
  nonlocal last,tick,stable
  found=controls(s,name,label)
  if not found or tick==s.get('observer_tick'):return False
  tick=s.get('observer_tick');c=found[0];coords=tuple(c[k] for k in ['x','y','width','height']);stable=stable+1 if last==coords else 0;last=coords;return stable>=2
 s=wait(ready,'Controle '+str(name or label));c=controls(s,name,label)[0]
 x('mousemove','--window',c.get('window',s['window']),c['x']+c['width']//2,c['y']+c['height']//2,'click',button)
def fill(name,value):click(name=name);x('key','ctrl+a');x('type','--clearmodifiers','--delay',5,value)
def check(test,label):
 if not test:raise AssertionError(label)
 checks.append(label);print('PREDICTION-CHECK '+label,flush=True)
def shot(name):
 time.sleep(.4);subprocess.run(['import','-window','root',str(root/(name+'.png'))],env=env,check=True,timeout=10)
 states[name]=state();(root/(name+'.json')).write_text(json.dumps(states[name],ensure_ascii=False,indent=2)+'\n')
try:
 log=(root/'app.log').open('w');app=subprocess.Popen([str(BASE/'build-nativo/inde-especial'),'--arquivo-usabilidade',str(packet),str(observer)],env=env,stdout=log,stderr=log,start_new_session=True)
 s=wait(lambda s:'window' in s and not s.get('file_task',{}).get('active') and any(c.get('label')=='Teclado — seções' for c in s.get('controls',[])),'Biblioteca')
 x('windowfocus','--sync',s['window']);x('windowsize',s['window'],1500,1000);click(label='Teclado — seções');wait(lambda s:bool(s.get('objects')),'Folha')
 click(name='specialty-text');original=state()['content'];p=state()['objects']['paragraphs'][-1]
 click(name='writing-paragraph-'+p['paragraph']);x('key','End');x('type','--clearmodifiers','--delay',35,' O cavaleiro ergueu sua es')
 before=wait(lambda s:s.get('content','').endswith(' sua es'),'Texto digitado')['content']
 def predictions(s):return sorted([c for c in s.get('controls',[]) if c.get('mapped') and c['name'].startswith('writing-prediction-') and c['name']!='writing-prediction-popup'],key=lambda c:c['name'])
 s=wait(lambda s:len(predictions(s))>=2,'Popup de previsão',timeout=25);items=predictions(s)
 check(s['content']==before,'Popup não altera o texto');check(any(c['name'].startswith('writing-paragraph-') and c.get('focus') for c in s['controls']),'Popup conserva foco na escrita');shot('01-popup')
 chosen=items[1]['label'].split('  ·  ')[0];x('key','Down','Tab');expected=before[:-2]+chosen
 wait(lambda s:s.get('content')==expected,'Tab aceita segunda sugestão');check(True,'Seta e Tab inserem a sugestão selecionada');shot('02-aceita')
 x('key','ctrl+z');wait(lambda s:s.get('content')==before,'Desfazer aceitação');check(True,'Aceitação é uma operação de undo separada da digitação')
 x('key','ctrl+shift+z');wait(lambda s:s.get('content')==expected,'Refazer aceitação');check(True,'Refazer restaura previsão')
 x('type','--clearmodifiers','--delay',35,' port');wait(lambda s:bool(predictions(s)),'Nova previsão');dismissed=state()['content'];x('key','Escape');time.sleep(.6)
 check(not predictions(state()) and state()['content']==dismissed,'Esc fecha sem inserir e permanece fechado');shot('03-dispensada')
 # Invalidate a visible prediction by moving the caret into its prefix.
 x('key','Left','Right');wait(lambda s:bool(predictions(s)),'Reabrir previsão após movimento');x('key','Left');time.sleep(.5)
 check(not predictions(state()),'Não oferece substituição no meio de uma palavra')
 # Mouse acceptance uses the same canonical transaction.
 x('key','End');s=wait(lambda s:bool(predictions(s)),'Previsão para clique');candidate=predictions(s)[0];expected_click=state()['content'][:-4]+candidate['label'].split('  ·  ')[0]
 click(name=candidate['name']);wait(lambda s:s.get('content')==expected_click,'Clique aceita');check(True,'Clique insere sem perder seleção canônica')
 x('type','--clearmodifiers','--delay',30,' ');s=wait(lambda s:bool(predictions(s)),'Próxima palavra após espaço');check(any('Próxima palavra' in c['label'] or 'Expressão' in c['label'] for c in predictions(s)),'Palavra seguinte funciona mesmo sem bigrama específico');x('key','Escape')
 x('type','--clearmodifiers','--delay',30,'de vez ')
 s=wait(lambda s:any(c['label'].split('  ·  ')[0]=='em quando' for c in predictions(s)),'Expressão contextual portuguesa')
 check(True,'Popup usa a sequência de vez em quando do modelo contextual');shot('05-contexto-portugues');x('key','Escape')
 x('key','ctrl+shift+Left');time.sleep(.4);check(not predictions(state()),'Seleção dispensa popup sem substituir texto');x('key','Right')
 click(name='editor-prediction-settings');wait(lambda s:bool(controls(s,name='prediction-option-enabled')),'Preferências');shot('04-preferencias')
 check(all(controls(state(),name='prediction-option-'+key) for key in ['completion','spelling','next','expression','contextual','learning']),'Cada nível tem controle próprio')
 with sqlite3.connect(root/'data/inde/writing-prediction.sqlite3') as db:check(db.execute('SELECT count(*) FROM choices_scoped').fetchone()[0]>0,'Escolhas aceitas persistem em SQLite fora do projeto')
 click(name='prediction-clear-learning');wait(lambda s:any(c.get('label')=='Aprendizado apagado' for c in s.get('controls',[])),'Limpeza concluída');check(True,'Apagar aprendizado conclui pela interface')
 click(name='prediction-option-enabled');click(label='Fechar');p=state()['objects']['paragraphs'][-1];click(name='writing-paragraph-'+p['paragraph']);x('key','End');x('type','--clearmodifiers','--delay',30,' esp');time.sleep(.8)
 check(not predictions(state()),'Desativar previsões conserva digitação sem popup')
 x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar');time.sleep(1);saved=state()['content'];x('key','ctrl+q');check(app.wait(timeout=60)==0,'Encerramento limpo')
 subprocess.run([str(BASE/'build-nativo/inde_project_file'),'reabrir',str(packet),str(root/'confirmed')],env=env,check=True,capture_output=True)
 with sqlite3.connect(f'file:{root}/confirmed/data/project.sqlite3?mode=ro',uri=True) as db:
  check(db.execute('SELECT content FROM documents WHERE title=?',('Teclado — seções',)).fetchone()[0]==saved,'Texto aceito reabre exatamente como foi salvo')
  check(db.execute('PRAGMA integrity_check').fetchone()[0]=='ok' and not db.execute('PRAGMA foreign_key_check').fetchall(),'Arquivo .inde reabre íntegro após sugestões')
 with sqlite3.connect(root/'data/inde/writing-prediction.sqlite3') as db:check(db.execute('SELECT count(*) FROM choices_scoped').fetchone()[0]==0,'Limpeza remove escolhas sem alterar o projeto')
 messages=(root/'app.log').read_text()
 unexpected=[line for line in messages.splitlines() if 'Gtk-WARNING' in line and "Can't handle >16bit keyvals" not in line]
 check(not unexpected and 'Gtk-CRITICAL' not in messages,'Sem avisos GTK inesperados; regra Compose do sistema identificada separadamente')
 (root/'resultado.json').write_text(json.dumps({'ok':True,'checks':checks,'saved_content':saved},ensure_ascii=False,indent=2)+'\n')
except BaseException:
 if state():(root/'falha.json').write_text(json.dumps(state(),ensure_ascii=False,indent=2))
 raise
finally:
 if app and app.poll() is None:
  os.killpg(app.pid,signal.SIGKILL);app.wait(timeout=10)
 if log:log.close()
