#!/usr/bin/env python3
"""Abre uma cópia utilizável dos Projetos fictícios de autoria cartográfica."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))
from ambiente import native_environment


def main():
    evidence = REPO / "docs/validacao/evidencias-autoria-cartografica-2026-12-03"
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("projeto", choices=("origem", "destino"), nargs="?", default="origem")
    parser.add_argument("--pasta", type=Path, default=evidence / "demo-autoria")
    parser.add_argument("--preparar", action="store_true", help="Prepara as cópias sem abrir janela")
    args = parser.parse_args()
    original = evidence / "demo-pronta"
    work = args.pasta.resolve()
    work.mkdir(parents=True, exist_ok=True)
    copied = []
    for name, target in (("Origem-portatil.inde", "Origem-demo.inde"),
                         ("Destino-portatil.inde", "Destino-demo.inde"),
                         ("Recorte.inde-regiao", "Recorte.inde-regiao"),
                         ("Vale.inde-regiao", "Vale.inde-regiao"),
                         ("Salvador.inde-regiao", "Salvador.inde-regiao")):
        source = original / name
        if not source.is_file():
            raise RuntimeError("Demonstração nativa incompleta: " + str(source))
        destination = work / target
        if not destination.exists():
            shutil.copy2(source, destination)
            copied.append({"arquivo": target, "sha256_inicial": hashlib.sha256(source.read_bytes()).hexdigest()})
    marker = work / "PREPARACAO.json"
    if not marker.exists():
        marker.write_text(json.dumps({"dados": "ficticios", "origem": str(original), "arquivos": copied},
                                    ensure_ascii=False, indent=2) + "\n")
    packet = work / ("Origem-demo.inde" if args.projeto == "origem" else "Destino-demo.inde")
    print("Projeto de demonstração:", packet, flush=True)
    print("Pacotes de região:", work, flush=True)
    if args.preparar:
        return 0
    app = REPO / "build-nativo/inde-especial"
    if not app.is_file():
        raise RuntimeError("Compile o aplicativo nativo antes de abrir a demonstração.")
    env = native_environment(work / "perfil", REPO)
    env.update(XDG_STATE_HOME=str(work / "estado"), XDG_DATA_HOME=str(work / "dados"),
               XDG_CACHE_HOME=str(work / "cache"), GDK_BACKEND="x11", GSK_RENDERER="cairo",
               GTK_USE_PORTAL="0")
    env.setdefault("DISPLAY", ":0")
    return subprocess.run([str(app), str(packet)], env=env, cwd=REPO).returncode


if __name__ == "__main__":
    raise SystemExit(main())
