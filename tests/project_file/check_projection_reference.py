"""Run original V24 model methods and compare its sopa export through the native codec."""
import argparse,json,subprocess
from pathlib import Path
REPO=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('original_html',type=Path);p.add_argument('output',type=Path)
a=p.parse_args();root=a.output.resolve();root.mkdir(parents=True,exist_ok=False)
subprocess.run(['node',str(Path(__file__).with_suffix('.mjs')),str(a.original_html.resolve()),'-',str(root)],check=True)
subprocess.run([str(REPO/'build-nativo/inde_visual_planning_tests'),'--roundtrip',str(root/'exportado-pelo-html-original.sopa'),str(root/'roundtrip-nativo.sopa')],check=True)
result=json.loads(''.join(chr(ord(c)-5000) for c in (root/'roundtrip-nativo.sopa').read_text()))
assert result==json.loads((root/'state-original.json').read_text())
report=json.loads((root/'resultado.json').read_text());report['native_roundtrip_executed']=True
(root/'resultado.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
print('PASS original V24 methods and native round-trip')
