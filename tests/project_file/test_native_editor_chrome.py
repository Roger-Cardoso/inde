"""Real native integration: shared sheet, ribbons, themes, forms and persistence.
Run on a dedicated Xvfb or explicitly authorized display; no business state injection.
"""
import json,os,shutil,signal,sqlite3,struct,subprocess,sys,time,zlib
from gi.repository import GLib
from pathlib import Path
BASE=Path(__file__).resolve().parents[2];sys.path.insert(0,str(BASE))
from ambiente import native_environment
root=Path(sys.argv[1]).resolve();root.mkdir(parents=True,exist_ok=False)
env=native_environment(root/'profile',BASE)
env.update(GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_A11Y='none',GTK_USE_PORTAL='0',G_DEBUG='fatal-criticals')
for key,leaf in [('XDG_CONFIG_HOME','config'),('XDG_DATA_HOME','data'),('XDG_STATE_HOME','state'),('XDG_CACHE_HOME','cache')]:env[key]=str(root/leaf)
subprocess.run([str(BASE/'build-nativo/inde_narrative_sections_tests'),str(root/'fixture')],env=env,check=True)
packet=root/'fixture/Projeto.inde';observer=root/'widgets.json';app=log=None;checks=[];states={}
def state():
 try:return json.loads(observer.read_text())
 except (FileNotFoundError,json.JSONDecodeError):return {}
def wait(predicate,why,timeout=35):
 end=time.monotonic()+timeout
 while time.monotonic()<end:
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
 checks.append(label);print('EDITOR-CHROME-CHECK '+label,flush=True)
def shot(name):
 time.sleep(.4);subprocess.run(['import','-window',str(state()['window']),str(root/(name+'.png'))],env=env,check=True,timeout=10)
 states[name]=state();(root/(name+'.json')).write_text(json.dumps(states[name],ensure_ascii=False,indent=2)+'\n')
def theme(dark):
 click(name='editor-command-search');wait(lambda s:'Enter executa' in ' '.join(s.get('labels',[])),'Busca aberta');x('type','--clearmodifiers','--delay',10,'Tema escuro' if dark else 'Tema claro');x('key','Return');wait(lambda s:s.get('theme_dark')==dark,'Tema aplicado');time.sleep(.4)
