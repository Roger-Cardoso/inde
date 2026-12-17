"""Explicitly approved X11: real native moderator and real Worker/SQLite fixture."""
import argparse
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import sys
import time
import uuid
from urllib.request import Request, urlopen
from urllib.parse import urlencode

REPO=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(REPO))
from ambiente import native_environment
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('output',type=Path);p.add_argument('--fixture',type=Path,required=True)
a=p.parse_args();root=a.output.resolve();root.mkdir(parents=True,exist_ok=False)
fixture=json.loads(a.fixture.read_text());widgets=root/'widgets.json'
env=native_environment(root/'perfil',REPO)
env.update(DISPLAY=':0',GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_A11Y='none',GTK_USE_PORTAL='0',G_DEBUG='fatal-criticals',
           XDG_STATE_HOME=str(root/'estado'),XDG_DATA_HOME=str(root/'dados'),XDG_CACHE_HOME=str(root/'cache'))
log=(root/'studio.log').open('w')
app=subprocess.Popen([str(REPO/'build-nativo/inde_comments_studio'),str(a.fixture.resolve()),str(widgets)],env=env,stdout=log,stderr=log,start_new_session=True)
(root/'app.pid').write_text(str(app.pid));events=[]
def state():
 try:return json.loads(widgets.read_text())
 except (OSError,json.JSONDecodeError):return {}
def wait(test,message,seconds=30):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  if app.poll() is not None:raise RuntimeError('Studio encerrou: '+message)
  if test(state()):return state()
  time.sleep(.1)
 raise RuntimeError('Tempo excedido: '+message)
def controls(s,label=None,name=None,contains=None):
 return [c for c in s.get('controls',[]) if c.get('mapped') and c.get('sensitive') and c.get('hittable') and
         ((label is not None and c['label']==label) or (name is not None and c['name']==name) or
          (contains is not None and c['name'].startswith('comments-item-') and contains in c['label']))]
def x(*args):
 subprocess.run(['xdotool',*map(str,args)],env=env,check=True,timeout=10);time.sleep(.25)
