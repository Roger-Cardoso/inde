#!/usr/bin/env python3
"""Conferência obrigatória das bases reais incluídas nos recursos do INDE."""
import argparse,hashlib,json
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__);p.add_argument('resources',type=Path);p.add_argument('--completo',action='store_true');p.add_argument('--relatorio',type=Path);a=p.parse_args();root=a.resources.resolve();c=json.loads((root/'catalogo.json').read_text());records=[]
assert c['format']=='inde.local-cartographic-references.v1' and len(c['packages'])==6
for package in c['packages']:
 base=root/'mapas'/package['id'];manifest=base/'SHA256SUMS.json';assert hashlib.sha256(manifest.read_bytes()).hexdigest()==package['manifest_sha256'],package['id'];checks=json.loads(manifest.read_text());count=total=0
 for name,digest in checks.items():
  if not name.startswith('dist/'):continue
  path=base/name;assert path.is_file() and not path.is_symlink(),str(path)
  if a.completo:assert hashlib.sha256(path.read_bytes()).hexdigest()==digest,str(path)
  count+=1;total+=path.stat().st_size
 assert count and (base/'LICENSE').is_file(),package['id'];records.append(dict(id=package['id'],files=count,bytes=total))
result=dict(passed=True,internal_required=True,complete_hash_check=a.completo,packages=records,files=sum(r['files'] for r in records),bytes=sum(r['bytes'] for r in records))
if a.relatorio:a.relatorio.write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result))
