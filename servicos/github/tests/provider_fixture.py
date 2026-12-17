"""Explicit loopback GitHub emulator backed by real, isolated Git object databases."""
import base64
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import secrets
import subprocess
import sys
import threading
import time
from urllib.parse import parse_qs, unquote, urlsplit

ROOT=Path(sys.argv[1]).resolve()
ROOT.mkdir(parents=True,exist_ok=False)
os.chmod(ROOT,0o700)
LOCK=threading.RLock()
ENV=dict(os.environ,HOME=str(ROOT),GIT_CONFIG_GLOBAL='/dev/null',GIT_CONFIG_SYSTEM='/dev/null',
         GIT_AUTHOR_NAME='Autoria fictícia',GIT_AUTHOR_EMAIL='fiction@example.invalid',
         GIT_COMMITTER_NAME='INDE fictício',GIT_COMMITTER_EMAIL='fixture@example.invalid')
REPOS={}
CALLS=[]
DEVICES={}
TOKENS={}
REFRESH={}
STATE=dict(refreshes=0,issued=0,protected=False,truncated=False,lost_ref=False,pages_ready=True,
           device_mode='normal',polls=[],writes=0,missing_tree=False,deployment_mode='success')


def git(repo,*args,data=None,check=True):
    return subprocess.run(['/usr/bin/git','--git-dir='+str(repo),*args],input=data,env=ENV,
                          capture_output=True,check=check)


def blob(repo,data):
    return git(repo,'hash-object','-w','--stdin',data=data).stdout.decode().strip()


def tree(repo,files):
    root={}
    for path,entry in files.items():
        node=root;parts=path.split('/')
        for part in parts[:-1]:node=node.setdefault(part,{})
        node[parts[-1]]=entry
    def emit(node):
        lines=[]
        for name,value in sorted(node.items()):
            if isinstance(value,dict):mode,kind,sha='040000','tree',emit(value)
            else:mode,kind,sha=value
            lines.append((mode+' '+kind+' '+sha+'\t'+name).encode()+b'\0')
        return git(repo,'mktree','-z',data=b''.join(lines)).stdout.decode().strip()
    return emit(root)


def commit(repo,sha,parent=None,message='Atualização fictícia'):
    args=['commit-tree',sha,'-m',message]
    if parent:args+=['-p',parent]
    return git(repo,*args).stdout.decode().strip()


def files(repo,ref):
    data=git(repo,'ls-tree','-rz',ref).stdout
    return {name.decode():tuple(meta.decode().split(' ')) for part in data.split(b'\0') if part
            for meta,name in [part.split(b'\t',1)]}


def head(repo,branch='main'):
    result=git(repo,'rev-parse','refs/heads/'+branch,check=False)
    return result.stdout.decode().strip() if result.returncode==0 else None


def metadata(name):
    return dict(id=list(REPOS).index(name)+1,full_name=name,default_branch='main',archived=False,
                private=False,html_url='https://github.com/'+name,permissions=dict(push=name!='autoria/segundo'))


for name in ('autoria/site','autoria/segundo','autoria/vazio'):
    repo=ROOT/(name.replace('/','-')+'.git')
    subprocess.run(['/usr/bin/git','init','--bare','--object-format=sha1',str(repo)],env=ENV,check=True,capture_output=True)
    REPOS[name]=repo
    if name.endswith('vazio'):continue
    contents={p:('100644','blob',blob(repo,data)) for p,data in
              {'README.md':b'Repositorio ficticio de teste\n','autoria/privado.txt':b'PRESERVAR FORA DA PUBLICACAO\n'}.items()}
    initial=commit(repo,tree(repo,contents))
    git(repo,'update-ref','refs/heads/main',initial)
    git(repo,'update-ref','refs/heads/publicacao/teste',initial)


