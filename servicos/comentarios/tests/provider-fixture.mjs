/* Emulator of the Cloudflare control plane, only on loopback. Data plane: real Worker + SQLite. */
import http from 'node:http';
import {DatabaseSync} from 'node:sqlite';
import {createHash,randomUUID,randomBytes} from 'node:crypto';
import {mkdirSync,existsSync,writeFileSync,readFileSync,readdirSync} from 'node:fs';
import {join,resolve} from 'node:path';
const root=resolve(process.argv[2]);if(existsSync(root))throw Error('Use uma pasta nova');mkdirSync(root,{recursive:true,mode:0o700});
const account='1234567890abcdef1234567890abcdef',site='https://farol.inde.invalid';
const databases=new Map(),workers=new Map(),widgets=new Map(),codes=new Map(),tokens=new Set(),refreshes=new Set();
let failure='',calls=[],origin='',accountSubdomain='';
const envelope=result=>({success:true,errors:[],messages:[],result});
const sha=s=>createHash('sha256').update(s).digest('hex');
class D1 {
 constructor(id,name){this.id=id;this.name=name;this.sql=new DatabaseSync(join(root,id+'.sqlite3'));}
 prepare(sql){const db=this;return{values:[],bind(...v){this.values=v;return this;},async first(){return db.sql.prepare(sql).get(...this.values)||null;},async all(){return{results:db.sql.prepare(sql).all(...this.values)};},async run(){return{meta:{changes:db.sql.prepare(sql).run(...this.values).changes}};}};}
 async batch(items){this.sql.exec('BEGIN');try{const r=[];for(const i of items)r.push(await i.run());this.sql.exec('COMMIT');return r;}catch(e){this.sql.exec('ROLLBACK');throw e;}}
 query(q){let results=[];const params=q.params||[];
  if(/^\s*(SELECT)/i.test(q.sql))results=this.sql.prepare(q.sql).all(...params);
  else if(params.length)this.sql.prepare(q.sql).run(...params);else this.sql.exec(q.sql);
  return{success:true,results,meta:{changes:0}};
 }
}
function json(res,status,data){res.writeHead(status,{'Content-Type':'application/json'});res.end(JSON.stringify(data));}
async function listen(server){await new Promise(r=>server.listen(0,'127.0.0.1',r));return 'http://127.0.0.1:'+server.address().port;}
async function body(req){let n=0;const chunks=[];for await(const c of req){n+=c.length;if(n>1000000)throw Error('Body too large');chunks.push(c);}return Buffer.concat(chunks);}
async function serveWorker(name,module,metadata,env){
 let w=workers.get(name);
 if(!w){w={};w.server=http.createServer(async(request,response)=>{try{const bytes=await body(request);const headers=new Headers(request.headers);headers.set('CF-Connecting-IP','203.0.113.50');const answer=await w.worker.fetch(new Request(w.api+request.url,{method:request.method,headers,body:bytes.length?bytes:undefined}),w.env);response.writeHead(answer.status,Object.fromEntries(answer.headers));response.end(Buffer.from(await answer.arrayBuffer()));}catch{json(response,500,{error:'fixture'});}});w.api=await listen(w.server);workers.set(name,w);}
 w.env=env;w.worker=module.createWorker({verify:async t=>t==='local-fixture-token'});w.metadata=metadata;w.version=randomUUID();return w;
}
function dump(db){
 const schema=db.sql.prepare("SELECT name,type,sql FROM sqlite_schema WHERE sql IS NOT NULL AND name NOT LIKE 'sqlite_%' ORDER BY type DESC,name").all();
 let sql='PRAGMA foreign_keys=OFF;\n';
 for(const row of schema.filter(r=>r.type==='table')){
  sql+=row.sql+';\n';
  const quote=v=>v===null?'NULL':typeof v==='number'||typeof v==='bigint'?String(v):"'"+String(v).replaceAll("'","''")+"'";
  for(const item of db.sql.prepare('SELECT * FROM "'+row.name+'"').all())sql+='INSERT INTO "'+row.name+'" VALUES ('+Object.values(item).map(quote).join(',')+');\n';
 }
 for(const row of schema.filter(r=>r.type!=='table'))sql+=row.sql+';\n';return sql;
}
async function control(req,res){const u=new URL(req.url,origin),path=u.pathname;const raw=await body(req);
 if(path==='/demo/authorize'&&req.method==='POST'){
  const auth=new URL(JSON.parse(raw).url);const code=randomUUID();codes.set(code,{challenge:auth.searchParams.get('code_challenge'),redirect:auth.searchParams.get('redirect_uri')});
  const callback=new URL(auth.searchParams.get('redirect_uri'));callback.searchParams.set('state',auth.searchParams.get('state'));callback.searchParams.set('code',code);
  // Invalid state first exercises rejection without disclosing or consuming the real code.
  const bad=new URL(callback);bad.searchParams.set('state','untrusted-state');
  setTimeout(async()=>{try{await fetch(bad);await fetch(callback);}catch{}},100);return json(res,200,{synthetic:true});
 }
 if(path==='/oauth/revoke'){const p=new URLSearchParams(raw.toString());tokens.delete(p.get('token'));refreshes.delete(p.get('token'));return json(res,200,{ok:true});}
 if(path==='/oauth/token'){
  const p=new URLSearchParams(raw.toString());let ok=false;
  if(p.get('grant_type')==='authorization_code'){
   const c=codes.get(p.get('code'));ok=!!c&&c.redirect===p.get('redirect_uri')&&createHash('sha256').update(p.get('code_verifier')||'').digest('base64url')===c.challenge;
   if(ok)codes.delete(p.get('code'));
  }else if(p.get('grant_type')==='refresh_token'){ok=refreshes.delete(p.get('refresh_token'));}
  if(!ok)return json(res,400,{error:'invalid_grant'});
  const access=randomBytes(32).toString('hex'),refresh=randomBytes(32).toString('hex');tokens.add(access);refreshes.add(refresh);
  return json(res,200,{access_token:access,refresh_token:refresh,expires_in:3600,scope:'account-settings.read user-details.read workers-scripts.admin d1.write challenge-widgets.write offline_access',token_type:'Bearer'});
 }
 if(path==='/demo/seed-legacy'){
  const id=randomUUID(),db=new D1(id,'legacy-comments');databases.set(id,db);
  db.sql.exec('CREATE TABLE d1_migrations(id INTEGER PRIMARY KEY AUTOINCREMENT,name TEXT UNIQUE,applied_at TEXT DEFAULT CURRENT_TIMESTAMP)');
  for(const file of readdirSync(new URL('../migrations/',import.meta.url)).filter(f=>f.endsWith('.sql')&&!f.startsWith('0004')).sort()){
   db.sql.exec(readFileSync(new URL('../migrations/'+file,import.meta.url),'utf8'));db.sql.prepare('INSERT INTO d1_migrations(name) VALUES (?)').run(file);
  }
  db.sql.prepare('INSERT INTO comments(id,request_id,thread_id,author,body,status,created_at,updated_at) VALUES (?,?,?,?,?,?,?,?)').run(randomUUID(),randomUUID(),'["literature","legacy",null]','Leitor anterior fictício','Mensagem anterior preservada.','approved',1,1);
  const source=readFileSync(new URL('../../../docs/validacao/evidencias-comentarios-studio-2026-12-03/implantacao/src/worker.mjs',import.meta.url),'utf8');
  const module=await import('data:text/javascript;base64,'+Buffer.from(source).toString('base64'));
  const widget=[...widgets.values()][0];
  const env={DB:db,SITE_ORIGIN:site,ADMIN_TOKEN:randomBytes(32).toString('hex'),IP_HASH_SECRET:randomBytes(32).toString('hex'),TURNSTILE_SECRET_KEY:widget.secret};
  const metadata={compatibility_date:'2026-10-30',bindings:[{name:'DB',type:'d1',database_id:id},{name:'SITE_ORIGIN',type:'plain_text',text:site},...['ADMIN_TOKEN','IP_HASH_SECRET','TURNSTILE_SECRET_KEY'].map(name=>({name,type:'secret_text'}))]};
  await serveWorker('legacy-comments',module,metadata,env);return json(res,200,{ok:true});
 }
 if(path.startsWith('/demo/backup/')){const db=databases.get(path.split('/').at(-1));res.writeHead(200,{'Content-Type':'text/plain'});res.end(dump(db));return;}
 if(path==='/demo/fail'){failure=JSON.parse(raw).stage;return json(res,200,{ok:true});}
 if(path==='/demo/status')return json(res,200,{synthetic:true,databases:databases.size,workers:workers.size,widgets:widgets.size,calls});
 if(!tokens.has((req.headers.authorization||'').replace(/^Bearer /,'')))return json(res,401,{success:false});
 const p=path.replace('/client/v4','');calls.push({method:req.method,path:p});
 if(p==='/accounts')return json(res,200,envelope([{id:account,name:'Conta fictícia — Farol'}]));
 const base='/accounts/'+account;
 if(!p.startsWith(base))return json(res,403,{success:false});
 const tail=p.slice(base.length);let data=raw.length&&req.headers['content-type']?.startsWith('application/json')?JSON.parse(raw):null;
 if(tail==='/workers/subdomain'){if(req.method==='PUT')accountSubdomain=data.subdomain;return json(res,200,envelope({subdomain:accountSubdomain,demo_apis:Object.fromEntries([...workers].map(([name,w])=>[name,w.api]))}));}
 if(tail==='/workers/scripts'&&req.method==='GET')return json(res,200,envelope([...workers].map(([id,w])=>({id,demo_api:w.api}))));
 if(tail==='/d1/database'&&req.method==='GET')return json(res,200,envelope([...databases.values()].filter(d=>!u.searchParams.get('name')||d.name===u.searchParams.get('name')).map(d=>({uuid:d.id,name:d.name}))));
 if(tail==='/d1/database'&&req.method==='POST'){const id=randomUUID();const db=new D1(id,data.name);databases.set(id,db);if(failure==='database_reply_once'){failure='';return json(res,503,{success:false});}return json(res,200,envelope({uuid:id,name:data.name}));}
 const exportMatch=tail.match(/^\/d1\/database\/([^/]+)\/export$/);if(exportMatch)return json(res,200,envelope({status:'complete',result:{signed_url:origin+'/demo/backup/'+exportMatch[1]}}));
 let m=tail.match(/^\/d1\/database\/([^/]+)\/query$/);
 if(m){const db=databases.get(m[1]);if(!db)return json(res,404,{success:false});
  if(data.batch){db.sql.exec('BEGIN');try{const results=data.batch.map(q=>db.query(q));db.sql.exec('COMMIT');return json(res,200,envelope(results));}catch(e){db.sql.exec('ROLLBACK');throw e;}}
  return json(res,200,envelope([db.query(data)]));
 }
 if(tail==='/challenges/widgets'){
  if(req.method==='GET')return json(res,200,envelope([...widgets.values()]));
  const sitekey=randomBytes(12).toString('hex'),w={...data,sitekey,secret:randomBytes(32).toString('hex')};widgets.set(sitekey,w);if(failure==='widget_reply_once'){failure='';return json(res,503,{success:false});}return json(res,200,envelope(w));
 }
 const widgetMatch=tail.match(/^\/challenges\/widgets\/([^/]+)$/);if(widgetMatch)return json(res,200,envelope(widgets.get(widgetMatch[1])));
 m=tail.match(/^\/workers\/scripts\/([a-z0-9-]+)(.*)$/);
 if(m){const[name,suffix]=m.slice(1);let w=workers.get(name);
  if(!suffix&&req.method==='PUT'){
   if(failure==='upload_once'){failure='';return json(res,503,{success:false});}
   const form=await new Request(origin,{method:'POST',headers:{'Content-Type':req.headers['content-type']},body:raw}).formData();
   const metadata=JSON.parse(typeof form.get('metadata')==='string'?form.get('metadata'):await form.get('metadata').text()),source=await form.get('worker.mjs').text();
   const module=await import('data:text/javascript;base64,'+Buffer.from(source).toString('base64'));
   const env={};for(const b of metadata.bindings){if(b.type==='d1')env[b.name]=databases.get(b.database_id);else if(b.type==='inherit')env[b.name]=w?.env[b.name];else env[b.name]=b.text;}
   w=await serveWorker(name,module,metadata,env);w.source_sha256=sha(source);
   return json(res,200,envelope({id:name,deployment_id:w.version}));
  }
  if(!w)return json(res,404,{success:false});
  if(suffix==='/settings')return json(res,200,envelope({compatibility_date:w.metadata.compatibility_date,compatibility_flags:[],bindings:w.metadata.bindings.map(b=>b.type==='secret_text'?{name:b.name,type:b.type}:b)}));
  if(suffix==='/deployments')return json(res,200,envelope({deployments:[{versions:[{version_id:w.version,percentage:100}]}]}));
  if(suffix==='/subdomain'||suffix==='/schedules')return json(res,200,envelope({ok:true}));
 }
 json(res,404,{success:false});
}
const server=http.createServer((req,res)=>control(req,res).catch(error=>{console.error(req.method,new URL(req.url,origin).pathname,error.message);json(res,500,{success:false,errors:[{message:'Fixture error'}]});}));
origin=await listen(server);
const probe=http.createServer();const callbackOrigin=await listen(probe);await new Promise(r=>probe.close(r));
const config={synthetic:true,api:origin+'/client/v4',oauth:origin+'/oauth',client_id:'demo-inde',redirect:callbackOrigin+'/callback',demo_authorize:origin+'/demo/authorize',site_origin:site};
writeFileSync(join(root,'provider.json'),JSON.stringify(config,null,2),{mode:0o600});console.log(JSON.stringify({config:join(root,'provider.json'),synthetic:true}));
process.on('SIGTERM',()=>{for(const w of workers.values())w.server.close();server.close(()=>process.exit(0));});
