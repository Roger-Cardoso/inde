"""Run the extracted native composite publisher without a checkout working directory."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tarfile
import tempfile

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('archive',type=Path)
parser.add_argument('snapshot',type=Path)
parser.add_argument('output',type=Path)
args=parser.parse_args()
archive=args.archive.resolve();source=args.snapshot.resolve();output=args.output.resolve()
output.mkdir(parents=True,exist_ok=False)
with tempfile.TemporaryDirectory(prefix='inde-publicador-instalado-') as temporary:
    root=Path(temporary)
    with tarfile.open(archive) as bundle:
        bundle.extractall(root/'extraído com espaços',filter='data')
    installed,=(root/'extraído com espaços').iterdir()
    manifest=json.loads((installed/'MANIFESTO.json').read_text())
    for name,digest in manifest['files'].items():
        assert hashlib.sha256((installed/name).read_bytes()).hexdigest()==digest,name
    tools=root/'tools';tools.mkdir();(tools/'zip').symlink_to('/usr/bin/zip')
    resources=installed/'share/inde';target=root/'geração/site'
    home=root/'home';home.mkdir()
    env=dict(HOME=str(home),PATH=str(tools),LANG='C.UTF-8',XDG_CONFIG_HOME=str(root/'config'),
             XDG_STATE_HOME=str(root/'state'),XDG_CACHE_HOME=str(root/'cache'),
             INDE_PUBLICACAO_RECURSOS=str(resources),DBUS_SESSION_BUS_ADDRESS='unix:path='+str(root/'no-bus'))
    result=subprocess.run([str(resources/'build-nativo/inde_web_bridge'),'--gerar-literario',str(source),
                           str(target),str(resources/'recursos'),hashlib.sha256(source.read_bytes()).hexdigest()],
                          env=env,cwd=home,capture_output=True,text=True,timeout=60)
    (output/'gerador.log').write_text(result.stdout+result.stderr)
    assert result.returncode==0,result.stderr
    chapter,=target.glob('*/writed/*.html')
    html=chapter.read_text()
    assert '<table ' in html and 'data-object-kind="equation"' in html
    assert 'Distância: 42 milhas.' in html and 'data:image/png;base64,' in html
    assert 'SEGREDO-' not in html
    assert (resources/'math/.clatexmath-res_root').is_file()
    report=dict(passed=True,packaged_files=len(manifest['files']),native_child_path=['zip'],
                working_directory_outside_checkout=True,private_home=True,display_used=False,
                remote_access=False,objects_generated=True,installed_math_resources=True,
                global_round='deferred')
    (output/'resultado.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report))
