"""Compare ELF payloads after CMake's legitimate install-time RPATH removal."""
import hashlib
from pathlib import Path
import shutil
import subprocess
import tempfile


def same_installed_elf(source, installed, workspace):
    # Normalize temporary copies only: never modify either real executable.
    with tempfile.TemporaryDirectory(prefix='elf-identity-', dir=workspace) as folder:
        root = Path(folder)
        script = root / 'remove-rpath.cmake'
        script.write_text('file(RPATH_REMOVE FILE "${INDE_ELF_PATH}")\n')
        digests = []
        for number, original in enumerate((source, installed)):
            copy = root / str(number)
            shutil.copyfile(original, copy)
            subprocess.run(['cmake', '-DINDE_ELF_PATH=' + str(copy), '-P', str(script)],
                           check=True, capture_output=True, text=True)
            digests.append(hashlib.sha256(copy.read_bytes()).digest())
        return digests[0] == digests[1]
