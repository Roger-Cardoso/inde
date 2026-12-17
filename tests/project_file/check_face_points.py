"""Focused X11: edit direct-child markers on a planning block's face."""
import json,os,sqlite3,subprocess,sys,time
from pathlib import Path
from x11_close import close_window
REPO=Path(__file__).resolve().parents[2];sys.path.insert(0,str(REPO))
from ambiente import native_environment
root=Path(sys.argv[1]).resolve();fixture=json.loads((root/'amostra/fixture.json').read_text());project=Path(fixture['project'])
reopen='--reopen-only' in sys.argv
env=native_environment(root/'perfil',REPO);env.update(GTK_A11Y='none',G_DEBUG='fatal-criticals',GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_USE_PORTAL='0',XDG_STATE_HOME=str(root/'estado'),XDG_CACHE_HOME=str(root/'cache'),XDG_DATA_HOME=str(root/'dados'))
widgets=root/'widgets-face.json';widgets.unlink(missing_ok=True)
log=(root/('reopen-face.log' if reopen else 'face.log')).open('w');events=[]
wm=subprocess.Popen(['xfwm4','--replace'],env=env,stdout=log,stderr=log)
app=subprocess.Popen([str(REPO/'build-nativo/inde-especial'),'--visual-planning-studio',str(project),str(widgets)],env=env,stdout=log,stderr=log)
def state():
 try:return json.loads(widgets.read_text())
 except (OSError,json.JSONDecodeError):return {}
def wait(test,message,seconds=35):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  if app.poll() is not None:raise RuntimeError('INDE encerrou: '+message)
  s=state()
  if test(s):return s
  time.sleep(.1)
 raise RuntimeError('Tempo excedido: '+message)
def control(s,label=None,name=None):
 return [c for c in s.get('controls',[]) if c.get('sensitive') and c.get('hittable') and ((label and c['label']==label) or (name and c['name']==name))]
def x(*args):
 subprocess.run(['xdotool',*map(str,args)],env=env,check=True,timeout=10);time.sleep(.2)
