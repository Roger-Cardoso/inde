#!/usr/bin/env python3
"""50 checks: 15 live model checks, 20 package checks and 15 browser flows."""
import argparse,base64,copy,hashlib,json,os,subprocess,sys
from pathlib import Path
from zipfile import ZipFile
REPO=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('output',type=Path);p.add_argument('--browser-only',action='store_true');args=p.parse_args();root=args.output.resolve();root.mkdir(parents=True,exist_ok=True)
fixture=root/'fixture';bridge=REPO/'build-nativo/inde_web_bridge';results=[]
def read(p):return json.loads(p.read_text())
def write(p,v):p.parent.mkdir(parents=True,exist_ok=True);p.write_text(json.dumps(v,ensure_ascii=False,indent=2)+'\n')
def run(command):
 r=subprocess.run(list(map(str,command)),capture_output=True,text=True,timeout=120)
 if r.returncode:raise AssertionError(r.stdout+r.stderr)
 return r
if not args.browser_only:
 r=run([REPO/'build-nativo/inde_site_publication_tests',fixture]);(root/'native.log').write_text(r.stdout+r.stderr);results=read(fixture/'native-results.json')
 payloads={n:read(fixture/(n+'.json')) for n in ['curto','misto','somente-comic','separadas','vazio','reaberto']};generated={}
 def generate(name,payload=None,accept=True,expected=None):
  source=root/'snapshots'/(name+'.json');write(source,payload or payloads[name]);target=root/'generated'/name/'site';digest=hashlib.sha256(source.read_bytes()).hexdigest()
  r=subprocess.run([str(bridge),'--gerar-literario',str(source),str(target),str(REPO/'recursos'),expected or digest],capture_output=True,text=True,timeout=60)
  (source.parent/(name+'.log')).write_text(r.stdout+r.stderr)
  assert (r.returncode==0)==accept,(name,r.stderr)
  if not accept:assert not target.exists(),name
  if accept:generated[name]=target
  return target
 def case(number,label,fn):
  try:fn();item=dict(id=f'G{number:02}',name=label,passed=True)
  except Exception as error:item=dict(id=f'G{number:02}',name=label,passed=False,error=str(error))
  results.append(item);write(root/'package-results.json',results);print(item,flush=True)
 def expect(value,message='Condição não satisfeita'):assert value,message
 def catalog(n):return read(generated[n]/'catalogo.json')
 def metadata(n):o=catalog(n)[0];return read(generated[n]/o['slug']/'dados/info-obra.json')
 def g1():generate('curto');expect(catalog('curto')[0]['total_capitulos']==1 and catalog('curto')[0]['total_palavras']==3)
 case(1,'Uma Obra, uma unidade e três palavras geram capítulo público',g1)
 case(2,'Base HTML e links preservam /Literature com maiúscula',lambda:expect('<base href="/Literature/obra-' in (generated['curto']/'uma-luz/index.html').read_text()))
 case(3,'Fragmento do capítulo contém o texto curto integral',lambda:expect('A luz voltou.' in next(generated['curto'].glob('*/writed/*.html')).read_text()))
 def g4():generate('misto');expect(len(catalog('misto'))==1 and catalog('misto')[0]['formatos']==['novel','comic'])
 case(4,'Novel e comic da mesma Obra geram um único cartão',g4)
 case(5,'Comic tem leitor, transcrição e recursos próprios',lambda:expect(all((generated['misto']/'uma-luz/comic/uma-luz-em-quadros'/f).is_file() for f in ['index.html','texto.html','reader.js','reader.css'])))
 def g6():generate('somente-comic');o=catalog('somente-comic')[0];expect(o['formatos']==['comic'] and o['total_capitulos']==0 and not (generated['somente-comic']/o['slug']/'offline.html').exists())
 case(6,'Obra somente comic dispensa capítulos e download de novel',g6)
 def g7():generate('separadas');expect(len(catalog('separadas'))==2 and catalog('separadas')[1]['formatos']==['comic'])
 case(7,'Obras distintas convivem no catálogo sem misturar identidades',g7)
 def g8():generate('vazio');expect(catalog('vazio')==[] and not list(generated['vazio'].glob('*/writed')))
 case(8,'Catálogo vazio respeita seleção vazia e preserva biblioteca',g8)
 def github(custom=False):
  v=copy.deepcopy(payloads['misto']);v['site'].update(destination='github',repository='Autoria/Literature',origin='https://biblioteca.example' if custom else 'https://autoria.github.io',base_path='' if custom else '/Literature');return v
 def g9():
  generate('dominio-proprio',github(True));t=generated['dominio-proprio'];expect((t/'CNAME').read_text()=='biblioteca.example\n' and read(t/'catalogo.json')[0]['url_publica']=='/uma-luz/' and '<base href="/obra-' in (t/'uma-luz/index.html').read_text())
 case(9,'Domínio próprio gera raiz, canonical e CNAME coerentes',g9)
 def g10():
  generate('pages',github());t=generated['pages'];expect((t/'.literature-publicacao.json').is_file() and (t.parent/'github-destino.json').is_file() and (t/'CNAME').read_text()=='')
 case(10,'Pages padrão inclui manifesto e destino para revisão de envio',g10)
 def reject_bad(name,mutate,expected=None):
  v=copy.deepcopy(payloads['misto']);mutate(v);generate(name,v,False,expected)
 case(11,'Domínio próprio com /biblioteca é recusado antes da saída',lambda:reject_bad('erro-base',lambda v:v['site'].update(destination='github',repository='Autoria/Literature',origin='https://biblioteca.example',base_path='/biblioteca')))
 case(12,'Caminho de repositório com caixa errada é recusado',lambda:reject_bad('erro-caixa',lambda v:v['site'].update(destination='github',repository='Autoria/Literature',origin='https://autoria.github.io',base_path='/literature')))
 case(13,'Hash diferente impede gerar retrato adulterado',lambda:generate('erro-hash',payloads['misto'],False,'0'*64))
 case(14,'Imagem inexistente no comic é recusada sem pacote parcial',lambda:reject_bad('erro-arte',lambda v:v['comics'][0]['book']['panels'][0].update(image='ausente')))
 def duplicate(v):v['comics'].append(copy.deepcopy(v['comics'][0]));v['site']['comics'].append(v['site']['comics'][0])
 case(15,'Comic duplicado é recusado no retrato',lambda:reject_bad('erro-duplicado',duplicate))
 case(16,'Comic que aponta para outra Obra é recusado',lambda:reject_bad('erro-vinculo',lambda v:v['comics'][0]['work'].update(id='outra-obra')))
 def collision(v):v['editions'].append(copy.deepcopy(v['editions'][0]));v['site']['catalog'].append(v['site']['catalog'][0])
 case(17,'Edição repetida não sobrescreve arquivos públicos',lambda:reject_bad('erro-edicao',collision))
 def g18():
  t=generated['misto'];actual={str(f.relative_to(t)):f.read_bytes() for f in t.rglob('*') if f.is_file()};expect(all(b'SEGREDO-' not in b for b in actual.values()))
  with ZipFile(t.parent/'site-publico.zip') as z:expect(set(z.namelist())==set(actual));expect(all(z.read(n)==b for n,b in actual.items()))
  receipt=read(t/'inde-publicacao.json');expect(all(hashlib.sha256(actual[n]).hexdigest()==h for n,h in receipt['arquivos'].items()))
 case(18,'ZIP e hashes correspondem à saída sem dados privados',g18)
 def g19():generate('reaberto');expect(catalog('reaberto')[0]['comics'][0]['id']==catalog('misto')[0]['comics'][0]['id'])
 case(19,'Retrato após reabertura conserva identidade pública do comic',g19)
 def g20():
  cli=REPO/'build-nativo/inde_project_file';single=root/'Biblioteca transportada.inde';opened=root/'Reaberta.inde';run([cli,'converter-blocos',fixture/'Biblioteca.inde',single]);run([cli,'reabrir',single,opened]);target=root/'transportado.json';run([REPO/'build-nativo/inde_site_publication_tests','--reabrir',opened,target]);generate('transportado',read(target));expect(catalog('transportado')[0]['comics']==catalog('misto')[0]['comics'])
 case(20,'Arquivo único .inde transporta seleção mista e comic',g20)
 write(root/'package-results.json',results)
 if any(not x['passed'] for x in results):raise SystemExit(1)
else:
 results=read(root/'package-results.json');r=run(['node',REPO/'tests/site/browser_flows.mjs',root]);(root/'browser.log').write_text(r.stdout+r.stderr);results+=read(root/'browser-results.json');assert len(results)==50,len(results)
 write(root/'resultado-50.json',dict(passed=all(x['passed'] for x in results),total=len(results),synthetic=True,remote_writes=False,global_round='deferred',checks=results));print(f"{sum(x['passed'] for x in results)}/50 passaram")
 if any(not x['passed'] for x in results):raise SystemExit(1)