def sheet(s):return next(c for c in s['controls'] if c['name']=='native-sheet-scroll' and c.get('mapped'))
try:
 log=(root/'app.log').open('w');app=subprocess.Popen([str(BASE/'build-nativo/inde-especial'),'--arquivo-usabilidade',str(packet),str(observer)],env=env,stdout=log,stderr=log,start_new_session=True)
 s=wait(lambda s:'window' in s and not s.get('file_task',{}).get('active') and any(c.get('label')=='Teclado — seções' for c in s.get('controls',[])),'Biblioteca')
 x('windowactivate','--sync',s['window']);x('windowsize',s['window'],1500,1000);click(label='Teclado — seções');wait(lambda s:bool(s.get('objects')),'Folha')
 tabs=[c['name'] for c in state()['controls'] if c.get('mapped') and c['name'].startswith('specialty-')]
 check(tabs==['specialty-text','specialty-semantic','specialty-structure','specialty-composition'],'Barra contém somente as quatro abas consolidadas')
 check(not controls(state(),name='editor-document-menu'),'Botão antigo de organização foi retirado')
 original=state()['content'];paragraph_ids=[p['paragraph'] for p in state()['objects']['paragraphs']]
 expected={'text':['editor-find'],'semantic':['editor-semantic-mark','editor-linguistic-repeated','editor-linked-anchors'],'structure':['native-reading-position'],'composition':['native-layout','native-new-table','native-new-formula','native-new-equation','native-variables']}
 for dark in [False,True]:
  theme(dark)
  for specialty in ['text','semantic','structure','composition']:
   click(name='specialty-'+specialty);s=wait(lambda s:bool(controls(s,name='specialty-'+specialty)) and controls(s,name='specialty-'+specialty)[0].get('active'),'Especialidade '+specialty)
   check(s['content']==original and [p['paragraph'] for p in s['objects']['paragraphs']]==paragraph_ids,('Escuro' if dark else 'Claro')+': mesma folha e IDs em '+specialty)
   if specialty in expected:check(all(controls(s,name=name) for name in expected[specialty]),specialty+': instrumentos reunidos na faixa '+str(dark))
   shot(('escuro-' if dark else 'claro-')+specialty)
   if specialty=='text':
    snapshot=states[('escuro-' if dark else 'claro-')+specialty]
    for header in [c for c in snapshot['controls'] if c['name'].startswith('narrative-header-') and c.get('mapped')]:
     px=header['x']+header['width']*4//5;py=header['y']+header['height']//3
     color=subprocess.check_output(['convert',str(root/(('escuro-' if dark else 'claro-')+specialty+'.png')),'-crop',f'1x1+{px}+{py}','-format','%[fx:r] %[fx:g] %[fx:b]','info:'],text=True)
     rgb=list(map(float,color.split()));ink=next(c['ink'] for c in snapshot['controls'] if c['name']=='narrative-title-'+header['name'].removeprefix('narrative-header-'))
     linear=lambda v:v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4
     luminance=lambda v:sum(w*linear(n) for w,n in zip([.2126,.7152,.0722],v))
     bg=luminance(rgb);fg=luminance(ink[:3]);ratio=(max(bg,fg)+.05)/(min(bg,fg)+.05)
     check(ratio>=4.5,'Título narrativo contrasta com fundo efetivamente desenhado '+str(dark)+' '+header['name'])
  click(name='specialty-text');time.sleep(.3);before=sheet(state());click(name='editor-ribbon-toggle');time.sleep(.4);after=sheet(state());check(after['y']<before['y']-45,'Recolher faixa devolve altura '+str(dark));click(name='editor-ribbon-toggle')
  before=sheet(state());click(name='editor-navigation-toggle');time.sleep(.4);after=sheet(state());check(after['width']>before['width']+130,'Recolher navegação devolve largura '+str(dark));click(name='editor-navigation-toggle')
  click(label='Foco');wait(lambda s:sheet(s)['y']<150,'Foco aplicado');check(True,'Modo foco sem faixas vazias '+str(dark));shot(('escuro' if dark else 'claro')+'-foco');click(label='Foco');wait(lambda s:bool(controls(s,name='specialty-text')),'Sair do foco')
 click(name='specialty-text');before=sheet(state());click(name='editor-find');wait(lambda s:controls(s,name='editor-find-panel'),'Localizar aberto');check(sheet(state())['y']>before['y'],'Localizar abre seu painel somente quando solicitado');x('key','Escape');wait(lambda s:not controls(s,name='editor-find-panel'),'Localizar recolhido');check(sheet(state())['y']==before['y'],'Fechar Localizar devolve todo o espaço sem faixa vazia')
 # Cross-specialty insertions stay on the real sheet, with cancellable side forms.
 click(name='specialty-text');click(name='editor-insert');click(name='editor-insert-table');wait(lambda s:s.get('draft'),'Tabela lateral')
 check(sheet(state())['mapped'] and controls(state(),name='native-apply'),'Formulário lateral mantém folha e Aplicar acessíveis');shot('tabela-lateral')
 fill('native-field-title','Tabela de teste');click(name='native-apply');s=wait(lambda s:not s.get('draft') and len(s['objects'].get('tables',[]))==1,'Tabela aplicada');table=s['objects']['tables'][0]
 check(s['content']==original,'Inserção de tabela preserva prosa')
 click(name='writing-undo');wait(lambda s:not s['objects'].get('tables'),'Desfazer objeto pelo histórico comum')
 click(name='writing-redo');wait(lambda s:len(s['objects'].get('tables',[]))==1,'Refazer objeto pelo histórico comum');check(True,'Histórico comum desfaz e refaz tabela selecionada')
 click(name='editor-insert');click(name='editor-insert-equation');wait(lambda s:s.get('draft'),'Equação lateral');shot('equacao-lateral');click(name='native-cancel');wait(lambda s:not s.get('draft'),'Cancelar equação')
 check(not state()['objects'].get('equations'),'Cancelar não insere equação')
 click(name='editor-insert');click(name='editor-insert-equation');wait(lambda s:s.get('draft'),'Equação');click(name='native-apply');wait(lambda s:not s.get('draft') and len(s['objects'].get('equations',[]))==1,'Equação aplicada');check(True,'Inserir equação transversal funciona')
 for dark in [False,True]:
  theme(dark);click(name='specialty-composition');shot(('escuro' if dark else 'claro')+'-objetos');s=state()
  check(s['objects']['tables'][0]['appearance']==table['appearance'],'Tema preserva aparência autoral da tabela '+str(dark))
  cells=[c for c in s['controls'] if c['name'].startswith('native-cell-') and c.get('mapped')]
  check(bool(cells),'Células nativas observáveis '+str(dark))
 # Advanced operations remain reachable when the window is small.
 x('windowsize',state()['window'],1190,750);click(name='editor-file-menu')
 s=wait(lambda s:bool(controls(s,name='native-working')),'Recuperação no menu Arquivo em janela menor')
 check(bool(controls(s,name='native-reopen')) and not controls(s,name='native-save') and not controls(s,name='native-undo') and not controls(s,name='native-redo'),'Arquivo conserva recuperação e retira salvamento e histórico duplicados')
 popup=controls(s,name='native-working')[0].get('window',s['window'])
 subprocess.run(['import','-window',str(popup),str(root/'menu-avancado.png')],env=env,check=True,timeout=10)

 mapped=lambda name:any(c['name']==name and c.get('mapped') for c in state()['controls'])
 check(all(mapped(name) for name in ['editor-document-placement','editor-open-placement','editor-document-organization','editor-document-export','editor-document-recovery','editor-document-delete']),'Arquivo conserva somente os instrumentos próprios do documento')
 check(not any(c.get('mapped') and c.get('label') in ['Parágrafos do documento…','Mover bloco acima na leitura','Mover bloco abaixo na leitura','Folhas e alternativas…','Criar alternativa do trecho','Visibilidade e lentes…'] for c in state()['controls']),'Arquivo não repete instrumentos de Estrutura')
 x('key','Escape','Escape');x('windowsize',state()['window'],1500,1000)
 for name,title,response in [('editor-document-organization','Detalhes do Documento','Cancelar'),('editor-document-recovery','Recuperação de escrita','Fechar')]:
  click(name='editor-file-menu');click(name=name);wait(lambda s:title in s.get('labels',[]),'Abrir '+title);click(label=response);wait(lambda s:title not in s.get('labels',[]),'Fechar '+title);x('key','Escape');check(state()['content']==original,'Arquivo abre '+title+' sem alterar a prosa')
 click(name='editor-file-menu');click(name='native-reopen');wait(lambda s:s.get('draft'),'Prévia de reabertura pelo Arquivo');click(name='native-cancel');wait(lambda s:not s.get('draft'),'Cancelar reabertura');check(state()['content']==original,'Reabertura da composição pode ser cancelada pelo Arquivo sem perder texto')
 # Real text edit, undo/redo and native close/reopen.
 click(name='specialty-text');p=state()['objects']['paragraphs'][0];click(name='writing-paragraph-'+p['paragraph']);x('key','Home');x('type','--clearmodifiers','--delay',12,'Teste. ');wait(lambda s:s['content']=='Teste. '+original,'Escrita')
 click(name='writing-undo');wait(lambda s:s['content']==original,'Desfazer texto');click(name='writing-redo');wait(lambda s:s['content']=='Teste. '+original,'Refazer texto');check(True,'Histórico comum preserva escrita e objetos')
 x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar');time.sleep(1);x('key','ctrl+q');check(app.wait(timeout=60)==0,'Encerrar normalmente')
 # Restore actual legacy view preferences without injecting application state.
 config_path=root/'config/inde/interface.ini'
 for legacy,canonical in [('narrative','text'),('tables','composition'),('formulas','composition'),('math','composition'),('linguistic','semantic'),('bindings','semantic')]:
  settings=GLib.KeyFile();settings.load_from_file(str(config_path),GLib.KeyFileFlags.NONE)
  owner=next(group for group in settings.get_groups()[0] if 'context-v1' in settings.get_keys(group)[0])
  raw=settings.get_string(owner,'context-v1');context,end=json.JSONDecoder().raw_decode(raw)
  assert raw[end:].strip() in ('',r'\n'), 'Terminador inesperado do contexto de teste'
  context['workspace']='writing';context['writing']['editor_specialization']=legacy
  settings.set_string(owner,'context-v1',json.dumps(context,ensure_ascii=False)+raw[end:]);config_path.write_text(settings.to_data()[0])
  observer.unlink(missing_ok=True);log.close();log=(root/('compat-'+legacy+'.log')).open('w');app=subprocess.Popen([str(BASE/'build-nativo/inde-especial'),'--arquivo-usabilidade',str(packet),str(observer)],env=env,stdout=log,stderr=log,start_new_session=True)
  s=wait(lambda s:bool(s.get('objects')) and controls(s,name='specialty-'+canonical) and controls(s,name='specialty-'+canonical)[0].get('active'),'Restaurar vista '+legacy)
  check(s['content']=='Teste. '+original,'Preferência antiga '+legacy+' restaura '+canonical+' com a mesma prosa')
  x('windowactivate','--sync',s['window']);x('key','ctrl+q');check(app.wait(timeout=60)==0,'Encerramento da preferência '+legacy)
 subprocess.run([str(BASE/'build-nativo/inde_project_file'),'reabrir',str(packet),str(root/'confirmed')],env=env,check=True,capture_output=True)
 with sqlite3.connect(f'file:{root}/confirmed/data/project.sqlite3?mode=ro',uri=True) as db:
  check(db.execute('PRAGMA integrity_check').fetchone()[0]=='ok' and not db.execute('PRAGMA foreign_key_check').fetchall(),'Arquivo .inde reabre íntegro')
  check(db.execute("SELECT content FROM documents WHERE title='Teclado — seções'").fetchone()[0]=='Teste. '+original,'Texto confirmado no arquivo único')
 check(not any(t in (root/'app.log').read_text() for t in ['CRITICAL','Theme parser error','Segmentation fault']),'Sem críticos GTK ou erros de tema')
 (root/'resultado.json').write_text(json.dumps({'passed':checks,'states':states},ensure_ascii=False,indent=2)+'\n')
except BaseException:
 if state():
  (root/'falha.json').write_text(json.dumps(state(),ensure_ascii=False,indent=2))
  subprocess.run(['import','-window','root',str(root/'falha.png')],env=env,timeout=10)
 raise
finally:
 if app and app.poll() is None:os.killpg(app.pid,signal.SIGTERM);app.wait(timeout=10)
 if log:log.close()
