"""Real-input page geometry and local tools at desktop and compact window sizes."""
import hashlib,json,os,signal,subprocess,sys,time
from pathlib import Path
BASE=Path(__file__).resolve().parents[2];sys.path.insert(0,str(BASE))
from ambiente import native_environment
from native_diagnostics import collect_startup_diagnostics
root=Path(sys.argv[1]).resolve();root.mkdir(parents=True,exist_ok=False)
executable=Path(os.environ.get('INDE_TEST_EXECUTABLE',BASE/'build-nativo/inde-especial')).resolve()
(root/'binary.json').write_text(json.dumps({'executable':str(executable),'sha256':hashlib.sha256(executable.read_bytes()).hexdigest()},indent=2))
env=native_environment(root/'profile',BASE)
env.update(INDE_PROBE_FAST='1',GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_A11Y='none',GTK_USE_PORTAL='0',G_DEBUG='fatal-criticals')
for k,v in [('XDG_CONFIG_HOME','config'),('XDG_DATA_HOME','data'),('XDG_STATE_HOME','state'),('XDG_CACHE_HOME','cache')]:env[k]=str(root/v)
if os.environ.get('INDE_AUDIT_FONT'):
 settings=root/'config/gtk-4.0/settings.ini';settings.parent.mkdir(parents=True)
 settings.write_text('[Settings]\ngtk-font-name='+os.environ['INDE_AUDIT_FONT']+'\n')
(root/'environment.json').write_text(json.dumps({k:env.get(k) for k in ('LANG','LC_ALL','GTK_THEME','GDK_SCALE','GDK_DPI_SCALE','INDE_AUDIT_FONT')},indent=2))
subprocess.run(['setxkbmap','-layout','us'],env=env,check=True,capture_output=True)
extended='--extended' in sys.argv[2:]
if extended:
 subprocess.run([str(BASE/'build-nativo/inde_implementation_demo'),str(root/'fixture')],env=env,check=True,capture_output=True)
 source=root/'fixture';packet=source/'DEMONSTRACAO.inde';title='A ponte'
else:
 fixture=subprocess.run([str(BASE/'build-nativo/inde_editor_semantic_tests')],env=env,check=True,capture_output=True,text=True).stdout
 source=Path(fixture.strip().split(' checks ')[-1].strip('"'));packet=root/'DEMONSTRACAO.inde';title='Conversa — marcações'
 subprocess.run([str(BASE/'build-nativo/inde_project_file'),'converter-blocos',str(source/'fixture.inde'),str(packet)],env=env,check=True,capture_output=True)
observer=root/'widgets.json';checks=[];app=None;log=None

def state():
 try:return json.loads(observer.read_text())
 except (FileNotFoundError,json.JSONDecodeError):return {}
def controls(s,name=None,label=None):return [c for c in s.get('controls',[]) if c.get('mapped') and c.get('hittable') and c.get('sensitive') and ((name and c['name']==name) or (label and c['label']==label))]
def wait(fn,why,timeout=35):
 until=time.monotonic()+timeout
 while time.monotonic()<until:
  if app.poll() is not None:
   if why=='Abrir':collect_startup_diagnostics(executable,packet,env,root)
   raise RuntimeError('Encerrou '+why)
  s=state()
  if fn(s):return s
  time.sleep(.08)
 raise RuntimeError(why+' '+json.dumps(state(),ensure_ascii=False)[:1500])