def click(label=None,name=None):
 s=wait(lambda s:bool(control(s,label,name)),label or name);c=control(s,label,name)[0]
 x('mousemove','--window',s['window'],c['x']+c['width']//2,c['y']+c['height']//2,'click',1)
def route(s=None):return next(r for r in (s or state())['routes'] if r['parent']==fixture['parent'])
def positions(s=None):return [(p['id'],p['x'],p['y']) for p in route(s)['points']]
def frame(s=None):return route(s)['frame']
def records():
 with sqlite3.connect('file:'+str(project/'data/project.sqlite3')+'?mode=ro',uri=True) as db:
  return db.execute('SELECT child_id,x,y FROM contextual_visual_points WHERE visual_id=? ORDER BY child_id',(route()['visual_id'],)).fetchall()
def screen(wx,wy):
 s=state();r=route(s);c=control(s,name='contextual-canvas')[0];cx,cy,zoom=r['camera']
 return round(c['x']+(wx-cx)*zoom),round(c['y']+(wy-cy)*zoom)
def marker_screen(index):
 s=state();r=route(s);v=r['frame'];p=r['points'][index]
 h=max(1,v['height']-(120 if v['expanded'] else 58))
 return screen(v['x']+16+(v['width']-32)*p['x'],v['y']+44+h*p['y'])
def drag_at(px,py,dx,dy,cancel=False):
 x('mousemove','--window',state()['window'],px,py,'mousedown',1)
 x('mousemove','--window',state()['window'],round(px+dx),round(py+dy))
 if cancel:x('key','Escape')
 x('mouseup',1)
def drag(index,dx,dy,cancel=False):drag_at(*marker_screen(index),dx,dy,cancel)
def shape(index,expected):
 click('Disposição…');wait(lambda s:bool(control(s,name='contextual-route-shape')),'Aparência')
 for forbidden in ['Posição horizontal','Posição vertical','Extensão horizontal','Altura visual','Perfil do traçado','Alturas dos cinco pontos']:
  assert not any(forbidden in t for t in state()['labels']),forbidden
 click(name='contextual-route-shape');x('key','Home',*(['Down']*index),'Return','Tab');click('Salvar disposição')
 wait(lambda s:route(s)['shape']==expected,'Forma '+expected)
def select_parent():
 v=frame();px,py=screen(v['x']+60,v['y']+16);x('mousemove','--window',state()['window'],px,py,'click',1)
def snapshot(tag):
 time.sleep(.35);subprocess.run(['import','-window',str(state()['window']),str(root/(tag+'.png'))],env=env,check=True,timeout=15);print(tag,flush=True)
def check(message):
 events.append(message);(root/'checkpoints-face.json').write_text(json.dumps(events,ensure_ascii=False,indent=2))
try:
 wait(lambda s:'window' in s and any(r.get('frame') for r in s.get('routes',[])),'Canvas e marcos');x('windowactivate','--sync',state()['window'])
 if reopen:
  expected=json.loads((root/'saved-face.json').read_text());assert records()==[tuple(row) for row in expected['records']]
  assert positions()==[tuple(p) for p in expected['positions']];snapshot('06-face-reaberta')
  close_window(env['DISPLAY'],state()['window']);assert app.wait(timeout=20)==0
  log.flush();assert 'CRITICAL' not in (root/'reopen-face.log').read_text()
  (root/'resultado-reabertura-face.json').write_text(json.dumps({'passed':True,'coordinates_preserved':True,'normal_exit':True,'global_round':'deferred'},indent=2));raise SystemExit(0)
 assert len(positions())==7
 shape(1,'straight');initial=positions();box=frame();drag(3,-65,50)
 wait(lambda s:positions(s)!=initial,'Arrasto horizontal reto')
 after=positions();assert after[3][1]<initial[3][1] and after[3][2]==.5
 assert frame()==box and [p[0] for p in after]==[p[0] for p in initial]
 stored=records();drag(3,0,55);time.sleep(.3);assert positions()==after and records()==stored
 check('Reto permite proximidade horizontal, ignora arrasto vertical e não move o pai');snapshot('01-reto-na-face')
 x('key','ctrl+z');wait(lambda s:positions(s)==initial,'Desfazer marco')
 x('key','ctrl+shift+z');wait(lambda s:positions(s)==after,'Refazer marco')
 drag(0,32,0);wait(lambda s:positions(s)[0][1]>0,'Extremo móvel')
 before=positions();drag(3,35,20,cancel=True);assert positions()==before
 select_parent();drag(3,1000,0);wait(lambda s:positions(s)!=before,'Limite de vizinho')
 nodes=positions();assert nodes[3][1]<nodes[4][1] and nodes[3][0]==before[3][0]
 x('key','ctrl+z');wait(lambda s:positions(s)==before,'Restaurar limite')
 check('Desfazer/refazer, extremo móvel, Escape e limite entre vizinhos preservam identidades')
 shape(2,'ecg');before=positions();drag(2,28,-45);wait(lambda s:positions(s)!=before,'Arrasto quebrado')
 after=positions();assert after[2][1]>before[2][1] and after[2][2]<before[2][2]
 check('Quebrado move nas duas direções e conserva vértices angulosos');snapshot('02-quebrado-na-face')
 shape(3,'wavy');before=positions();drag(4,-24,35);wait(lambda s:positions(s)!=before,'Arrasto curvo')
 after=positions();assert after[4][1]<before[4][1] and after[4][2]>before[4][2]
 check('Curvo move nas duas direções com linha suave');snapshot('03-curvo-na-face')
 heights=[p[2] for p in after];shape(1,'straight');assert all(p[2]==.5 for p in positions())
 drag(1,20,30);shape(3,'wavy');assert [p[2] for p in positions()]==heights
 check('Alternar para reto e voltar preserva as alturas do desenho curvo')
 nodes=positions();v=frame();px,py=screen(v['x']+60,v['y']+16);drag_at(px,py,55,28)
 wait(lambda s:frame(s)!=v,'Mover pai');assert positions()==nodes
 v=frame();px,py=screen(v['x']+v['width']-2,v['y']+v['height']-2);drag_at(px,py,70,45)
 wait(lambda s:frame(s)['width']>v['width'] and frame(s)['height']>v['height'],'Redimensionar pai');assert positions()==nodes
 check('Mover e redimensionar pelo canvas mantém as coordenadas relativas dos marcos');snapshot('04-pai-redimensionado')
 click('+');before=positions();drag(2,20,20);wait(lambda s:positions(s)!=before,'Arrasto com zoom')
 assert len(positions())==7
 check('Arrasto na face funciona após aproximação, sem entrar no interior');snapshot('05-arrasto-com-zoom')
 (root/'saved-face.json').write_text(json.dumps({'records':records(),'positions':positions()},indent=2))
 close_window(env['DISPLAY'],state()['window']);assert app.wait(timeout=20)==0
 log.flush();output=(root/'face.log').read_text();assert 'CRITICAL' not in output and 'without a transient parent' not in output,output
 (root/'resultado-face.json').write_text(json.dumps({'passed':True,'synthetic':True,'global_round':'deferred','checks':events},ensure_ascii=False,indent=2))
except Exception as error:
 (root/'interrupcao-face.txt').write_text(repr(error)+'\n')
 if app.poll() is None and state().get('window'):snapshot('interrupcao-face')
 raise
finally:
 if app.poll() is None:app.terminate();app.wait(timeout=15)
 wm.terminate();wm.wait(timeout=10);log.close()
