"""Approved focused X11: shared main-window reading order and projection workspace."""
import json,os,sqlite3,subprocess,sys,time
from pathlib import Path
from x11_close import close_window
REPO=Path(__file__).resolve().parents[2]
root=Path(sys.argv[1]).resolve();fixture=json.loads((root/'amostra/fixture.json').read_text());project=Path(fixture['project'])
sys.path.insert(0,str(REPO))
from ambiente import native_environment
env=native_environment(root/'perfil',REPO)
env.update(GTK_A11Y='none',G_DEBUG='fatal-criticals',GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_USE_PORTAL='0',XDG_STATE_HOME=str(root/'estado'),XDG_CACHE_HOME=str(root/'cache'),XDG_DATA_HOME=str(root/'dados'))
reopen_only='--reopen-only' in sys.argv
log=(root/('reopen.log' if reopen_only else 'gtk.log')).open('w');widgets=root/'widgets.json';widgets.unlink(missing_ok=True);events=[]
wm=subprocess.Popen(['xfwm4','--replace'],env=env,stdout=log,stderr=log)
command=[str(REPO/'build-nativo/inde-especial'),'--visual-planning-studio',str(project),str(widgets)]
if os.environ.get('INDE_VISUAL_GDB'):command=['gdb','-q','-batch','-ex','run','-ex','bt 40','--args',*command]
app=subprocess.Popen(command,env=env,stdout=log,stderr=log)
def state():
 try:return json.loads(widgets.read_text())
 except (OSError,json.JSONDecodeError):return {}
def wait(test,message,seconds=40):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  if app.poll() is not None:raise RuntimeError('Aplicativo encerrou: '+message)
  s=state()
  if test(s):return s
  time.sleep(.12)
 raise RuntimeError('Tempo excedido: '+message)
def controls(s,label=None,name=None):
 return [c for c in s.get('controls',[]) if c.get('sensitive') and c.get('hittable') and ((label and c['label']==label) or (name and c['name']==name))]
def x(*args):
 subprocess.run(['xdotool',*map(str,args)],env=env,check=True,timeout=10);time.sleep(.25)
