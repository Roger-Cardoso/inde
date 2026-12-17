"""Verify the scoped sources and retained evidence of the local D8 cut."""
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EVIDENCE = ROOT / "docs/validacao/evidencias-p5-retomada-20261210"


def main():
    manifest = json.loads((EVIDENCE / "manifesto.json").read_text())
    if manifest["format"] != "INDE-P5-D8-EVIDENCE-1":
        raise ValueError("Formato de evidência desconhecido")
    checked = 0
    for group in ("sources", "evidence"):
        for name, expected in manifest[group].items():
            path = ROOT / name
            if path.is_symlink() or not path.is_file() or not path.resolve().is_relative_to(ROOT):
                raise ValueError("Arquivo de evidência inválido: " + name)
            if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
                raise ValueError("Hash diferente: " + name)
            checked += 1
    cases = manifest["graphical_cases"]
    if len(cases) != 50 or len(set(cases)) != 50:
        raise ValueError("Os cinquenta casos precisam ser distintos")
    for scenario in ("session", "confirmation", "operations", "preparation"):
        lines = (EVIDENCE / "gtk-final" / (scenario + ".txt")).read_text().splitlines()
        observed = [case for line in lines if line.startswith("INDE-GTK-CHECKPOINT ")
                    for case in json.loads(line.removeprefix("INDE-GTK-CHECKPOINT "))]
        if observed != [case for case in cases if case.startswith(scenario[0].upper())]:
            raise ValueError("Checkpoints incompletos: " + scenario)
    comic = json.loads((EVIDENCE / "comic-resultado.json").read_text())["passed"]
    if len(comic) != 8 or len(set(comic)) != 8:
        raise ValueError("Percurso Comic incompleto")
    print(json.dumps({"format": manifest["format"], "hashes_checked": checked,
                      "graphical_passed": len(cases), "comic_passed": len(comic),
                      "remote_ci_executed": manifest["remote_ci_executed"],
                      "valid": True}))


if __name__ == "__main__":
    main()
