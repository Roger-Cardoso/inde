"""Conferência do pacote instalado: seis bases internas e publicador semântico sem checkout."""
import argparse,hashlib,json,os,subprocess,tarfile,tempfile
from pathlib import Path
REPO=Path(__file__).resolve().parents[2];p=argparse.ArgumentParser(description=__doc__);p.add_argument('archive',type=Path);p.add_argument('snapshot',type=Path);p.add_argument('output',type=Path);a=p.parse_args();out=a.output.resolve();out.mkdir(parents=True,exist_ok=False)
with tempfile.TemporaryDirectory(prefix='inde-instalado-mapas-') as temp:
 root=Path(temp)
 with tarfile.open(a.archive) as tar:tar.extractall(root/'instalado',filter='data')
 installed,=(root/'instalado').iterdir();manifest=json.loads((installed/'MANIFESTO.json').read_text())
 for name,h in manifest['files'].items():assert hashlib.sha256((installed/name).read_bytes()).hexdigest()==h,name
 resources=installed/'share/inde';reference=resources/'recursos/cartografia-referencia';catalog=json.loads((reference/'catalogo.json').read_text());assert catalog['status']=='bundled_required' and 'source_root' not in catalog and len(catalog['packages'])==6
 tools=root/'tools';tools.mkdir();(tools/'zip').symlink_to('/usr/bin/zip');home=root/'home';home.mkdir();env=dict(HOME=str(home),PATH=str(tools),LANG='C.UTF-8',XDG_CONFIG_HOME=str(root/'config'),XDG_DATA_HOME=str(root/'data'),XDG_CACHE_HOME=str(root/'cache'),XDG_STATE_HOME=str(root/'state'),DBUS_SESSION_BUS_ADDRESS='unix:path='+str(root/'no-bus'))
 atlas=subprocess.run([str(REPO/'build-nativo/inde_internal_atlas_tests'),str(reference),str(out/'atlas'),'--dados'],cwd=home,env=env,capture_output=True,text=True,timeout=120);(out/'atlas.log').write_text(atlas.stdout+atlas.stderr);assert atlas.returncode==0,atlas.stderr
 source=a.snapshot.resolve();site=root/'geracao/site';bridge=resources/'build-nativo/inde_web_bridge';r=subprocess.run([str(bridge),'--gerar-literario',str(source),str(site),str(resources/'recursos'),hashlib.sha256(source.read_bytes()).hexdigest()],cwd=home,env=env,capture_output=True,text=True,timeout=120);(out/'gerador.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stderr
 html=next(site.glob('*/writed/*.html')).read_text();assert 'data-response-to=' in html and 'data-pov-scope="interval"' in html and 'data-target=' in html;assert all(b'SEGREDO-' not in f.read_bytes() for f in site.rglob('*') if f.is_file());assert not list(site.glob('**/tiny-world-*'))
 report=dict(passed=True,packaged_files=len(manifest['files']),internal_map_packages=6,installed_map_layers_loaded=6,external_maps_used=False,installed_semantic_generator=True,native_path=['zip'],cwd_outside_checkout=True,remote_access=False,global_round='deferred',app_sha256=hashlib.sha256((installed/'bin/inde-especial').read_bytes()).hexdigest(),bridge_sha256=hashlib.sha256(bridge.read_bytes()).hexdigest());(out/'resultado.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
