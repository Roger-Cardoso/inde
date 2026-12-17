"""Run the narrow graphical demo on an already isolated X11 display."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import time

REPO=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('output',type=Path);a=p.parse_args()
output=a.output.resolve();output.parent.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(prefix='inde-services-gtk-') as tmp:
    private=Path(tmp)
    with (output.parent/(output.name+'-provider.log')).open('w') as log:
        provider=subprocess.Popen(['node',str(REPO/'servicos/comentarios/tests/provider-fixture.mjs'),str(private/'provider')],stdout=log,stderr=log)
    with (output.parent/(output.name+'-wm.log')).open('w') as log:
        wm=subprocess.Popen(['xfwm4','--replace','--compositor=off'],stdout=log,stderr=log)
    try:
        config=private/'provider/provider.json'
        for _ in range(100):
            if config.exists():break
            time.sleep(.1)
        time.sleep(.5)
        result=subprocess.run(['python3',str(REPO/'tests/project_file/check_service_manager.py'),str(output),'--provider',str(config)],timeout=180)
        raise SystemExit(result.returncode)
    finally:
        for process in (provider,wm):
            process.terminate()
            try:process.wait(timeout=10)
            except subprocess.TimeoutExpired:process.kill();process.wait()
