"""Conferência do publicador misto extraído, fora do checkout e sem ferramentas de desenvolvimento."""
import argparse,hashlib,json,os,subprocess,tarfile,tempfile
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__);p.add_argument('archive',type=Path);p.add_argument('snapshot',type=Path);p.add_argument('output',type=Path);a=p.parse_args();out=a.output.resolve();out.mkdir(parents=True,exist_ok=False)
with tempfile.TemporaryDirectory(prefix='inde-misto-instalado-') as temporary:
 root=Path(temporary)
 with tarfile.open(a.archive) as tar:tar.extractall(root/'extraído',filter='data')
 installed,=(root/'extraído').iterdir();manifest=json.loads((installed/'MANIFESTO.json').read_text())
 for name,h in manifest['files'].items():assert hashlib.sha256((installed/name).read_bytes()).hexdigest()==h,name
 tools=root/'tools';tools.mkdir();(tools/'zip').symlink_to('/usr/bin/zip');home=root/'home';home.mkdir();env=dict(HOME=str(home),PATH=str(tools),LANG='C.UTF-8',XDG_CONFIG_HOME=str(root/'config'),XDG_CACHE_HOME=str(root/'cache'),XDG_STATE_HOME=str(root/'state'),DBUS_SESSION_BUS_ADDRESS='unix:path='+str(root/'no-bus'))
 bridge=installed/'share/inde/build-nativo/inde_web_bridge';resources=installed/'share/inde/recursos';source=a.snapshot.resolve();site=root/'output/site';r=subprocess.run([str(bridge),'--gerar-literario',str(source),str(site),str(resources),hashlib.sha256(source.read_bytes()).hexdigest()],env=env,cwd=home,capture_output=True,text=True,timeout=120);(out/'gerador.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stderr
 catalog=json.loads((site/'catalogo.json').read_text());assert len(catalog)==1 and catalog[0]['formatos']==['novel','comic'];assert (site/'uma-luz/capitulo-1/index.html').is_file();assert (site/'uma-luz/comic/uma-luz-em-quadros/index.html').is_file();assert list(site.glob('uma-luz/comic/*/assets/*.ttf'));assert all(b'SEGREDO-' not in f.read_bytes() for f in site.rglob('*') if f.is_file())
 report=dict(passed=True,packaged_files=len(manifest['files']),installed_mixed_publisher=True,novel=True,comic=True,embedded_font=True,native_path=['zip'],cwd_outside_checkout=True,private_home=True,remote_access=False,global_round='deferred',bridge_sha256=hashlib.sha256(bridge.read_bytes()).hexdigest(),app_sha256=hashlib.sha256((installed/'bin/inde-especial').read_bytes()).hexdigest());(out/'resultado.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
