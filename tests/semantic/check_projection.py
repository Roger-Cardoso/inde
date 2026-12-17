"""Editor nativo -> retrato -> HTML semântico, com privacidade e recusas reais."""
import argparse,hashlib,json,subprocess,copy
from pathlib import Path
from html.parser import HTMLParser
REPO=Path(__file__).resolve().parents[2];p=argparse.ArgumentParser(description=__doc__);p.add_argument('output',type=Path);a=p.parse_args();out=a.output.resolve();out.mkdir(parents=True,exist_ok=False)
def run(cmd):
 r=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=120)
 assert r.returncode==0,r.stdout+r.stderr
 return r.stdout
(out/'fixture.log').write_text(run([REPO/'build-nativo/inde_semantic_publication_tests',out/'fixture']))
source=out/'fixture/catalogo.json';bridge=REPO/'build-nativo/inde_web_bridge'
def generate(src,target,accept=True):
 r=subprocess.run([str(bridge),'--gerar-literario',str(src),str(target),str(REPO/'recursos'),hashlib.sha256(src.read_bytes()).hexdigest()],capture_output=True,text=True,timeout=120)
 assert (r.returncode==0)==accept,r.stdout+r.stderr
 if not accept:assert not target.exists()
 return r
r=generate(source,out/'site');(out/'generator.log').write_text(r.stdout+r.stderr);ids=json.loads((out/'fixture/ids.json').read_text());html=next((out/'site').glob('*/writed/*.html')).read_text()
class Tags(HTMLParser):
 def __init__(self,s):super().__init__();self.tags=[];self.feed(s)
 def handle_starttag(self,t,a):self.tags.append((t,dict(a)))
tags=Tags(html).tags
checks=[]
def check(name,value):assert value,name;checks.append(dict(name=name,passed=True))
check('Marcação nativa vira HTML de diálogo com interlocutor, meio, ato e interação',any(a.get('data-speaker')==ids['lia'] and a.get('data-addressee')==ids['caio'] and a.get('data-medium')=='spoken' and a.get('data-speech-act')=='question' for t,a in tags))
check('Pensamento mantém forma e tipo',any(a.get('data-thought-form')=='internal_monologue' and a.get('data-thought-type')=='reflection' for t,a in tags))
check('Descrição e ocorrência mantêm o lugar selecionado',any(a.get('data-target')==ids['farol'] for t,a in tags))
check('Documento, perspectivas locais e focalização externa são representados',sum('data-pov-type' in a for t,a in tags)>=5 and any(a.get('data-focalization')=='external' for t,a in tags))
check('Resposta, referência e retomada apontam para as identidades públicas',any(a.get('data-response-to')==ids['question'] for t,a in tags) and any(a.get('data-reference')==ids['question'] and a.get('data-callback')==ids['answer'] for t,a in tags))
check('Sobreposição preserva texto e IDs HTML únicos',len([a['id'] for t,a in tags if 'id'in a])==len(set(a['id'] for t,a in tags if 'id'in a)))
check('Notas editoriais, pistas e planejamento não chegam ao site',all(b'SEGREDO-' not in f.read_bytes() and b'foreshadowing' not in f.read_bytes() for f in (out/'site').rglob('*') if f.is_file()))
meta=json.loads(next((out/'site').glob('*/dados/info-obra.json')).read_text());check('Personagens e lugar são publicados com tipos distintos',len(meta['personagens'])==2 and len(meta['entidades'])==3 and any(e['type']=='location' for e in meta['entidades']))
payload=json.loads(source.read_text());documents=[d for item in payload['editions'] for unit in item['snapshot']['units'] for d in unit['documents']]
sections=[s for d in documents for s in d['semantics']['annotations'] if s['type']=='inde.author.narrative-section']
check('Fixture inclui seções autorais ativas, vazias e retiradas, todas privadas',len(sections)==3 and sum(s['status']=='archived' for s in sections)==1 and any(a['start']==a['end'] for d in documents for a in d['anchors'] if a['id'] in {s['anchor'] for s in sections}))
check('Divisões semânticas não alteram a contagem de palavras',meta['total_palavras']==len(documents[0]['text'].split()))
for name,mutate in [('entidade-ausente',lambda v:v['editions'][0]['snapshot'].update(entities=[])),('ancora-ambigua',lambda v:v['editions'][0]['snapshot']['units'][0]['documents'][0]['semantics']['anchors'][0].update(state='ambiguous')),('tipo-desconhecido',lambda v:v['editions'][0]['snapshot']['units'][0]['documents'][0]['semantics']['annotations'][1].update(type='inde.semantic.unknown'))]:
 bad=copy.deepcopy(payload);mutate(bad);src=out/(name+'.json');src.write_text(json.dumps(bad));generate(src,out/name/'site',False);check('Recusa sem saída parcial: '+name,True)
generate(out/'fixture/reaberto.json',out/'reaberto/site');check('Salvar e reabrir preserva a projeção semântica',next((out/'reaberto/site').glob('*/writed/*.html')).read_text()==html)
import sys;sys.path.insert(0,str(REPO));import publicacao
publicacao.build_native_edition(source,out/'compat/site');check('Entrada compatível também usa a tradução semântica atual',next((out/'compat/site').glob('*/writed/*.html')).read_text()==html)
(out/'resultado-modelo.json').write_text(json.dumps(dict(passed=True,checks=checks),ensure_ascii=False,indent=2)+'\n');print(len(checks),'verificações passaram')
