/* Explicit loopback-only demo: real Worker + SQLite. Turnstile is stubbed only here. */
import http from 'node:http';
import {DatabaseSync} from 'node:sqlite';
import {readFileSync,writeFileSync,readdirSync,mkdirSync,existsSync} from 'node:fs';
import {resolve,join} from 'node:path';
import {createWorker} from '../src/worker.mjs';
const root=resolve(process.argv[2]);if(existsSync(root))throw Error('Use uma pasta nova');mkdirSync(root,{recursive:true});
class D1 {
 constructor(){this.sql=new DatabaseSync(join(root,'comments.sqlite3'));for(const f of readdirSync(new URL('../migrations/',import.meta.url)).filter(f=>f.endsWith('.sql')).sort())this.sql.exec(readFileSync(new URL('../migrations/'+f,import.meta.url),'utf8'));}
 prepare(sql){const db=this;return{values:[],bind(...values){this.values=values;return this;},async first(){return db.sql.prepare(sql).get(...this.values)||null;},async all(){return{results:db.sql.prepare(sql).all(...this.values)};},async run(){return{meta:{changes:db.sql.prepare(sql).run(...this.values).changes}};}};}
 async batch(items){this.sql.exec('BEGIN');try{const out=[];for(const i of items)out.push(await i.run());this.sql.exec('COMMIT');return out;}catch(e){this.sql.exec('ROLLBACK');throw e;}}
}
const site='https://demo.inde.invalid',token=crypto.randomUUID()+crypto.randomUUID(),db=new D1();
const env={DB:db,SITE_ORIGIN:site,ADMIN_TOKEN:token,IP_HASH_SECRET:crypto.randomUUID(),TURNSTILE_SECRET_KEY:'local-fixture-only'};
const worker=createWorker({verify:async t=>t==='local-fixture-token'});
const thread=JSON.stringify(['literature','demo-comments','capitulo-1']);
async function request(path,method='GET',data,admin=false){return worker.fetch(new Request('http://127.0.0.1'+path,{method,headers:{Origin:site,'Content-Type':'application/json','CF-Connecting-IP':'203.0.113.50',...(admin?{Authorization:'Bearer '+token}:{})},body:data?JSON.stringify(data):undefined}),env);}
const generation=crypto.randomUUID();await request('/v1/admin/threads','POST',{generation,threads:[{id:thread,title:'O farol — capítulo fictício',url:site+'/farol/',comments_enabled:true,reactions_enabled:false}]},true);await request('/v1/admin/threads/commit','POST',{generation,total:1},true);
for(const [author,body] of [['Leitora fictícia','Gostei da chegada ao farol.'],['Outro leitor fictício','A descoberta da chave pode ser spoiler.']])await request('/v1/comments','POST',{thread,author,body,request_id:crypto.randomUUID(),turnstile_token:'local-fixture-token'});
const server=http.createServer(async(req,res)=>{
 try{
  const chunks=[];let length=0;for await(const chunk of req){length+=chunk.length;if(length>16384){res.writeHead(413);res.end();return;}chunks.push(chunk);}
  const headers=new Headers(req.headers);headers.set('CF-Connecting-IP','203.0.113.51');
  const response=await worker.fetch(new Request('http://127.0.0.1'+req.url,{method:req.method,headers,body:chunks.length?Buffer.concat(chunks):undefined}),env);
  res.writeHead(response.status,Object.fromEntries(response.headers));res.end(Buffer.from(await response.arrayBuffer()));
 }catch{res.writeHead(500);res.end('Fixture indisponível');}
});
server.listen(0,'127.0.0.1',()=>{
 const api='http://127.0.0.1:'+server.address().port;
 const credential=join(root,'credencial.json');writeFileSync(credential,JSON.stringify({api_url:api,site_origin:site,admin_token:token}),{mode:0o600});
 writeFileSync(join(root,'fixture.json'),JSON.stringify({api_url:api,site_origin:site,credential,thread,synthetic:true,turnstile:'local stub only'},null,2));
 console.log(JSON.stringify({fixture:join(root,'fixture.json'),api_url:api,synthetic:true}));
});
process.on('SIGTERM',()=>server.close(()=>process.exit(0)));