def issue():
    STATE['issued']+=1
    token='ghu_demo_'+secrets.token_hex(24);refresh='ghr_demo_'+secrets.token_hex(24)
    TOKENS[token]=True;REFRESH[refresh]=token
    return dict(access_token=token,refresh_token=refresh,expires_in=28800,
                refresh_token_expires_in=15897600,scope='',token_type='bearer')


class Handler(BaseHTTPRequestHandler):
    def log_message(self,*args):pass

    def send(self,code,data):
        content=b'' if data is None else json.dumps(data).encode()
        self.send_response(code);self.send_header('Content-Type','application/json')
        self.send_header('Content-Length',str(len(content)));self.end_headers();self.wfile.write(content)

    def handle_request(self):
        with LOCK:
            try:self.route()
            except Exception as error:
                # Fixture diagnostics omit requests, authorization headers and tokens.
                self.send(500,{'message':type(error).__name__})

    do_GET=handle_request
    do_POST=handle_request
    do_PATCH=handle_request

    def route(self):
        parsed=urlsplit(self.path);path=unquote(parsed.path);query=parse_qs(parsed.query)
        raw=self.rfile.read(int(self.headers.get('Content-Length','0')))
        if self.headers.get('Content-Type','').startswith('application/x-www-form-urlencoded'):
            body={key:items[0] for key,items in parse_qs(raw.decode()).items()}
        else:body=json.loads(raw) if raw else {}
        if path=='/demo/authorize':
            for device in DEVICES.values():
                if device['user_code']==body['user_code']:device['authorized']=True
            return self.send(200,{'accepted':True})
        if path=='/demo/control':
            if body.get('empty_current'):
                repo=REPOS['autoria/site'];before=head(repo)
                git(repo,'update-ref','refs/heads/main',commit(repo,tree(repo,{}),before,'Remoção de todos os arquivos'))
            if body.get('advance'):
                repo=REPOS['autoria/site'];before=head(repo);entries=files(repo,before)
                entries['README.md']=('100644','blob',blob(repo,b'Outra atualizacao ficticia\n'))
                git(repo,'update-ref','refs/heads/main',commit(repo,tree(repo,entries),before,'Mudança concorrente'))
            for key in ('protected','truncated','lost_ref','pages_ready','device_mode','missing_tree','deployment_mode'):
                if key in body:STATE[key]=body[key]
            return self.send(200,{'accepted':True})
        if path=='/demo/status':
            return self.send(200,dict(calls=CALLS,heads={name:head(repo) for name,repo in REPOS.items()},
                writes=STATE['writes'],refreshes=STATE['refreshes'],issued=STATE['issued'],polls=STATE['polls'],
                parents={name:[line.split()[1] for line in git(repo,'cat-file','-p',head(repo)).stdout.decode().splitlines() if line.startswith('parent ')] if head(repo) else [] for name,repo in REPOS.items()},
                outside_publication={p:v[2] for p,v in files(REPOS['autoria/site'],head(REPOS['autoria/site'])).items() if not p.startswith('publicado/')}))
        if path=='/login/device/code':
            assert body.get('client_id')=='demo-client' and body.get('scope')=='offline_access'
            if STATE['device_mode']=='disabled':return self.send(400,{'error':'device_flow_disabled'})
            device=secrets.token_hex(20);code='DEMO-'+str(len(DEVICES)+1).zfill(4)
            DEVICES[device]=dict(user_code=code,authorized=False,polls=0,last=None)
            return self.send(200,dict(device_code=device,user_code=code,verification_uri=ORIGIN+'/device',
                expires_in=2 if STATE['device_mode']=='expired' else 120,interval=1))
        if path=='/login/oauth/access_token':
            if body.get('grant_type')=='refresh_token':
                old=REFRESH.pop(body.get('refresh_token'),None)
                if old is None:return self.send(400,{'error':'bad_refresh_token'})
                TOKENS.pop(old,None);STATE['refreshes']+=1
                return self.send(200,issue())
            assert body.get('grant_type')=='urn:ietf:params:oauth:grant-type:device_code'
            device=DEVICES[body['device_code']];device['polls']+=1;now=time.monotonic()
            if device['last'] is not None:STATE['polls'].append(round(now-device['last'],3))
            device['last']=now
            mode=STATE['device_mode']
            if mode=='denied':return self.send(200,{'error':'access_denied'})
            if mode=='expired':return self.send(200,{'error':'expired_token'})
            if mode=='slow' and device['polls']==1:return self.send(200,{'error':'slow_down','interval':6})
            if not device['authorized'] or device['polls']==1:return self.send(200,{'error':'authorization_pending'})
            return self.send(200,issue())
        if not path.startswith('/api/'):
            return self.send(404,{'message':'Not Found'})
        token=self.headers.get('Authorization','').removeprefix('Bearer ')
        if token not in TOKENS:return self.send(401,{'message':'Bad credentials'})
        assert self.headers.get('X-GitHub-Api-Version')=='2026-03-10'
        path=path[4:];CALLS.append(dict(method=self.command,path=path))
        if path=='/user':return self.send(200,dict(id=123,login='autoria-ficticia'))
        if path=='/user/installations':return self.send(200,dict(installations=[dict(id=42,app_slug='inde-demo')],total_count=1))
        if path=='/user/installations/42/repositories':
            page=int(query.get('page',['1'])[0])
            batch=[metadata('autoria/site')]+[dict(id=100+i,archived=True,full_name='autoria/arquivo'+str(i)) for i in range(99)] if page==1 else [metadata('autoria/site'),metadata('autoria/segundo'),metadata('autoria/vazio')]
            return self.send(200,dict(repositories=batch,total_count=102))
        parts=path.split('/')
        if len(parts)<4 or parts[1]!='repos':return self.send(404,{'message':'Not Found'})
        name=parts[2]+'/'+parts[3]
        if name not in REPOS:return self.send(404,{'message':'Not Found'})
        repo=REPOS[name];tail='/'+'/'.join(parts[4:]) if len(parts)>4 else ''
        if self.command!='GET' and name=='autoria/segundo':return self.send(403,{'message':'Read only'})
        if not tail:return self.send(200,metadata(name))
        if tail=='/branches':
            return self.send(200,[] if head(repo) is None else [dict(name='main',protected=STATE['protected']),dict(name='publicacao/teste',protected=False)])
        if tail=='/pages':return self.send(200,dict(build_type='workflow',html_url='https://autoria.github.io/site/')) if STATE['pages_ready'] else self.send(404,{'message':'Not Found'})
        if tail.startswith('/git/ref/heads/'):
            sha=head(repo,tail.removeprefix('/git/ref/heads/'))
            return self.send(200,{'object':{'sha':sha}}) if sha else self.send(409,{'message':'Empty repository'})
        if tail.startswith('/git/commits/'):
            sha=tail.removeprefix('/git/commits/');data=git(repo,'cat-file','-p',sha).stdout.decode()
            return self.send(200,dict(sha=sha,tree=dict(sha=data.splitlines()[0].split()[1])))
        if tail.startswith('/git/trees/'):
            sha=tail.removeprefix('/git/trees/')
            if sha=='4b825dc642cb6eb9a060e54bf8d69288fbee4904' or STATE['missing_tree']:
                return self.send(404,{'message':'Not Found'})
            if query.get('recursive')==['1']:
                entries=[dict(path=p,mode=v[0],type=v[1],sha=v[2]) for p,v in files(repo,sha).items()]
            else:
                entries=[dict(path=name.decode(),mode=meta.decode().split()[0],type=meta.decode().split()[1],sha=meta.decode().split()[2])
                         for part in git(repo,'ls-tree','-z',sha).stdout.split(b'\0') if part
                         for meta,name in [part.split(b'\t',1)]]
            return self.send(200,dict(sha=sha,tree=entries,truncated=STATE['truncated']))
        if tail.startswith('/contents/'):
            file=tail.removeprefix('/contents/');ref=query.get('ref',[head(repo)])[0]
            entries=files(repo,ref)
            if file not in entries:return self.send(404,{'message':'Not Found'})
            sha=entries[file][2];data=git(repo,'cat-file','blob',sha).stdout
            return self.send(200,dict(sha=sha,content=base64.b64encode(data).decode(),encoding='base64'))
        if tail.startswith('/actions/workflows/'):
            mode=STATE['deployment_mode']
            if mode=='retry_recovered':mode='success' if query['head_sha'][0]==head(repo) else 'failure'
            run=dict(id=2,run_attempt=1,head_sha=query['head_sha'][0],event='push',
                     status=mode if mode in ('queued','waiting','in_progress') else 'completed',
                     conclusion=None if mode in ('queued','waiting','in_progress') else
                         'failure' if mode in ('failure','details_unavailable') or not STATE['pages_ready'] else mode,
                     html_url='https://github.com/'+name+'/actions/runs/2')
            runs=[] if mode=='missing' else [dict(run,id=1,run_attempt=4,conclusion='failure'),run]
            return self.send(200,dict(workflow_runs=runs))
        if tail=='/actions/runs/2/jobs':
            if STATE['deployment_mode']=='details_unavailable':return self.send(503,{'message':'Temporarily unavailable'})
            return self.send(200,dict(jobs=[dict(name='deploy',conclusion='failure',steps=[
                dict(name='Upload do pacote',conclusion='success'),
                dict(name='Run actions/deploy-pages@v4',conclusion='failure')])]))
        if self.command=='POST' and tail=='/git/blobs':
            assert body['encoding']=='base64';STATE['writes']+=1
            return self.send(201,dict(sha=blob(repo,base64.b64decode(body['content'],validate=True))))
        if self.command=='POST' and tail=='/git/trees':
            if body.get('base_tree')=='4b825dc642cb6eb9a060e54bf8d69288fbee4904':
                return self.send(422,{'message':'Empty base tree is unavailable'})
            CALLS[-1]['base_tree_present']='base_tree' in body
            entries=files(repo,body['base_tree']) if 'base_tree' in body else {}
            for entry in body['tree']:
                if entry['sha'] is None:entries.pop(entry['path'],None)
                else:entries[entry['path']]=(entry['mode'],entry['type'],entry['sha'])
            STATE['writes']+=1
            return self.send(201,dict(sha=tree(repo,entries)))
        if self.command=='POST' and tail=='/git/commits':
            assert len(body['parents'])==1;STATE['writes']+=1
            return self.send(201,dict(sha=commit(repo,body['tree'],body['parents'][0],body['message'])))
        if self.command=='PATCH' and tail.startswith('/git/refs/heads/'):
            assert body['force'] is False
            branch=tail.removeprefix('/git/refs/heads/');before=head(repo,branch)
            if STATE['protected']:return self.send(403,{'message':'Protected branch'})
            if git(repo,'merge-base','--is-ancestor',before,body['sha'],check=False).returncode:
                return self.send(422,{'message':'Not a fast forward'})
            git(repo,'update-ref','refs/heads/'+branch,body['sha'],before);STATE['writes']+=1
            if STATE['lost_ref']:
                STATE['lost_ref']=False;self.connection.close();self.close_connection=True;return
            return self.send(200,{'object':{'sha':body['sha']}})
        return self.send(404,{'message':'Not Found'})


server=ThreadingHTTPServer(('127.0.0.1',0),Handler)
ORIGIN='http://127.0.0.1:'+str(server.server_port)
config=dict(client_id='demo-client',api=ORIGIN+'/api',oauth=ORIGIN+'/login',authorize=ORIGIN+'/demo/authorize',control=ORIGIN+'/demo/control',status=ORIGIN+'/demo/status')
path=ROOT/'provider.json';path.write_text(json.dumps(config));path.chmod(0o600)
print(json.dumps({'ready':True}),flush=True)
server.serve_forever()
