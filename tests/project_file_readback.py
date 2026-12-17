"""Read confirmed single-file projects into NEW test-only inspection folders."""
from pathlib import Path
import subprocess

BASE = Path(__file__).resolve().parents[1]


def confirmed_project(root, env):
    packet = root / 'Teste.inde'
    if packet.is_dir():  # Explicit historical binaries used as timing baselines.
        return packet
    target = root / 'Confirmado.inde'
    subprocess.run([str(BASE/'build-nativo/inde_project_file'), 'reabrir',
                    str(packet), str(target)], env=env, check=True,
                   capture_output=True, text=True, timeout=60)
    return target
