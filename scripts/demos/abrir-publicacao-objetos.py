#!/usr/bin/env python3
"""Prepara e abre um Projeto fictício com composição e Site publicável."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time

REPO=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(REPO))
from ambiente import native_environment


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pasta',type=Path,default=REPO/'docs/validacao/evidencias-publicacao-objetos-2026-12-04'/('demo-'+time.strftime('%Y%m%d-%H%M%S')))
    parser.add_argument('--preparar',action='store_true',help='Gera a amostra sem abrir janela')
    args=parser.parse_args()
    root=args.pasta.resolve();root.mkdir(parents=True,exist_ok=False)
    env=native_environment(root/'perfil',REPO)
    env.update(XDG_STATE_HOME=str(root/'estado'),XDG_CACHE_HOME=str(root/'cache'),XDG_DATA_HOME=str(root/'dados'))
    fixture=root/'amostra'
    subprocess.run([str(REPO/'build-nativo/inde_object_publication_tests'),str(fixture)],env=env,check=True)
    project=root/'Farol-objetos.inde'
    subprocess.run([str(REPO/'build-nativo/inde_project_file'),'converter-blocos',str(fixture/'Objetos.inde'),str(project)],env=env,check=True,capture_output=True)
    source=fixture/'catalogo-reaberto.json';site=root/'geracao/site'
    subprocess.run([str(REPO/'build-nativo/inde_web_bridge'),'--gerar-literario',str(source),str(site),str(REPO/'recursos'),hashlib.sha256(source.read_bytes()).hexdigest()],env=env,check=True)
    (root/'DEMONSTRACAO.json').write_text(json.dumps({'dados':'ficticios','projeto':str(project),'site':str(site),'rede_remota':False},ensure_ascii=False,indent=2)+'\n')
    print('Projeto fictício:',project,flush=True)
    print('Site gerado e leitura offline:',site,flush=True)
    if args.preparar:return 0
    env.update(GDK_BACKEND='x11',GSK_RENDERER='cairo',GTK_USE_PORTAL='0')
    env.setdefault('DISPLAY',':0')
    return subprocess.run([str(REPO/'build-nativo/inde-especial'),str(project)],env=env).returncode


if __name__=='__main__':raise SystemExit(main())
