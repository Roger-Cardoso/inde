"""Project vocabulary, dictionary updates and entity links through real input.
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
subprocess.run([str(BASE/'build-nativo/inde_text_prediction_vocabulary_tests'),str(root/'fixture')],env=env,check=True)
meta=json.loads((root/'fixture/fixture.json').read_text())
for key in ['A','B']:
 subprocess.run([str(BASE/'build-nativo/inde_project_file'),'converter-blocos',str(root/f'fixture/{key}.inde'),str(root/f'{key}.inde')],env=env,check=True,capture_output=True)
(root/'config/inde').mkdir(parents=True,exist_ok=True)
shutil.copyfile(root/'fixture/dictionaries.json',root/'config/inde/dictionaries.json')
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
  if not found or tick==s.get('observer_tick'):return False
  tick=s.get('observer_tick');c=found[0];coords=tuple(c[k] for k in ['x','y','width','height']);stable=stable+1 if last==coords else 0;last=coords;return stable>=2
 s=wait(ready,'Controle '+str(name or label));c=controls(s,name,label)[0]
 x('mousemove','--window',c.get('window',s['window']),c['x']+c['width']//2,c['y']+c['height']//2,'click',button)
def fill(name,value):click(name=name);x('key','ctrl+a');x('type','--clearmodifiers','--delay',5,value)
def check(test,label):
 if not test:raise AssertionError(label)
 checks.append(label);print('PREDICTION-CHECK '+label,flush=True)
def shot(name):
 time.sleep(.9);subprocess.run(['import','-window','root',str(root/(name+'.png'))],env=env,check=True,timeout=10)
 states[name]=state();(root/(name+'.json')).write_text(json.dumps(states[name],ensure_ascii=False,indent=2)+'\n')

def predictions(s):return [c for c in s.get('controls',[]) if c.get('mapped') and c['name'].startswith('writing-prediction-') and c['name']!='writing-prediction-popup']
def candidate(s,word):return next((c for c in predictions(s) if c['label'].split('  ·  ')[0]==word),None)
def launch(packet,title):
 global app,log
 if observer.exists():observer.unlink()
 log=(root/('app-'+packet.stem+'.log')).open('w')
 app=subprocess.Popen([str(BASE/'build-nativo/inde-especial'),'--arquivo-usabilidade',str(packet),str(observer)],env=env,stdout=log,stderr=log,start_new_session=True)
 s=wait(lambda s:'window' in s and not s.get('file_task',{}).get('active') and controls(s,label=title),'Biblioteca '+title)
 x('windowfocus','--sync',s['window']);x('windowsize',s['window'],1500,1100);click(label=title);wait(lambda s:bool(s.get('objects')),'Folha');click(name='specialty-text')
 return state()['objects']['paragraphs'][0]
def close():
 x('key','ctrl+s');wait(lambda s:not s.get('file_task',{}).get('active'),'Salvar');time.sleep(1);x('key','ctrl+q');check(app.wait(timeout=60)==0,'Encerramento limpo');log.close()
def at_end(p,text):
 click(name='writing-paragraph-'+p['paragraph']);x('key','End');x('type','--clearmodifiers','--delay',35,text)
 wait(lambda s:s.get('content','').endswith(text),'Digitação '+text)
def hover(p):
 name='writing-paragraph-'+p['paragraph'];x('mousemove','--window',state()['window'],20,25);time.sleep(.4);c=controls(state(),name=name)[0]
 x('mousemove','--window',c.get('window',state()['window']),c['x']+20,c['y']+c['height']//2)
 return wait(lambda s:any('Ctrl+clique' in c.get('hover','') for c in controls(s,name=name)),'Tooltip de vínculo')
try:
 p=launch(packet,'Vínculos no texto');original=state()['content'];name='writing-paragraph-'+p['paragraph']
 s=hover(p);hint=controls(s,name=name)[0]['hover']
 check('Vareon Renovada' in hint and 'Guardiã das torres da aurora' in hint and 'Vínculo:' in hint,'Tooltip resolve nome atual, resumo e papel do vínculo');shot('01-tooltip-vinculo')
 c=controls(state(),name=name)[0];x('click',1);time.sleep(.4)
 check(bool(controls(state(),name=name)),'Clique simples continua na escrita')
 x('keydown','Control_L');x('click',1);x('keyup','Control_L')
 wait(lambda s:bool(controls(s,label='Voltar à escrita')) and 'Vareon Renovada' in s.get('labels',[]),'Ctrl+clique abre a ficha')
 check(True,'Ctrl+clique abre a ficha no Planejamento');shot('02-ficha-planejamento');click(label='Voltar à escrita')
 wait(lambda s:bool(controls(s,name=name)),'Retorno à escrita');check(state()['content']==original,'Voltar à escrita conserva o texto')
 click(name=name);x('key','Home','Right','alt+Return');wait(lambda s:bool(controls(s,label='Voltar à escrita')),'Alt+Enter abre vínculo')
 check(True,'Alt+Enter abre o vínculo pelo teclado');click(label='Voltar à escrita');wait(lambda s:bool(controls(s,name=name)),'Retorno')
 for prefix,term,origin in [(' iso','IsoLúmen','Dicionário pessoal'),(' var','Vareon Renovada','Elemento do projeto'),(' Dom Va','Dom Vareon','Apelido do projeto'),(' aurim','Aurimês','Tempo do projeto')]:
  at_end(p,prefix);s=wait(lambda s:candidate(s,term),'Sugestão '+term)
  check(origin in candidate(s,term)['label'],'Origem identificada: '+term);shot('03-'+term.split()[0])
  click(name=candidate(s,term)['name']);expected=original+prefix[:len(prefix)-len(prefix.lstrip())]+term
  wait(lambda s:s.get('content')==expected,'Aceitar '+term);check(True,'Inserção correta sem duplicar prefixo: '+term)
  x('key','ctrl+z');wait(lambda s:s.get('content')==original+prefix,'Desfazer '+term)
  # The typing itself can be grouped; delete exactly the characters typed.
  x('key','End');x('key','--repeat',len(prefix),'--delay',20,'BackSpace');wait(lambda s:s.get('content')==original,'Limpar prefixo')
 # Add a new personal word through the real INDE dictionary manager.
 click(name='editor-command-search');wait(lambda s:'Enter executa' in ' '.join(s.get('labels',[])),'Busca de comandos');x('type','--clearmodifiers','--delay',20,'dicion');x('key','Return')
 wait(lambda s:controls(s,name='dictionary-word-'+meta['dictionary']),'Gerenciador de dicionários')
 click(name='dictionary-word-'+meta['dictionary']);subprocess.run(['xclip','-selection','clipboard','-in'],input='LumiZéfiro',text=True,env=env,check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,timeout=5);x('key','ctrl+v');click(label='Adicionar')
 wait(lambda s:any('LumiZéfiro' in text for text in s.get('labels',[])),'Palavra adicionada');click(label='Fechar')
 at_end(p,' lumiz');s=wait(lambda s:candidate(s,'LumiZéfiro'),'Dicionário atualizado sem reiniciar')
 check(True,'Palavra cadastrada no gerenciador aparece imediatamente nas previsões');shot('04-dicionario-atualizado');x('key','Escape')
 x('key','End');x('key','--repeat',6,'--delay',20,'BackSpace');wait(lambda s:s.get('content')==original,'Limpar última consulta')
 click(name='editor-prediction-settings');wait(lambda s:controls(s,name='prediction-option-entities'),'Preferências')
 check(all(controls(state(),name='prediction-option-'+k) for k in ['personal','entities','temporal']),'As três fontes possuem controles independentes')
 click(name='prediction-option-entities');click(label='Fechar');at_end(p,' var');time.sleep(1.7)
 check(not candidate(state(),'Vareon Renovada'),'Desativar entidades remove nomes do popup');x('key','Escape');x('key','End');x('key','--repeat',4,'--delay',20,'BackSpace')
 click(name='editor-prediction-settings');click(name='prediction-option-entities');click(label='Fechar')
 click(label='Biblioteca');click(label='Vínculos múltiplos');wait(lambda s:bool(s.get('objects')),'Documento com vínculos múltiplos')
 p=state()['objects']['paragraphs'][0];click(name='writing-paragraph-'+p['paragraph']);x('key','Home','Right','alt+Return')
 wait(lambda s:controls(s,name='linked-entity-open-'+meta['other_entity']),'Escolha explícita de elemento')
 check(bool(controls(state(),name='linked-entity-open-'+meta['entity'])),'Trecho com duas entidades oferece ambas as fichas');shot('05-escolha-de-vinculos')
 click(name='linked-entity-open-'+meta['other_entity']);wait(lambda s:bool(controls(s,label='Voltar à escrita')) and 'Mara da Aurora' in s.get('labels',[]),'Ficha escolhida')
 check(True,'Escolha de vínculo abre a ficha selecionada');click(label='Voltar à escrita');wait(lambda s:controls(s,name='writing-paragraph-'+p['paragraph']),'Retorno ao documento de origem')
 x('key','ctrl+s');time.sleep(1);check(state()['content']==original,'Consultas e navegação preservam texto original');close()
 subprocess.run([str(BASE/'build-nativo/inde_project_file'),'reabrir',str(packet),str(root/'confirmed-A')],env=env,check=True,capture_output=True)
 with sqlite3.connect(f'file:{root}/confirmed-A/data/project.sqlite3?mode=ro',uri=True) as db:
  check(db.execute('SELECT content FROM documents WHERE id=?',(meta['document'],)).fetchone()[0]==original,'Arquivo reaberto mantém exatamente o texto')
  check(db.execute('SELECT count(*) FROM document_format_spans').fetchone()[0]==0,'Sublinhado dos links não vira formatação autoral')
  check(db.execute('SELECT count(*) FROM semantic_annotations WHERE document_id=? AND type_key!="inde.author.narrative-section"',(meta['document'],)).fetchone()[0]==1,'Vínculo semântico continua salvo sem criar vínculos por sugestão')
  check(db.execute('PRAGMA integrity_check').fetchone()[0]=='ok' and not db.execute('PRAGMA foreign_key_check').fetchall(),'Integridade e chaves estrangeiras preservadas')
 packet=root/'B.inde';p=launch(packet,'Outro projeto');base=state()['content']
 for prefix,forbidden in [(' var','Vareon Renovada'),(' Dom Va','Dom Vareon'),(' aurim','Aurimês')]:
  at_end(p,prefix);time.sleep(1.7);check(not candidate(state(),forbidden),'Projeto B não recebe '+forbidden);x('key','Escape');x('key','End');x('key','--repeat',len(prefix),'--delay',20,'BackSpace');wait(lambda s:s.get('content')==base,'Restaurar B')
 close()
 for path in root.glob('app-*.log'):
  messages=path.read_text();unexpected=[l for l in messages.splitlines() if 'Gtk-WARNING' in l and "Can't handle >16bit keyvals" not in l]
  check(not unexpected and 'Gtk-CRITICAL' not in messages,'Sem falhas GTK: '+path.name)
 (root/'resultado.json').write_text(json.dumps({'ok':True,'checks':checks},ensure_ascii=False,indent=2)+'\n')
except BaseException:
 if state():(root/'falha.json').write_text(json.dumps(state(),ensure_ascii=False,indent=2))
 raise
finally:
 if app and app.poll() is None:os.killpg(app.pid,signal.SIGKILL);app.wait(timeout=10)
 if log and not log.closed:log.close()
