#!/usr/bin/env python3
"""Abre uma cópia fictícia para experimentar Dinâmica, planejamento e externos."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))
from ambiente import native_environment


def main():
    evidence = REPO / "docs/validacao/evidencias-dinamica-vinculos-2026-12-03"
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pasta", type=Path, default=evidence / "demo-uso")
    parser.add_argument("--preparar", action="store_true")
    args = parser.parse_args()
    work = args.pasta.resolve()
    work.mkdir(parents=True, exist_ok=True)
    packet = work / "Catalogo-demo.inde"
    if not packet.exists():
        shutil.copy2(evidence / "demo-pronta/Catalogo-portatil.inde", packet)
    print("Projeto fictício:", packet, flush=True)
    if args.preparar:
        return 0
    env = native_environment(work / "perfil", REPO)
    env.update(XDG_STATE_HOME=str(work / "estado"), XDG_DATA_HOME=str(work / "dados"),
               XDG_CACHE_HOME=str(work / "cache"), GDK_BACKEND="x11", GSK_RENDERER="cairo",
               GTK_USE_PORTAL="0")
    env.setdefault("DISPLAY", ":0")
    return subprocess.run([str(REPO / "build-nativo/inde-especial"), str(packet)], cwd=REPO, env=env).returncode


if __name__ == "__main__":
    raise SystemExit(main())
