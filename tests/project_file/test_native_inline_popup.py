"""Inline commands on the actual paragraph sheet, with real keyboard/mouse input.
Run on a dedicated Xvfb or explicitly authorized display; no business state injection.
"""
import json,os,signal,sqlite3,subprocess,sys,time,shutil
from pathlib import Path
BASE=Path(__file__).resolve().parents[2];sys.path.insert(0,str(BASE))
from ambiente import native_environment
root=Path(sys.argv[1]).resolve();root.mkdir(parents=True,exist_ok=False)
env=native_environment(root/'profile',BASE)
env.update(INDE_PROBE_FAST='1',GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_A11Y='none',GTK_USE_PORTAL='0',G_DEBUG='fatal-criticals')
for key,leaf in [('XDG_CONFIG_HOME','config'),('XDG_DATA_HOME','data'),('XDG_STATE_HOME','state'),('XDG_CACHE_HOME','cache')]:env[key]=str(root/leaf)
# Dedicated Xvfb: start from a known physical keymap before GTK caches it.
subprocess.run(['setxkbmap','-layout','us'],env=env,check=True,capture_output=True)
subprocess.run([str(BASE/'build-nativo/inde_inline_popup_tests'),str(root/'fixture')],env=env,check=True)
meta=json.loads((root/'fixture/fixture.json').read_text())
for key in ['A','B']:
 subprocess.run([str(BASE/'build-nativo/inde_project_file'),'converter-blocos',str(root/f'fixture/{key}.inde'),str(root/f'{key}.inde')],env=env,check=True,capture_output=True)
packet=root/'A.inde';observer=root/'widgets.json';app=log=None;checks=[];states={}
def state():
 try:return json.loads(observer.read_text())
 except (FileNotFoundError,json.JSONDecodeError):return {}