def click(label=None,name=None,contains=None):
 s=wait(lambda s:bool(controls(s,label,name,contains)),str(label or name or contains));c=controls(s,label,name,contains)[0]
 x('mousemove','--window',c.get('window',s['window']),c['x']+c['width']//2,c['y']+c['height']//2,'click',1)
def paste(text):
 subprocess.run(['xclip','-selection','clipboard','-in'],input=str(text),text=True,check=True,env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 x('key','--delay',80,'ctrl+a','ctrl+v')
def ready():wait(lambda s:not s.get('busy',True),'Operação concluída')
def query(sql,params=()):
 with sqlite3.connect('file:'+str(a.fixture.parent/'comments.sqlite3')+'?mode=ro',uri=True) as db:return db.execute(sql,params).fetchall()
def public():
 req=Request(fixture['api_url']+'/v1/comments?'+urlencode({'thread':fixture['thread']}),headers={'Origin':fixture['site_origin']})
 with urlopen(req,timeout=10) as r:return json.load(r)['items']
def choose_filter(index,value):
 click(name='comments-status-filter');x('key','Home',*(['Down']*index),'Return','Tab')
 wait(lambda s:any(c.get('value')==value for c in s['controls'] if c['name']=='comments-status-filter'),'Filtro selecionado')
 click('Atualizar comentários');ready()
def snapshot(tag):
 time.sleep(.4);s=state();(root/(tag+'.json')).write_text(json.dumps(s,ensure_ascii=False,indent=2))
 subprocess.run(['import','-window',str(s['window']),str(root/(tag+'.png'))],env=env,check=True,timeout=15)
 print(tag,flush=True)
def check(text):events.append(text);(root/'checkpoints.json').write_text(json.dumps(events,ensure_ascii=False,indent=2))
try:
 wait(lambda s:'window'in s,'Janela do Studio');x('windowactivate','--sync',state()['window'])
 # Keep the test window clear of the user's always-on-top video window.
 x('windowmove','--sync',state()['window'],0,0)
 click(name='comments-credential-path');paste(fixture['credential']);x('key','Tab')
 wait(lambda s:any(c.get('value')==fixture['credential'] for c in s['controls'] if c['name']=='comments-credential-path'),'Caminho privado preenchido')
 click('Conectar moderação');wait(lambda s:not s.get('busy',True) and any('2 comentário(s) carregado(s)' in t for t in s.get('labels',[])),'Fila carregada')
 assert public()==[];snapshot('01-pendentes-privados')
 click(contains='Leitora fictícia');click('Aprovar comentário')
 wait(lambda s:len(public())==1,'Aprovação pública');ready();root_item=public()[0];snapshot('02-aprovado-no-leitor')
 check('Mensagem pendente fica privada; aprovação pelo Studio chega ao endpoint público')
 payload={'thread':fixture['thread'],'author':'Resposta fictícia','body':'A pista na torre foi interessante.','parent_id':root_item['id'],
          'request_id':str(uuid.uuid4()),'turnstile_token':'local-fixture-token'}
 req=Request(fixture['api_url']+'/v1/comments',data=json.dumps(payload).encode(),method='POST',headers={'Origin':fixture['site_origin'],'Content-Type':'application/json'})
 with urlopen(req,timeout=10) as r:assert r.status==202
 choose_filter(1,'approved');click(contains='Leitora fictícia');click('Alternar spoiler');wait(lambda s:public()[0]['spoiler']==1,'Spoiler aplicado');ready()
 choose_filter(0,'pending');click(contains='Resposta fictícia');click('Aprovar comentário');wait(lambda s:len(public())==2,'Resposta aprovada');ready()
 assert all(c['spoiler']==1 for c in public());snapshot('03-spoiler-e-resposta');check('Spoiler aplicado no Studio protege também a resposta aprovada')
 choose_filter(1,'approved');click(contains='Leitora fictícia');click('Ocultar comentário');wait(lambda s:public()==[],'Pai oculto');ready();snapshot('04-ocultacao-publica')
 check('Ocultar comentário principal também retira sua resposta da leitura pública')
 choose_filter(2,'hidden');click(contains='Leitora fictícia');click('Voltar a pendente');ready()
 choose_filter(0,'pending');click(contains='Leitora fictícia');click('Excluir comentário…');snapshot('05-exclusao-em-revisao')
 before=query('SELECT count(*) FROM comments')[0][0];click('Cancelar exclusão');assert query('SELECT count(*) FROM comments')[0][0]==before
 click('Exportar cópia privada…');s=wait(lambda s:bool(s.get('native_dialogs')),'Seletor de exportação')
 dialog=s['native_dialogs'][0];assert dialog['modal'] and dialog['parent']==s['window']
 x('windowactivate','--sync',dialog['window']);x('key','ctrl+l');output=root/'comentarios-privados.json';paste(output)
 click('Exportar cópia');wait(lambda s:output.is_file() and not s.get('busy',True),'Cópia privada')
 exported=json.loads(output.read_text());assert len(exported['comentarios'])==3 and 'admin_token' not in output.read_text();assert output.stat().st_mode&0o077==0
 snapshot('06-copia-privada');check('Cancelar exclusão preserva mensagens; exportação privada contém três mensagens e permissão 600')
 click('Excluir comentário…');click('Excluir comentário e respostas');wait(lambda s:query('SELECT count(*) FROM comments')[0][0]==1,'Exclusão em cascata');ready();snapshot('07-exclusao-confirmada')
 assert public()==[];check('Exclusão confirmada remove pai e resposta; a outra mensagem permanece pendente')
 choose_filter(3,'all');click(name='comments-search');paste('chave');x('key','Return');ready()
 assert any('1 comentário(s)' in t for t in state()['labels']);snapshot('08-busca-servidor');check('Busca por texto aplicada no servidor')
 x('key','alt+F4');assert app.wait(timeout=20)==0
 text=(root/'studio.log').read_text();assert not any(t in text for t in ['CRITICAL','WARNING','without a transient parent']),text
 (root/'resultado.json').write_text(json.dumps({'passed':True,'synthetic':True,'turnstile':'stub only in loopback fixture','global_round':'deferred','checks':events},ensure_ascii=False,indent=2))
except Exception as error:
 (root/'interrupcao.txt').write_text(repr(error)+'\n')
 if app.poll() is None and state().get('window'):snapshot('interrupcao')
 raise
