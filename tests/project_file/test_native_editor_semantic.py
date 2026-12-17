"""EDITOR-04 through real X11 input; observes widgets, changes only fixtures."""
import json,os,re,signal,sqlite3,subprocess,sys,time
from pathlib import Path
BASE=Path(__file__).resolve().parents[2];sys.path.insert(0,str(BASE))
from ambiente import native_environment
root=Path(sys.argv[1]).resolve();root.mkdir(parents=True,exist_ok=False)
UI_HEIGHT=1200
env=native_environment(root/'profile',BASE)
env.update(GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_A11Y='none',GTK_USE_PORTAL='0',G_DEBUG='fatal-criticals')
for key,leaf in [('XDG_CONFIG_HOME','config'),('XDG_STATE_HOME','state'),('XDG_DATA_HOME','data'),('XDG_CACHE_HOME','cache')]:env[key]=str(root/leaf)
result=subprocess.run([str(BASE/'build-nativo/inde_editor_semantic_tests')],env=env,check=True,capture_output=True,text=True)
(root/'fixture.log').write_text(result.stdout+result.stderr)
fixture=Path(re.search(r'"(/tmp/inde-semantic-editor-[^"]+)"',result.stdout).group(1))
meta=json.loads((fixture/'fixture.json').read_text())
packet=root/'Projeto.inde'
subprocess.run([str(BASE/'build-nativo/inde_project_file'),'converter-blocos',str(fixture/'fixture.inde'),str(packet)],env=env,check=True,capture_output=True)
observer=root/'widgets.json';app=wm=log=None;checks=[]
def state():
 try:return json.loads(observer.read_text())
 except (FileNotFoundError,json.JSONDecodeError):return {}
def wait(test,why,timeout=40):
 end=time.monotonic()+timeout
 while time.monotonic()<end:
  if app.poll() is not None:raise RuntimeError('Aplicativo encerrou: '+why)
  s=state()
  if test(s):return s
  time.sleep(.08)
 raise RuntimeError(why+'; '+str(state().get('labels',[]))[-1600:])
def x(*args):
 if os.environ.get('INDE_TEST_NO_WM') and args and args[0]=='windowactivate':args=('windowfocus',*args[1:])
 subprocess.run(['xdotool',*map(str,args)],env=env,check=True,capture_output=True,timeout=10)
def controls(s,name=None,label=None):
 return [c for c in s.get('controls',[]) if c.get('mapped') and c.get('hittable') and c.get('sensitive') and ((name and c['name']==name) or (label and c['label']==label))]