def x(*args):subprocess.run(['xdotool',*map(str,args)],env=env,check=True,capture_output=True,timeout=15)
def key(*args):x('key',*args);time.sleep(.38)
def visible(name):
 for _ in range(12):
  s=state()
  if controls(s,name=name):return
  target=next((c for c in s.get('controls',[]) if c['name']==name and c.get('mapped')),None)
  scrollers=controls(s,name='native-edit-scroll')
  if not target or not scrollers:return
  c=scrollers[0];x('mousemove','--window',c.get('window',s['window']),c['x']+c['width']//2,c['y']+c['height']//2,'click','--repeat','2','--delay','100',4 if target['y']<c['y'] else 5);time.sleep(.2)
def click(name=None,label=None):
 if name:visible(name)
 s=wait(lambda s:controls(s,name,label),'Controle '+str(name or label));time.sleep(.5)
 c=controls(state(),name,label)[0];x('mousemove','--window',c.get('window',s['window']),c['x']+c['width']//2,c['y']+c['height']//2,'click',1);time.sleep(.3)
def check(value,why):
 if not value:raise AssertionError(why)
 checks.append(why);print('NAV-CHECK '+why,flush=True)
def menu(*path):
 key('F2');wait(lambda s:controls(s,name='native-navigation-heading'),'Menu F2')
 for k in path:
  previous=controls(state(),name='native-navigation-heading');heading=previous[0].get('label') if previous else ''
  key(k)
  wait(lambda s:not controls(s,name='native-navigation-heading') or controls(s,name='native-navigation-heading')[0].get('label')!=heading,'Escolha no navegador '+k)
def shot(name):subprocess.run(['import','-window','root',str(root/(name+'.png'))],env=env,check=True,capture_output=True);(root/(name+'.json')).write_text(json.dumps(state(),ensure_ascii=False,indent=2))
def launch():
 global app,log
 observer.unlink(missing_ok=True);log=(root/('app-'+str(len(checks))+'.log')).open('w');app=subprocess.Popen([str(executable),'--arquivo-usabilidade',str(packet),str(observer)],env=env,stdout=log,stderr=log,start_new_session=True)
 s=wait(lambda s:'window' in s and not s.get('file_task',{}).get('active'),'Abrir');x('windowfocus','--sync',s['window']);x('windowsize',s['window'],1500,1100);time.sleep(1)

routes=[('obras',('1',)),('plano',('2','1')),('personagens',('2','2')),('relacoes',('2','3')),('tempo',('2','4','1')),('calendarios',('2','4','2')),('cronologia',('2','4','3')),('mapas',('2','5')),('biblioteca',('3','1')),('comic',('3','3')),('revisao',('4',)),('manuscrito',('5',))]+[('publicar-'+str(i),('6',str(i))) for i in range(1,7)]
if os.environ.get('INDE_AUDIT_ROUTES'):
 routes=[r for r in routes if r[0] in os.environ['INDE_AUDIT_ROUTES'].split(',')]
results=[]
def geometry():
 raw=subprocess.run(['xdotool','getwindowgeometry','--shell',str(state()['window'])],env=env,capture_output=True,text=True,check=True).stdout
 return {k:int(v) for line in raw.splitlines() if '=' in line for k,v in [line.split('=',1)]}
def inside(c,g):return c['x']>=-2 and c['y']>=-2 and c['x']+c['width']<=g['WIDTH']+2 and c['y']+c['height']<=g['HEIGHT']+2
critical={'personagens':'native-planning-toolbar','cronologia':'native-timeline-tools','biblioteca':'native-library-toolbar','comic':'native-comic-toolbar','manuscrito':'native-manuscript-organization','mapas':'native-cartography-pages'}
try:
 launch()
 for width,height in [tuple(map(int,v.split("x"))) for v in os.environ.get("INDE_AUDIT_SIZES","1280x800,960x700").split(",")]:
  x('windowsize',state()['window'],width,height);time.sleep(.8)
  for label,path in routes:
   menu(*path);wait(lambda s:not controls(s,name='native-navigation-heading'),'Destino '+label);x('windowsize',state()['window'],width,height);time.sleep(.8)
   shot(str(width)+'-'+label)
   g=geometry();check(g['WIDTH']<=width+2 and g['HEIGHT']<=height+2,'Janela respeita '+str(width)+'x'+str(height)+' em '+label+'; obtida '+str(g))
   name=critical.get(label,'native-publication-pages' if label.startswith('publicar') else None)
   if name:
    c=wait(lambda s:controls(s,name=name),'Instrumentos '+label)
    check(inside(controls(c,name=name)[0],g),'Controles locais dentro da janela em '+label)
   if label=='biblioteca':
    flow=controls(state(),name='native-library-toolbar')[0];recovery=controls(state(),label='Recuperação')[0]
    check(recovery['y']>=flow['y'] and recovery['y']+recovery['height']<=flow['y']+flow['height'],'Recuperação integra a mesma barra da Biblioteca')
   geometry_text=str(g)
   results.append({'page':label,'requested':[width,height],'geometry':geometry_text,'controls':len(state().get('controls',[]))});(root/'pages.json').write_text(json.dumps(results,ensure_ascii=False,indent=2));print('PAGE '+str(width)+' '+label,flush=True)
  menu('3','1');wait(lambda s:controls(s,label=title),'Biblioteca');click(label=title);wait(lambda s:bool(s.get('objects')),'Folha')
  for tab in ['text','semantic','structure','composition']:
   click(name='specialty-'+tab);time.sleep(.5)
   g=geometry();shot(str(width)+'-editor-'+tab)
   check(g['WIDTH']<=width+2 and g['HEIGHT']<=height+2,'Editor '+tab+' respeita janela '+str(width)+'x'+str(height)+'; obtida '+str(g))
   check(inside(controls(state(),name='native-editor-view-tools')[0],g),'Barra local do editor cabe em '+str(width))
   check(all(controls(state(),name='specialty-'+t) for t in ['text','semantic','structure','composition']),'Abas diretamente acessíveis em '+str(width))
   nav=controls(state(),name='editor-navigation');check(not nav or nav[0]['width']<=310,'Painel local conserva espaço para o texto em '+str(width))
   shot(str(width)+'-editor-'+tab)
 # The same overlay supports an entirely mouse-driven consultation and return.
 p=state()['objects']['paragraphs'][0];paragraph='writing-paragraph-'+p['paragraph'];click(name=paragraph);key('Home','Right','shift+Right');before=state();selection=(before['cursor'],before['bound']);text=before['content']
 c=controls(state(),name=paragraph)[0];x('mousemove','--window',state()['window'],c['x']+30,c['y']+15,'click',2);wait(lambda s:controls(s,name='native-navigation-heading'),'Mouse abre menu')
 click(name='native-navigation-choice-2');wait(lambda s:controls(s,name='native-navigation-heading')[0]['label']=='Planejar','Planejar pelo mouse');click(name='native-navigation-choice-2');wait(lambda s:controls(s,name='native-planning-search'),'Personagens pelo mouse')
 c=controls(state(),name='native-planning-search')[0];x('mousemove','--window',state()['window'],c['x']+30,c['y']+15,'click',2);wait(lambda s:controls(s,name='native-navigation-resume'),'Mouse reabre menu');click(name='native-navigation-resume');wait(lambda s:controls(s,name=paragraph),'Mouse retoma escrita');time.sleep(.7)
 check((state()['cursor'],state()['bound'])==selection and state()['content']==text,'Consulta e retorno somente pelo mouse conservam seleção e texto')
 scroll=controls(state(),name='native-sheet-scroll')[0];old_y=scroll['scroll_y'];x('mousemove','--window',state()['window'],scroll['x']+scroll['width']//2,scroll['y']+scroll['height']//2,'click','--repeat','4','--delay','100',5);time.sleep(.8)
 check(controls(state(),name='native-sheet-scroll')[0]['scroll_y']>old_y and not controls(state(),name='native-navigation-heading'),'Girar a roda continua rolando o texto')
 for label,path in [('dinamica',('2','6')),('dicionarios',('8','1')),('previsoes',('8','4','2')),('preferencias',('8','5')),('ajuda',('8','6'))]:
  menu(*path);wait(lambda s:controls(s,label='Fechar'),'Abrir '+label);time.sleep(.4);g=geometry()
  check(g['WIDTH']<=width+2 and g['HEIGHT']<=height+2,'Formulário '+label+' não amplia a janela')
  check(inside(controls(state(),label='Fechar')[0],g),'Fechar formulário '+label+' permanece acessível');shot(str(width)+'-'+label)
  click(label='Fechar');wait(lambda s:controls(s,name='native-editor-view-tools'),'Voltar de '+label)
 key('ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar');key('ctrl+q');check(app.wait(timeout=60)==0,'Encerramento limpo')
 (root/'pages.json').write_text(json.dumps(results,ensure_ascii=False,indent=2));(root/'result.json').write_text(json.dumps({'passed':checks},ensure_ascii=False,indent=2))
except Exception:
 try:
  shot('failure')
  (root/'failure-geometry.json').write_text(json.dumps(geometry(),indent=2))
 except Exception as diagnostic_error:
  (root/'diagnostic-error.txt').write_text(str(diagnostic_error))
 (root/'failure.json').write_text(json.dumps(state(),ensure_ascii=False,indent=2));raise
finally:
 if app and app.poll() is None:os.killpg(app.pid,signal.SIGTERM);app.wait(timeout=15)
 if log and not log.closed:log.close()