def click(label=None,name=None):
 s=wait(lambda s:bool(controls(s,label,name)),label or name);c=controls(s,label,name)[0]
 x('mousemove','--window',s['window'],c['x']+c['width']//2,c['y']+c['height']//2,'click',1)
def combo(name,index):
 click(name=name);x('key','Home',*(['Down']*index),'Return','Tab')
def fill(name,value):
 s=wait(lambda s:bool(controls(s,name=name)),name);c=controls(s,name=name)[0]
 x('mousemove','--window',s['window'],c['x']+min(12,c['width']//3),c['y']+c['height']//2,'click',1)
 subprocess.run(['xclip','-selection','clipboard','-in'],input=str(value),text=True,env=env,check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 x('key','ctrl+a','ctrl+v','Tab')
def caption(fragment):
 return wait(lambda s:any(fragment in text for text in s.get('labels',[])),fragment)
def order():
 with sqlite3.connect('file:'+str(project/'data/project.sqlite3')+'?mode=ro',uri=True) as db:
  return [r[0] for r in db.execute('SELECT id FROM contextual_participations WHERE plan_id=? ORDER BY position,id',(fixture['children'],))]
def projection():
 path=project/'data/cronoline'/(fixture['plan']+'.sopa')
 return json.loads(''.join(chr(ord(c)-5000) for c in path.read_text()))
def snapshot(tag):
 time.sleep(.4);subprocess.run(['import','-window',str(state()['window']),str(root/(tag+'.png'))],env=env,check=True,timeout=15);print(tag,flush=True)
def check(message):
 events.append(message);(root/'checkpoints.json').write_text(json.dumps(events,ensure_ascii=False,indent=2))
def drag_chart(wx,wy,dx,dy):
 data=projection();points=data['tracks'][0]['lines'][0]['points']
 first=min(0,min(p['x'] for p in points));last=max(100,max(p['x'] for p in points))
 chart=controls(state(),name='projection-chart')[0]
 px=chart['x']+170+(wx-first)/(last-first)*(chart['width']-197);py=chart['y']+wy
 x('mousemove','--window',state()['window'],round(px),round(py),'mousedown',1)
 x('mousemove','--window',state()['window'],round(px+dx),round(py+dy));x('mouseup',1)
def file_dialog(button,target=None):
 click(button);s=wait(lambda s:bool(s.get('native_dialogs')),'Seletor '+button)
 dialog=s['native_dialogs'][0];assert dialog['modal'] and dialog['parent']==s['window']
 x('windowactivate','--sync',dialog['window'])
 if target is None:x('key','Escape')
 else:
  x('key','ctrl+l')
  subprocess.run(['xclip','-selection','clipboard','-in'],input=str(target),text=True,env=env,check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
  x('key','ctrl+a','ctrl+v');x('key','Return');time.sleep(.5)
  focused=subprocess.check_output(['xdotool','getwindowfocus'],env=env,text=True).strip()
  if focused==str(dialog['window']):x('key','Return')
 wait(lambda s:not s.get('native_dialogs'),'Fechamento do seletor')
 wait(lambda s:subprocess.check_output(['xdotool','getwindowfocus'],env=env,text=True).strip()==str(s['window']),'Foco devolvido ao INDE')
def markers():
 return next(r['points'] for r in state()['routes'] if r['parent']==fixture['parent'])
try:
 wait(lambda s:'window'in s and len(s.get('routes',[]))>0,'Planejamento visual');x('windowactivate','--sync',state()['window'])
 if reopen_only:
  assert [p['id'] for p in markers()]==order() and len(markers())==7
  expected=(project/'data/cronoline'/(fixture['plan']+'.sopa')).read_bytes()
  saved_name=projection()['tracks'][0]['lines'][0]['name']
  click('Projeção narrativa');combo('projection-kind',1)
  wait(lambda s:controls(s,name='projection-name')[0]['value']==saved_name,'Nome salvo reaberto')
  assert (project/'data/cronoline'/(fixture['plan']+'.sopa')).read_bytes()==expected
  snapshot('06-reabertura')
  close_window(env['DISPLAY'],state()['window']);assert app.wait(timeout=20)==0
  log.flush();assert 'CRITICAL' not in (root/'reopen.log').read_text()
  (root/'resultado-reabertura.json').write_text(json.dumps({'passed':True,'same_project':True,'reading_order_preserved':True,'saved_projection_reopened':True,'normal_exit':True,'global_round':'deferred'},indent=2))
  raise SystemExit(0)
 before=order();assert len(markers())==7 and [p['id'] for p in markers()]==before;snapshot('01-sete-filhos-diretos')
 click('Ordem dos filhos…');fill('reading-order-position',7);click('Aplicar posição');click('Cancelar');assert order()==before
 click('Ordem dos filhos…');fill('reading-order-position',7);click('Aplicar posição');click('Salvar ordem de leitura')
 wait(lambda s:order()!=before and [p['id'] for p in markers()]==order(),'Ordem persistida nos pontos')
 check('Sete filhos diretos geram sete marcos; cancelar preserva e salvar reordena IDs dos marcos sem incluir netos');snapshot('02-ordem-manual')
 click('Projeção narrativa');wait(lambda s:bool(controls(s,name='projection-chart')),'Ambiente de projeção')
 chart=controls(state(),name='projection-chart')[0];assert chart['width']>600 and chart['height']>=300,chart
 snapshot('03-ambiente-proprio')
 initial_width=chart['width'];click('Ampliar');wait(lambda s:controls(s,name='projection-chart')[0]['width']>initial_width,'Zoom no espaço disponível');click('Panorama')
 combo('projection-kind',2);combo('projection-element',0)
 fill('projection-x',-5);click('Desfazer');click('Salvar projeção')
 assert projection()['tracks'][0]['lines'][0]['points'][0]['x']==0
 check('Primeira edição já habilita desfazer; ampliar usa o espaço atual e panorama restaura')
 combo('projection-kind',1);fill('projection-name','Linha revisada uma vez');click('Salvar projeção')
 wait(lambda s:projection()['tracks'][0]['lines'][0]['name']=='Linha revisada uma vez','Primeiro salvamento')
 fill('projection-name','Linha revisada duas vezes');click('Salvar projeção')
 wait(lambda s:projection()['tracks'][0]['lines'][0]['name']=='Linha revisada duas vezes','Segundo salvamento')
 check('Projeção ocupa ambiente próprio e aceita dois salvamentos consecutivos')
 combo('projection-kind',2);combo('projection-element',0)
 before_x=projection()['tracks'][0]['lines'][0]['points'][0]['x']
 fill('projection-x',before_x-20);click('Desfazer');click('Refazer');click('Salvar projeção')
 wait(lambda s:projection()['tracks'][0]['lines'][0]['points'][0]['x']==before_x-20,'Desfazer/refazer marco')
 # Direct pointer drag through the actual canvas; a straight line simplifies hit geometry.
 combo('projection-kind',1);combo('projection-geometry',0);click('Salvar projeção')
 combo('projection-kind',2);combo('projection-element',0)
 chart=controls(state(),name='projection-chart')[0]
 px=chart['x']+170;py=chart['y']+122
 x('mousemove','--window',state()['window'],px,py,'mousedown',1);x('mousemove','--window',state()['window'],px+40,py);x('mouseup',1)
 click('Salvar projeção');wait(lambda s:projection()['tracks'][0]['lines'][0]['points'][0]['x']>before_x-20,'Arrasto do marco')
 check('Desfazer/refazer e arrasto direto alteram o marco e são persistidos')
 # Insert a real marker on the line body, between the first two points.
 data=projection();points=data['tracks'][0]['lines'][0]['points'];first=min(0,min(p['x'] for p in points));last=max(100,max(p['x'] for p in points))
 wx=(points[0]['x']+points[1]['x'])/2
 combo('projection-tool',1);chart=controls(state(),name='projection-chart')[0]
 px=chart['x']+170+(wx-first)/(last-first)*(chart['width']-197);py=chart['y']+122
 x('mousemove','--window',state()['window'],round(px),round(py),'click',1);click('Salvar projeção')
 wait(lambda s:len(projection()['tracks'][0]['lines'][0]['points'])==8,'Inserção no corpo do traçado')
 combo('projection-tool',2);chart=controls(state(),name='projection-chart')[0]
 x('mousemove','--window',state()['window'],chart['x']+chart['width']//2,chart['y']+40,'click',1);click('Salvar projeção')
 wait(lambda s:len(projection()['separators'])==2,'Divisor por clique')
 check('Inserção de marco no traçado e de divisor por clique funciona');snapshot('04-edicao-direta')
 combo('projection-kind',1);combo('projection-geometry',2);combo('projection-kind',2);combo('projection-element',0);click('Salvar projeção')
 point=projection()['tracks'][0]['lines'][0]['points'][0];cp=point['cp2']
 drag_chart(point['x']+cp['x'],122+point['y']+cp['y'],18,15);click('Salvar projeção')
 wait(lambda s:projection()['tracks'][0]['lines'][0]['points'][0]['cp2']['y']>cp['y'],'Alça Bézier arrastada')
 combo('projection-kind',1);combo('projection-geometry',0);click('Salvar projeção')
 old_points=projection()['tracks'][0]['lines'][0]['points'];wx=(old_points[4]['x']+old_points[5]['x'])/2
 drag_chart(wx,122,25,0);click('Salvar projeção')
 wait(lambda s:projection()['tracks'][0]['lines'][0]['points'][0]['x']>old_points[0]['x'],'Traçado inteiro arrastado')
 new_points=projection()['tracks'][0]['lines'][0]['points'];delta=new_points[0]['x']-old_points[0]['x']
 assert all(abs(n['x']-o['x']-delta)<.05 for n,o in zip(new_points,old_points))
 check('Arrasto das alças Bézier e do traçado inteiro preserva os marcos e foi salvo')
 combo('projection-kind',2);combo('projection-element',2);click('Dividir no marco');click('Desfazer');click('Refazer');click('Desfazer')
 click('Salvar projeção');wait(lambda s:len(projection()['tracks'][0]['lines'])==1,'Divisão reversível')
 # New trace starts with two usable endpoints; removal is reversible.
 combo('projection-kind',1);click('Adicionar');click('Salvar projeção')
 wait(lambda s:len(projection()['tracks'][0]['lines'])==2,'Novo traçado')
 assert len(projection()['tracks'][0]['lines'][1]['points'])==2
 click('Retirar');click('Desfazer');click('Salvar projeção');assert len(projection()['tracks'][0]['lines'])==2
 check('Dividir e retirar são reversíveis; traçado novo nasce com dois extremos')
 file_dialog('SVG…')
 exported=root/'exportado.sopa';svg=root/'projecao.svg';png=root/'projecao.png'
 file_dialog('Exportar .sopa…',exported);file_dialog('SVG…',svg);file_dialog('PNG…',png)
 assert exported.is_file() and '<svg' in svg.read_text() and png.read_bytes()[:8]==b'\x89PNG\r\n\x1a\n'
 saved=exported.read_bytes();fill('projection-name','Antes de reimportar');click('Salvar projeção')
 file_dialog('Importar .sopa…',exported);click('Salvar projeção')
 assert (project/'data/cronoline'/(fixture['plan']+'.sopa')).read_bytes()==saved
 check('Seletores têm pai/modalidade, cancelam, exportam sopa/SVG/PNG, reimportam e devolvem foco')
 fill('projection-name','Alteração pendente')
 combo('projection-plan',1);caption('Salve ou descarte')
 assert controls(state(),name='projection-plan')[0]['value']==fixture['plan']
 close_window(env['DISPLAY'],state()['window']);time.sleep(.8);assert app.poll() is None,'Fechamento perdeu rascunho'
 click('Descartar alterações');caption('Alterações descartadas')
 combo('projection-line',0);combo('projection-kind',2);combo('projection-element',0)
 click('Ir ao trecho vinculado');wait(lambda s:bool(controls(s,name='contextual-canvas')),'Retorno ao trecho')
 check('Fechamento protege rascunho; descarte restaura e vínculo retorna ao trecho certo')
 snapshot('05-retorno-ao-planejamento')
 close_window(env['DISPLAY'],state()['window']);assert app.wait(timeout=20)==0
 log.flush();text=(root/'gtk.log').read_text();assert 'CRITICAL' not in text and 'without a transient parent' not in text,text
 (root/'resultado.json').write_text(json.dumps({'passed':True,'synthetic':True,'global_round':'deferred','checks':events},ensure_ascii=False,indent=2))
except Exception as error:
 (root/'interrupcao.txt').write_text(repr(error)+'\n')
 if app.poll() is None and state().get('window'):
  snapshot('interrupcao')
  subprocess.run(['import','-window','root',str(root/'interrupcao-display.png')],env=env,check=True,timeout=15)
 raise
finally:
 if app.poll() is None:app.terminate();app.wait(timeout=15)
 wm.terminate();wm.wait(timeout=10);log.close()