def click(name=None,label=None,button=1):
 last=None;tick=None;stable=0
 def ready(s):
  nonlocal last,tick,stable
  cs=controls(s,name,label)
  if not cs:
   hidden=next((c for c in s.get('controls',[]) if c.get('mapped') and c.get('sensitive') and ((name and c['name']==name) or (label and c['label']==label))),None)
   if hidden:
    if hidden.get('window'):x('mousemove','--window',hidden['window'],120,250,'click',5)
    else:
     left=min((c['x'] for c in s.get('controls',[]) if c.get('mapped') and c['name'].startswith('semantic-')),default=444)-5
     x('mousemove','--window',s['window'],max(1,left),min(650,UI_HEIGHT//2+50),'click',4 if hidden['y']<350 else 5)
   return False
  if tick==s.get('observer_tick'):return False
  tick=s.get('observer_tick');c=cs[0];coords=tuple(c[k] for k in ['x','y','width','height']);stable=stable+1 if coords==last else 0;last=coords;return stable>=2
 s=wait(ready,'Controle '+str(name or label));c=controls(s,name,label)[0]
 if not c.get('window'):x('windowactivate','--sync',s['window'])
 with (root/'acoes.jsonl').open('a') as f:f.write(json.dumps({'control':c,'tick':s['observer_tick']},ensure_ascii=False)+'\n')
 x('mousemove','--window',c.get('window',s['window']),c['x']+c['width']//2,c['y']+c['height']//2);time.sleep(.15);x('mousedown',button);time.sleep(.12);x('mouseup',button)
def reveal(name):
 for _ in range(70):
  if controls(state(),name=name):return
  s=state();target=next((c for c in s.get('controls',[]) if c['name']==name and c.get('mapped')),None)
  direction=4 if target and target['y']<350 else 5
  left=min((c['x'] for c in s.get('controls',[]) if c.get('mapped') and c['name'].startswith('semantic-')),default=444)-5
  x('mousemove','--window',s['window'],max(1,left),min(650,UI_HEIGHT//2+50),'click',direction);time.sleep(.1)
 raise RuntimeError('Não revelou '+name)
def choose(name,index):
 reveal(name)
 combo=next(c for c in state()['controls'] if c['name']==name)
 option=combo['options'][index]
 click(name=name)
 wait(lambda s:any(c.get('mapped') and c.get('label')==option['label'] for c in s.get('controls',[])),'Opção '+option['label'])
 click(label=option['label'])
 wait(lambda s:any(c['name']==name and not c.get('popup',False) and c.get('value')==option['id'] for c in s.get('controls',[])),'Escolha '+option['label'])
 time.sleep(.2)
def fill(name,text):
 reveal(name);click(name=name);x('key','ctrl+a');x('type','--clearmodifiers','--delay',15,text)
def screenshot(name):
 time.sleep(.8)
 subprocess.run(['import','-window',str(state()['window']) if os.environ.get('INDE_TEST_EXISTING_WM') else 'root',str(root/name)],env=env,check=True)
def check(name):checks.append(name);print('INDE-SEMANTIC-CHECK '+name,flush=True)
def paragraph(prefix):return next(p for p in state()['objects']['paragraphs'] if p['text'].startswith(prefix))
def select(p,chars=None):
 reveal('writing-paragraph-'+p['paragraph']);click(name='writing-paragraph-'+p['paragraph']);x('key','Home')
 if chars:x('keydown','Shift_L');x('key','--repeat',chars,'--delay',20,'Right');x('keyup','Shift_L')
 else:x('key','shift+End')
 wait(lambda s:s.get('cursor')!=s.get('bound'),'Seleção')
def menu(p):
 c=controls(state(),name='writing-paragraph-'+p['paragraph'])[0]
 x('mousemove','--window',c.get('window',state()['window']),c['x']+12,c['y']+c['height']//2);time.sleep(.15);x('mousedown',3);time.sleep(.12);x('mouseup',3)
def hover(p,dx=35):
 name='writing-paragraph-'+p['paragraph'];reveal(name)
 x('mousemove','--window',state()['window'],20,25);time.sleep(.5)
 c=controls(state(),name=name)[0]
 x('mousemove','--window',c.get('window',state()['window']),c['x']+dx,c['y']+c['height']//2)
 return wait(lambda s:any(c.get('hover') for c in controls(s,name=name)),'Ajuda real sob o ponteiro')
def hint(p):return controls(state(),name='writing-paragraph-'+p['paragraph'])[0].get('hover','')
try:
 if not os.environ.get('INDE_TEST_NO_WM') and not os.environ.get('INDE_TEST_EXISTING_WM'):
  with (root/'wm.log').open('w') as f:wm=subprocess.Popen(['xfwm4','--compositor=off'],env=env,stdout=f,stderr=f)
 time.sleep(.6);log=(root/'app.log').open('w')
 app=subprocess.Popen([str(BASE/'build-nativo/inde-especial'),'--arquivo-usabilidade',str(packet),str(observer)],env=env,stdout=log,stderr=log,start_new_session=True)
 s=wait(lambda s:'window' in s and not s.get('file_task',{}).get('active'),'Abrir arquivo')
 screen=subprocess.run(['xdotool','getdisplaygeometry'],env=env,capture_output=True,text=True,check=True).stdout.split()
 UI_HEIGHT=min(1200,int(screen[1])-70)
 x('windowactivate','--sync',s['window']);x('windowsize',s['window'],min(1550,int(screen[0])-40),UI_HEIGHT)
 click(label='Conversa — marcações');click(name='specialty-text')
 wait(lambda s:s.get('content','').startswith('— Quem bateu?') and 'objects' in s,'Texto e folha comum')
 original=state()['content'];first=paragraph('— Quem');second=paragraph('— Fui');third=paragraph('Mara')
 select(third,4);selection=(state()['cursor'],state()['bound']);menu(third)
 wait(lambda s:controls(s,label='Novo elemento'),'Novo elemento no menu comum')
 check('Novo elemento disponível na seleção da especialidade Texto')
 click(label='Novo elemento');fill('semantic-new-element-name','Mara')
 click(name='semantic-new-element-type')
 wait(lambda s:any(c['name']=='semantic-new-element-type' and c.get('popup') for c in s['controls']),'Escolhas abertas')
 x('key','Escape');wait(lambda s:any(c['name']=='semantic-new-element-type' and not c.get('popup') for c in s['controls']),'Escape recolhe as escolhas')
 assert controls(state(),name='semantic-new-element-name')
 check('Escape recolhe as opções sem fechar o formulário')
 choose('semantic-new-element-type',meta['character_index'])
 click(label='Criar elemento da história e vincular')
 wait(lambda s:not controls(s,name='semantic-new-element-name'),'Criar e vincular')
 check('Criação de personagem a partir da seleção sem reescrever a prosa')
 hover(third,12);wait(lambda s:'Elemento mencionado: Mara' in hint(third),'Ajuda sobre a menção')
 c=controls(state(),name='writing-paragraph-'+third['paragraph'])[0]
 x('mousemove','--window',state()['window'],c['x']+115,c['y']+c['height']//2)
 wait(lambda s:'Elemento mencionado:' not in hint(third) and 'Contexto narrativo' in hint(third),'Ajuda acompanha outro ponto do mesmo parágrafo')
 check('Ajuda acompanha o ponteiro dentro do mesmo parágrafo')
 select(first);x('key','ctrl+m');wait(lambda s:controls(s,name='semantic-type'),'Escolher marcação')
 choose('semantic-type',meta['mark_types'].index('inde.semantic.description@2')+1);click(label='Continuar')
 wait(lambda s:'Som' in s.get('labels',[]) or any(c.get('label')=='Som' for c in s.get('controls',[])),'Novos aspectos')
 click(label='Voltar');wait(lambda s:controls(s,name='semantic-type'),'Voltar ao tipo')
 assert state()['content']==original
 check('Voltar muda o tipo sem fechar o fluxo nem modificar o texto')
 choose('semantic-type',meta['mark_types'].index('inde.semantic.dialogue@2')+1);click(label='Continuar')
 click(label='Lia');choose('semantic-name-speaker',1);click(name='semantic-use-speaker')
 click(label='Salvar anotação');wait(lambda s:not controls(s,name='semantic-use-speaker'),'Salvar fala com pseudônimo')
 hover(first);wait(lambda s:'A Guardiã' in hint(first) and 'ficha: Lia' in hint(first),'Nome e identidade no tooltip')
 assert 'Noite anterior' in hint(first) and 'Varanda' in hint(first)
 screenshot('tooltip-nome-contexto.png');check('Ajuda do trecho mostra pseudônimo, identidade e contexto herdado')
 select(second);menu(second);click(label='Marcações neste trecho…');click(label='Diálogo · Raul');click(label='Editar campos')
 fill('semantic-new-alias-speaker','O Visitante');click(name='semantic-add-alias-speaker')
 wait(lambda s:any('Pseudônimo adicionado' in str(t) for t in s.get('labels',[])),'Pseudônimo criado na ficha')
 reveal('semantic-response-to');choose('semantic-response-to',1)
 wait(lambda s:any(c.get('name')=='semantic-response-to' and c.get('value')==meta['first'] for c in s.get('controls',[])),'Alvo explícito da resposta')
 screenshot('formulario-resposta.png');click(label='Salvar anotação')
 wait(lambda s:not controls(s,name='semantic-use-speaker'),'Salvar conexão')
 hover(second);wait(lambda s:'O Visitante' in hint(second) and 'Respondendo a:' in hint(second),'Conexão e pseudônimo no tooltip')
 screenshot('tooltip-resposta.png');check('Pseudônimo inline e conexão B responde A conservam a identidade de Raul')
 x('mousemove','--window',state()['window'],20,25);x('key','ctrl+z');time.sleep(.8)
 hover(second);time.sleep(1)
 assert 'Respondendo a:' not in hint(second)
 check('Desfazer remove a edição da marcação e sua conexão em uma operação')
 x('mousemove','--window',state()['window'],20,25);x('key','ctrl+y');time.sleep(.8)
 hover(second);wait(lambda s:'Respondendo a:' in hint(second),'Refazer conexão')
 check('Refazer restaura pseudônimo e conexão sem duplicar a fala')
 hover(first);wait(lambda s:'Recebe resposta de:' in hint(first),'Conexão na direção inversa')
 check('Ajuda da fala original mostra a resposta recebida')
 for dark in [True,False]:
  click(name='editor-command-search');wait(lambda s:'Enter executa' in ' '.join(s.get('labels',[])),'Comandos')
  x('type','--clearmodifiers','--delay',10,'Tema escuro' if dark else 'Tema claro');x('key','Return')
  wait(lambda s:s.get('theme_dark')==dark,'Tema aplicado');hover(second)
  wait(lambda s:'O Visitante' in hint(second) and 'Respondendo a:' in hint(second),'Ajuda após mudar tema')
  screenshot('tooltip-escuro.png' if dark else 'tooltip-claro.png')
 check('Ajuda e identidades continuam acessíveis nos temas claro e escuro')
 assert state()['content']==original
 check('Todos os vínculos e subtipos preservam o texto exato')
 x('mousemove','--window',state()['window'],20,25);x('key','ctrl+s')
 wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar arquivo');x('key','ctrl+q');assert app.wait(timeout=60)==0;log.close()
 subprocess.run([str(BASE/'build-nativo/inde_project_file'),'reabrir',str(packet),str(root/'confirmed')],env=env,check=True,capture_output=True)
 db=sqlite3.connect(f'file:{root}/confirmed/data/project.sqlite3?mode=ro',uri=True)
 assert db.execute('PRAGMA integrity_check').fetchone()[0]=='ok' and not db.execute('PRAGMA foreign_key_check').fetchall()
 assert db.execute('SELECT content FROM documents WHERE id=?',(meta['document'],)).fetchone()[0]==original
 assert db.execute("SELECT count(*) FROM entities WHERE name='Mara'").fetchone()[0]==1
 assert db.execute("SELECT entity_id FROM entity_aliases WHERE name='O Visitante'").fetchone()[0]==meta['raul']
 assert db.execute('SELECT count(*) FROM semantic_annotation_relations WHERE source_id=? AND target_id=? AND type_key=?',(meta['second'],meta['first'],'inde.semantic.response-to')).fetchone()[0]==1
 db.close();check('Arquivo único reabre íntegro com personagem, pseudônimo e direção da conexão')
 data=(root/'app.log').read_text();assert not any(x in data for x in ['Gtk-CRITICAL','Gdk-CRITICAL','GLib-GObject-CRITICAL'])
 check('Encerramento normal sem críticos GTK')
 (root/'resultado.json').write_text(json.dumps({'passed':checks},ensure_ascii=False,indent=2)+'\n')
except Exception:
 screenshot('falha.png')
 raise
finally:
 if app and app.poll() is None:os.killpg(app.pid,signal.SIGTERM);app.wait(timeout=10)
 if log and not log.closed:log.close()
 if wm and wm.poll() is None:wm.terminate();wm.wait(timeout=10)