def wait(predicate,why,timeout=35):
 end=time.monotonic()+timeout
 while time.monotonic()<end:
  if any(p.stat().st_size>1_000_000 for p in root.glob('app-*.log')):raise RuntimeError('Log GTK excedeu limite do teste')
  if app.poll() is not None:raise RuntimeError('Aplicativo encerrou: '+why+'; '+'\n'.join(p.read_text()[-2500:] for p in root.glob('app-*.log')))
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
  if not found:
   hidden=next((c for c in s.get('controls',[]) if c.get('mapped') and c.get('sensitive') and ((name and c['name']==name) or (label and c['label']==label))),None)
   if hidden or (name and name.startswith('writing-paragraph-')):
    canvas=bool(name and name.startswith('writing-paragraph-'))
    direction=4 if hidden and hidden['y']<440 else 5
    x('mousemove','--window',s['window'],1200 if canvas else 440,700,'click',direction)
   return False
  if tick==s.get('observer_tick'):return False
  tick=s.get('observer_tick');c=found[0];coords=tuple(c[k] for k in ['x','y','width','height']);stable=stable+1 if last==coords else 0;last=coords;return stable>=2
 s=wait(ready,'Controle '+str(name or label));c=controls(s,name,label)[0]
 x('mousemove','--window',c.get('window',s['window']),c['x']+c['width']//2,c['y']+c['height']//2,'click',button)
def fill(name,value):click(name=name);x('key','ctrl+a');x('type','--clearmodifiers','--delay',5,value)
def check(test,label):
 if not test:raise AssertionError(label)
 checks.append(label);print('INLINE-CHECK '+label,flush=True)
def shot(name):
 time.sleep(.9);subprocess.run(['import','-window','root',str(root/(name+'.png'))],env=env,check=True,timeout=10)
 states[name]=state();(root/(name+'.json')).write_text(json.dumps(states[name],ensure_ascii=False,indent=2)+'\n')

def inline_rows(s):return [c for c in s.get('controls',[]) if c.get('mapped') and c['name'].startswith('writing-inline-') and c['name']!='writing-inline-popup']
def last_paragraph():return state()['objects']['paragraphs'][-1]
def launch(packet,title):
 global app,log
 if observer.exists():observer.unlink()
 log=(root/('app-'+packet.stem+'.log')).open('w')
 binary=os.environ.get('INDE_TEST_BINARY',str(BASE/'build-nativo/inde-especial'))
 app=subprocess.Popen([binary,'--arquivo-usabilidade',str(packet),str(observer)],env=env,stdout=log,stderr=log,start_new_session=True)
 s=wait(lambda s:'window' in s and not s.get('file_task',{}).get('active') and controls(s,label=title),'Biblioteca '+title)
 x('windowfocus','--sync',s['window']);x('windowsize',s['window'],1500,1100);click(label=title);wait(lambda s:bool(s.get('objects')),'Folha');click(name='specialty-text')
def close():
 x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar');time.sleep(1);x('key','ctrl+q');check(app.wait(timeout=60)==0,'Encerramento limpo');log.close()
def type_at_end(text):
 p=last_paragraph();click(name='writing-paragraph-'+p['paragraph']);x('key','End');x('type','--clearmodifiers','--delay',35,text)
 wait(lambda s:s.get('content','').endswith(text),'Digitação '+text)
def clear_suffix(text,expected):
 x('key','Escape');p=last_paragraph();click(name='writing-paragraph-'+p['paragraph']);x('key','End');x('key','--repeat',len(text),'--delay',15,'BackSpace');wait(lambda s:s.get('content')==expected,'Remover consulta')
def choose(mode):
 s=wait(lambda s:controls(s,name='inline-project-mode'),'Prévia');c=controls(s,name='inline-project-mode')[0]
 index=next(i for i,o in enumerate(c['options']) if o['id']==mode)
 click(name='inline-project-mode');wait(lambda s:any(c['name']=='inline-project-mode' and c.get('popup') for c in s.get('controls',[])),'Opções da prévia')
 x('key','Home')
 if index:x('key','--repeat',index,'--delay',30,'Down')
 x('key','Return');wait(lambda s:any(c.get('value')==mode for c in controls(s,name='inline-project-mode')),'Escolher '+mode)
def entity_preview(prefix,mode):
 type_at_end(prefix);wait(lambda s:controls(s,name='writing-inline-entity-'+meta['entity']),'Elemento do projeto');click(name='writing-inline-entity-'+meta['entity']);choose(mode);click(label='Inserir escolha')
def paste_entry(name,value):
 click(name=name);x('key','ctrl+a');subprocess.run(['xclip','-selection','clipboard','-in'],input=value,text=True,env=env,check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,timeout=5);x('key','ctrl+v')
try:
 launch(packet,'Comandos na folha');base=state()['content'];type_at_end(' @no')
 if os.environ.get('INDE_TEST_BASELINE'):
  time.sleep(3);check(not inline_rows(state()),'Reprodução anterior: gatilho válido no parágrafo não abre comandos');shot('00-falha-reproduzida');(root/'resultado.json').write_text(json.dumps({'expected_failure_reproduced':True,'checks':checks},ensure_ascii=False,indent=2));raise SystemExit(0)
 s=wait(lambda s:controls(s,name='writing-inline-template-0') and controls(s,name='writing-inline-template-1'),'Reconhecer modelos na folha')
 check(state()['content']==base+' @no','Abrir sugestões não altera o texto');check(any(c.get('focus') and c['name'].startswith('writing-paragraph-') for c in s['controls']),'Popup mantém foco no parágrafo');check(not any(c.get('mapped') and c['name'].startswith('writing-prediction-') for c in s['controls']),'Comandos têm prioridade sobre previsões linguísticas');shot('01-comandos-popup')
 x('key','Left');time.sleep(.5);check(not inline_rows(state()),'Cursor no meio do gatilho dispensa os comandos');x('key','Right');wait(lambda s:controls(s,name='writing-inline-template-0'),'Voltar ao final do gatilho')
 x('key','Escape');time.sleep(.7);check(not inline_rows(state()) and state()['content']==base+' @no','Esc fecha sem inserir e permanece fechado')
 x('key','Left','Right');wait(lambda s:controls(s,name='writing-inline-template-1'),'Reabrir comandos');x('key','Down','Tab');expected=base+' A noite caiu.';wait(lambda s:s.get('content')==expected,'Escolha por setas e Tab');check(True,'Setas e Tab executam o segundo texto pronto')
 x('key','ctrl+z');wait(lambda s:s.get('content')==base+' @no','Desfazer comando');x('key','ctrl+shift+z');wait(lambda s:s.get('content')==expected,'Refazer comando');check(True,'Aceitação usa uma operação separada de undo/refazer');x('key','ctrl+z');wait(lambda s:s.get('content')==base+' @no','Voltar ao gatilho');clear_suffix(' @no',base)
 type_at_end(' (@NOT');wait(lambda s:controls(s,name='writing-inline-template-0'),'Gatilho após pontuação e em maiúsculas');click(name='writing-inline-template-0');wait(lambda s:s.get('content')==base+' (Nota: água e luz.','Substituição com Unicode');check(True,'Comando após parêntese ignora caixa e preserva pontuação, acentos e parágrafo anterior');x('key','ctrl+z');wait(lambda s:s.get('content')==base+' (@NOT','Desfazer literal');clear_suffix(' (@NOT',base)
 type_at_end(' @@no');s=wait(lambda s:controls(s,name='writing-inline-template-2'),'Prefixo duplo');check(not controls(s,name='writing-inline-template-0'),'Prefixo mais longo tem precedência');click(name='writing-inline-template-2');wait(lambda s:s.get('content')==base+' Duplo: preservado.','Inserir prefixo duplo');x('key','ctrl+z');wait(lambda s:s.get('content')==base+' @@no','Desfazer duplo');clear_suffix(' @@no',base)
 type_at_end(' #quebra');wait(lambda s:controls(s,name='writing-inline-template-3'),'Modelo de dois parágrafos');click(name='writing-inline-template-3');wait(lambda s:s.get('content')==base+' Primeira linha.\nSegunda linha.','Inserir modelo de dois parágrafos');check(True,'Modelo multilinha atualiza a folha compartilhada');x('key','ctrl+z');wait(lambda s:s.get('content')==base+' #quebra','Desfazer multiline');clear_suffix(' #quebra',base)
 click(name='editor-prediction-settings');wait(lambda s:controls(s,name='prediction-option-enabled'),'Preferências');click(name='prediction-option-enabled');click(label='Fechar')
 prefix=' @PERSONAGEM:Mara';type_at_end(prefix);s=wait(lambda s:controls(s,name='writing-inline-entity-'+meta['entity']),'Comando com previsões desligadas')
 check(not controls(s,name='writing-inline-entity-'+meta['event']),'Seletor personagem filtra outros tipos');check(True,'Comandos continuam disponíveis com previsões desligadas');click(name='writing-inline-entity-'+meta['entity']);wait(lambda s:controls(s,name='inline-project-mode'),'Prévia explícita');check(state()['content']==base+prefix,'Abrir prévia de entidade não insere nem vincula');shot('02-previa-projeto');click(label='Cancelar');wait(lambda s:not controls(s,name='inline-project-mode'),'Cancelar prévia');check(state()['content']==base+prefix,'Cancelar mantém comando e texto intactos');clear_suffix(prefix,base)
 entity_preview(' @Mara','name');wait(lambda s:s.get('content')==base+' Mara Aurora','Inserir nome sem vínculo');check(True,'Lógica existente insere nome pela prévia');x('key','ctrl+z');wait(lambda s:s.get('content')==base+' @Mara','Desfazer nome');clear_suffix(' @Mara',base)
 entity_preview(' @Mara','summary');wait(lambda s:s.get('content')==base+' Guardiã da torre da manhã.','Inserir resumo');check(True,'Lógica existente insere resumo literal');x('key','ctrl+z');wait(lambda s:s.get('content')==base+' @Mara','Desfazer resumo');clear_suffix(' @Mara',base)
 type_at_end(' @desconhecido:Mara');wait(lambda s:any('Tipo desconhecido' in l for l in s.get('labels',[])),'Diagnóstico de tipo');check(not controls(state(),name='writing-inline-entity-'+meta['entity']),'Tipo desconhecido informa a sintaxe e não executa outra busca');shot('03-diagnostico');clear_suffix(' @desconhecido:Mara',base)
 type_at_end(' autor@exemplo.com');time.sleep(.7);check(not inline_rows(state()),'Endereço de e-mail não vira comando');clear_suffix(' autor@exemplo.com',base)
 type_at_end(' @nov');wait(lambda s:controls(s,name='writing-inline-manage'),'Gerenciar modelos pelo popup');click(name='writing-inline-manage');click(name='inline-model-manage');wait(lambda s:controls(s,name='inline-model-prefix'),'Novo modelo')
 fill('inline-model-prefix','#');fill('inline-model-keyword','saudacao');fill('inline-model-label','Saudacao do usuario');paste_entry('inline-model-content','Saudação do usuário.');fill('inline-model-prefix',' #');click(label='Salvar modelo');wait(lambda s:controls(s,name='inline-model-prefix') and any('Modelo não foi salvo' in l for l in s.get('labels',[])),'Correção de cadastro inválido');check(controls(state(),name='inline-model-content')[0].get('value')=='Saudação do usuário.','Modelo inválido mantém o rascunho e explica a falha');fill('inline-model-prefix','#');click(label='Salvar modelo');wait(lambda s:not controls(s,name='inline-model-prefix'),'Salvar modelo pela interface');clear_suffix(' @nov',base)
 type_at_end(' #sau');wait(lambda s:controls(s,name='writing-inline-template-5'),'Novo modelo reconhecido');click(name='writing-inline-template-5');final_base=base+' Saudação do usuário.';wait(lambda s:s.get('content')==final_base,'Executar novo modelo');check(True,'Modelo criado pelo gerenciador aparece imediatamente no mesmo popup')
 entity_preview(' @Mara','name-link');saved=final_base+' Mara Aurora';wait(lambda s:s.get('content')==saved,'Inserir nome e vínculo');check(True,'Escolha explícita nome e vínculo reutiliza a associação semântica');shot('04-nome-vinculado')
 p=last_paragraph();click(name='writing-paragraph-'+p['paragraph']);x('key','End','Left','alt+Return');wait(lambda s:controls(s,label='Voltar à escrita') and 'Mara Aurora' in s.get('labels',[]),'Abrir vínculo criado');check(True,'Vínculo criado pelo comando abre a ficha no Planejamento');click(label='Voltar à escrita');wait(lambda s:bool(s.get('objects')),'Retorno à escrita')
 type_at_end(' @no');wait(lambda s:controls(s,name='writing-inline-template-0'),'Popup antes da troca de documento');click(name='writing-library');click(label='Documento vizinho');wait(lambda s:s.get('content')=='Outro documento.','Trocar documento');check(not inline_rows(state()),'Troca de documento descarta candidatos antigos')
 type_at_end(' @no');time.sleep(.8);check(not controls(state(),name='writing-inline-template-0'),'Textos prontos não atravessam documentos');clear_suffix(' @no','Outro documento.');close()
 subprocess.run([str(BASE/'build-nativo/inde_project_file'),'reabrir',str(packet),str(root/'confirmed-A')],env=env,check=True,capture_output=True)
 with sqlite3.connect(f'file:{root}/confirmed-A/data/project.sqlite3?mode=ro',uri=True) as db:
  check(db.execute('SELECT content FROM documents WHERE id=?',(meta['document'],)).fetchone()[0]==saved+' @no','Texto salvo e reaberto coincide exatamente com a última digitação')
  check(db.execute('SELECT count(*) FROM semantic_annotations WHERE document_id=? AND type_key="inde.semantic.entity-mention"',(meta['document'],)).fetchone()[0]==1,'Somente a escolha explícita de vínculo criou associação')
  check(db.execute('PRAGMA integrity_check').fetchone()[0]=='ok' and not db.execute('PRAGMA foreign_key_check').fetchall(),'Arquivo salvo conserva integridade e chaves estrangeiras')
 packet=root/'B.inde';launch(packet,'Outro projeto');other_base=state()['content'];type_at_end(' @Mara');time.sleep(.8);check(not controls(state(),name='writing-inline-entity-'+meta['entity']),'Entidades não atravessam projetos');clear_suffix(' @Mara',other_base);type_at_end(' @no');time.sleep(.8);check(not controls(state(),name='writing-inline-template-0'),'Modelos não atravessam projetos');clear_suffix(' @no',other_base);close()
 learning=root/'data/inde/writing-prediction.sqlite3'
 if learning.exists():
  with sqlite3.connect(learning) as db:check(db.execute('SELECT count(*) FROM choices_scoped').fetchone()[0]==0,'Comandos não alimentam aprendizado linguístico')
 for path in root.glob('app-*.log'):
  messages=path.read_text();unexpected=[l for l in messages.splitlines() if 'Gtk-WARNING' in l and "Can't handle >16bit keyvals" not in l];check(not unexpected and 'Gtk-CRITICAL' not in messages,'Sem falhas GTK: '+path.name)
 (root/'resultado.json').write_text(json.dumps({'ok':True,'checks':checks},ensure_ascii=False,indent=2)+'\n')
except BaseException:
 if state():
  (root/'falha.json').write_text(json.dumps(state(),ensure_ascii=False,indent=2))
  subprocess.run(['import','-window','root',str(root/'falha.png')],env=env,timeout=10)
 raise
finally:
 if app and app.poll() is None:os.killpg(app.pid,signal.SIGKILL);app.wait(timeout=10)
 if log and not log.closed:log.close()
