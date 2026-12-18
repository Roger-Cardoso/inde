"""Native F2 navigation and continuity through real input, isolated fixtures."""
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
def close():
 key('ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar');time.sleep(1);key('ctrl+q');check(app.wait(timeout=60)==0,'Encerramento limpo');log.close()
try:
 launch();menu('3','1');wait(lambda s:controls(s,label=title),'Biblioteca');click(label=title);wait(lambda s:bool(s.get('objects')),'Folha')
 p=state()['objects']['paragraphs'][0];name='writing-paragraph-'+p['paragraph'];click(name=name);key('Home','Right','Right','shift+Right','shift+Right');before=state();content=before['content'];position=(before['cursor'],before['bound'])
 check(position[0]!=position[1],'Seleção de origem preparada')
 c=controls(state(),name=name)[0];x('mousemove','--window',state()['window'],c['x']+c['width']//2,c['y']+c['height']//2,'click',2)
 wait(lambda s:controls(s,name='native-navigation-heading'),'Menu pelo clique da roda');check(state()['content']==content,'Clique da roda não cola nem altera o texto')
 x('click',2);wait(lambda s:not controls(s,name='native-navigation-heading'),'Fechar pelo clique da roda');time.sleep(.4)
 check((state()['cursor'],state()['bound'])==position,'Clique da roda abre e fecha sem deslocar seleção')
 menu();shot('01-menu-raiz')
 check(len([c for c in state()['controls'] if c.get('mapped') and c['name'].startswith('native-navigation-choice-')])==8,'Oito áreas estáveis no menu')
 key('Escape');check((state()['cursor'],state()['bound'])==position,'Esc conserva seleção e foco');check(all(controls(state(),name='specialty-'+tab) for tab in ['text','semantic','structure','composition']),'Quatro abas do editor visíveis diretamente');check(bool(controls(state(),name='editor-viewbar')),'Instrumentos locais do editor visíveis');check(not any(c.get('mapped') for c in state()['controls'] if c['name']=='workspace-area-selector'),'Seletor global permanece recolhido')
 menu();x('key','--delay','15','2','2');wait(lambda s:controls(s,name='native-planning-search'),'Personagens em sequência rápida');check(bool(controls(state(),name='native-planning-pages')),'Navegação interna de Planejamento visível');x('type','--clearmodifiers','Lia');key('Return');wait(lambda s:'Lia' in ' '.join(s.get('labels',[])),'Ficha de Lia');shot('02-personagem')
 menu('0');wait(lambda s:controls(s,name=name),'Retomar escrita');time.sleep(1)
 check(state()['content']==content,'Consulta não altera o texto');check((state()['cursor'],state()['bound'])==position,'Retomar restaura seleção exata');shot('03-retorno')
 if extended:
  link=state()['objects']['paragraphs'][1];name='writing-paragraph-'+link['paragraph'];click(name=name);key('ctrl+Home','Right');wait(lambda s:s.get('cursor')==s.get('content','').index('Lia')+1,'Cursor dentro do vínculo');linked=(state()['cursor'],state()['bound']);key('alt+Return');wait(lambda s:'Lia Monteiro' in s.get('labels',[]),'Vínculo abre ficha');menu('0');wait(lambda s:controls(s,name=name),'Retorno pelo vínculo');time.sleep(.5);check((state()['cursor'],state()['bound'])==linked,'Vínculo explícito abre ficha e retorna ao mesmo ponto');position=linked
 expected_tools={'1':'editor-find','2':'editor-semantic-mark','3':'native-reading-position','4':'native-new-formula'}
 for k in ['1','2','3','4']:
  click(name='specialty-'+{'1':'text','2':'semantic','3':'structure','4':'composition'}[k]);wait(lambda s:controls(s,name=expected_tools[k]),'Instrumentos '+k);check(True,'Instrumentos acessíveis pela aba local '+k)
 if extended:
  click(name='native-formula-edit');wait(lambda s:controls(s,name='native-formula-entity'),'Cartão de entidade');visible('native-field-entity-alias');check(bool(controls(state(),name='native-field-entity-alias')),'Cartão permite escolher nome principal ou apelido');shot('04a-cartao-entidade');click(name='native-cancel');wait(lambda s:not s.get('draft'),'Cancelar cartão')
  click(name='native-new-formula');click(name='native-kind-condition');wait(lambda s:controls(s,name='native-rule-match-0'),'Grupos visuais');check(True,'Todas/Alguma disponíveis no cartão visual');click(name='native-rule-add-test-0');wait(lambda s:controls(s,name='native-rule-test-value-0-1'),'Segundo teste');check(True,'Adicionar teste cria condição dentro do mesmo grupo');shot('04b-grupo-de-condicoes');click(name='native-cancel');wait(lambda s:not s.get('draft'),'Cancelar grupo')
  key('ctrl+f');click(name='editor-find-objects');wait(lambda s:controls(s,name='native-field-object-query'),'Busca nos objetos');click(name='native-field-object-query');key('ctrl+a');x('type','--clearmodifiers','Lia');key('Return');wait(lambda s:controls(s,name='native-object-search-hit'),'Resultado de fórmula na busca');check(True,'Busca composta encontra o nome resolvido na fórmula');shot('04c-busca-composta');click(name='native-cancel');key('Escape');time.sleep(.5);position=(state()['cursor'],state()['bound'])
 menu('i','8');menu('6','1');wait(lambda s:'Publicação web' in s.get('labels',[]),'Publicação');wait(lambda s:controls(s,name='native-publication-pages') and controls(s,name='native-publication-pages')[0]['width']>300,'Publicação alocada');check(all(tab in state().get('labels',[]) for tab in ['Site','Edição e fontes','Catálogo do Site','Comentários','Serviços','GitHub']),'Abas internas de Publicação visíveis');shot('04-publicacao');menu('0');wait(lambda s:controls(s,name=name),'Retorno da Publicação');check(True,'Publicação participa do navegador F2')
 if extended:
  menu('2','5');wait(lambda s:controls(s,name='native-cartography-canvas') and 'zoom' in s.get('cartography',{}) and not s['cartography'].get('busy'),'Mapa pronto',60);time.sleep(1)
  map_before=state()['cartography'];check(bool(controls(state(),name='native-cartography-pages')),'Páginas internas de Mapas visíveis');shot('05-mapa');menu('2','2');wait(lambda s:controls(s,name='native-planning-search') or controls(s,label='← Voltar aos resultados'),'Consulta desde o mapa');menu('0');wait(lambda s:controls(s,name='native-cartography-canvas') and 'zoom' in s.get('cartography',{}) and not s['cartography'].get('busy'),'Retomar mapa',60);time.sleep(1)
  map_after=state()['cartography'];check(all(map_before[k]==map_after[k] for k in ['world','longitude','latitude','zoom','placement']),'Mapa retoma enquadramento e seleção');menu('3','2');wait(lambda s:controls(s,name=name),'Escrita após mapa')
 if extended:
  menu('8','2','2');wait(lambda s:controls(s,name=name),'Tema escuro');shot('06-tema-escuro');check(state()['content']==content,'Tema escuro conserva a folha');menu('8','2','1');wait(lambda s:controls(s,name=name),'Tema claro');check(state()['content']==content,'Tema claro conserva a folha')
 check((state()['cursor'],state()['bound'])==position,'Seleção intacta antes de salvar');close();launch();wait(lambda s:controls(s,name=name),'Retomada ao reabrir');time.sleep(1);check((state()['cursor'],state()['bound'])==position,'Seleção persiste após encerrar e reabrir');close()
 if extended:
  packet=source/'OUTRO-PROJETO.inde';launch();menu('3','1');wait(lambda s:controls(s,label=title),'Biblioteca B');click(label=title);wait(lambda s:s.get('content','').startswith('Outro projeto'),'Documento B');check(state()['document']!=before['document'],'Projetos com obras do mesmo nome têm documentos distintos');check((state()['cursor'],state()['bound'])!=position,'Projeto B não recebe seleção de A');close()
  packet=source/'DEMONSTRACAO.inde';launch();wait(lambda s:controls(s,name=name),'Retomar projeto A');time.sleep(1);check((state()['cursor'],state()['bound'])==position,'Projeto A conserva seu contexto após visitar B');close()
 (root/'result.json').write_text(json.dumps({'passed':checks},ensure_ascii=False,indent=2))
except Exception:
 (root/'failure.json').write_text(json.dumps(state(),ensure_ascii=False,indent=2));raise
finally:
 if app and app.poll() is None:os.killpg(app.pid,signal.SIGTERM);app.wait(timeout=15)
 if log and not log.closed:log.close()
