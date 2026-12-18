"""Extra diagnostics after a fatal GTK startup; never changes the failing gate."""
import os
from pathlib import Path
import signal
import subprocess


def collect_startup_diagnostics(executable, packet, environment, root):
    root = Path(root)
    env = dict(environment)
    env.pop('G_DEBUG', None) # Diagnostic retry only; the actual test stays fatal.
    try:
        with (root / 'startup-diagnostic.log').open('w') as log:
            app = subprocess.Popen([str(executable), '--arquivo-usabilidade', str(packet),
                                    str(root / 'startup-diagnostic.json')], env=env,
                                   stdout=log, stderr=log, start_new_session=True)
            try:
                app.wait(timeout=8)
            except subprocess.TimeoutExpired:
                os.killpg(app.pid, signal.SIGTERM)
                try:
                    app.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    os.killpg(app.pid, signal.SIGKILL)
                    app.wait(timeout=3)
    except (OSError, subprocess.SubprocessError) as error:
        (root / 'startup-diagnostic-error.log').write_text(str(error))
