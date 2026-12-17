"""Version 2 annotations translate without exporting private naming metadata."""
import argparse,copy,hashlib,json,subprocess,sys,uuid
from pathlib import Path
REPO=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('output',type=Path);args=p.parse_args()
root=args.output.resolve();root.mkdir(parents=True,exist_ok=False)
subprocess.run([sys.executable,str(REPO/'tests/semantic/check_projection.py'),str(root/'baseline')],check=True)
payload=json.loads((root/'baseline/fixture/catalogo.json').read_text())
doc=payload['editions'][0]['snapshot']['units'][0]['documents'][0]
question=next(a for a in doc['semantics']['annotations'] if a['type']=='inde.semantic.dialogue')
question['version']=2
entity=question['fields']['speaker']['values'][0];alias=str(uuid.uuid4())
question['fields']['display-names']={'kind':'text','values':[json.dumps({'field':'speaker','entity':entity,'alias':alias,'label':'SEGREDO-NOME-ESCOLHIDO'},ensure_ascii=False)]}
question['fields']['acts']['values'].append('clarification')
description=next(a for a in doc['semantics']['annotations'] if a['type']=='inde.semantic.description')
description['version']=2;description['fields']['aspects']['values'].append('sound')
checks=[]
def generate(value,name,accepted):
 source=root/(name+'.json');source.write_text(json.dumps(value,ensure_ascii=False))
 target=root/name/'site'
 result=subprocess.run([str(REPO/'build-nativo/inde_web_bridge'),'--gerar-literario',str(source),str(target),str(REPO/'recursos'),hashlib.sha256(source.read_bytes()).hexdigest()],capture_output=True,text=True,timeout=120)
 (root/(name+'.log')).write_text(result.stdout+result.stderr)
 assert (result.returncode==0)==accepted,result.stdout+result.stderr
 if not accepted:assert not target.exists(),name
 return target
site=generate(payload,'nomes-v2',True)
html=next(site.glob('*/writed/*.html')).read_text()
assert 'clarification' in html and 'sound' in html
checks.append('Subtipos v2 mantêm tradução semântica')
assert all(alias.encode() not in f.read_bytes() and b'SEGREDO-NOME-' not in f.read_bytes() and b'display-names' not in f.read_bytes() for f in site.rglob('*') if f.is_file())
checks.append('Nome de apresentação e identidade do pseudônimo ficam fora do HTML público')
for name,change in [
 ('metadado-na-versao-antiga',lambda q:q.update(version=1)),
 ('versao-futura',lambda q:q.update(version=99)),
 ('identidade-incompativel',lambda q:q['fields']['display-names'].update(values=[json.dumps({'field':'speaker','entity':str(uuid.uuid4()),'alias':alias,'label':'Outro'})])),
 ('subtipo-desconhecido',lambda q:q['fields']['acts'].update(values=['invented-new-act']))
]:
 bad=copy.deepcopy(payload);q=next(a for a in bad['editions'][0]['snapshot']['units'][0]['documents'][0]['semantics']['annotations'] if a['type']=='inde.semantic.dialogue')
 change(q);generate(bad,name,False);checks.append('Recusa sem saída parcial: '+name)
(root/'resultado.json').write_text(json.dumps({'passed':checks,'baseline_checks':15},ensure_ascii=False,indent=2)+'\n')
print(len(checks),'verificações novas e 15 de regressão passaram')
