"""Native INDE OAuth probe with an isolated profile and the desktop browser environment."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

REPO=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(REPO))
from ambiente import native_environment

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('output',type=Path)
parser.add_argument('--inspect',action='store_true')
parser.add_argument('--repository')
args=parser.parse_args();root=args.output.resolve();root.mkdir(parents=True,exist_ok=True)
env=native_environment(root/'perfil',REPO)
env.pop('INDE_GITHUB_DEMO_CONFIG',None)
env.pop('INDE_SERVICES_DEMO_CONFIG',None)
if args.repository:env['INDE_GITHUB_PROBE_REPOSITORY']=args.repository
with (root/('inspect.log' if args.inspect else 'login.log')).open('w') as log:
    result=subprocess.run([str(REPO/'build-nativo/inde_github_probe'),
                           'repository' if args.repository else 'account' if args.inspect else 'login',str(REPO),
                           str(root/('repository.json' if args.repository else 'account.json'))],
                          env=env,cwd=REPO,stdout=log,stderr=log)
raise SystemExit(result.returncode)
