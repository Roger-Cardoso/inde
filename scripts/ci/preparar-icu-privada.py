#!/usr/bin/env python3
"""Build the same ICU rules privately on distributions without ICU 74.2."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
from urllib.request import urlopen

BASE = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(BASE))
from inde_safe_files import extract_pinned_source

URL = 'https://github.com/unicode-org/icu/releases/download/release-74-2/icu4c-74_2-src.tgz'
# SHA-512 published in unicode-org/icu release-74-2/SHASUM512.txt.
SHA512 = 'e6c7876c0f3d756f3a6969cad9a8909e535eeaac352f3a721338b9cbd56864bf7414469d29ec843462997815d2ca9d0dab06d38c37cdd4d8feb28ad04d8781b0'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--saida', type=Path, required=True)
args = parser.parse_args()
root = args.saida.absolute(); root.mkdir(parents=True, exist_ok=False)
archive = root / 'icu.tgz'; h = hashlib.sha512(); total = 0
with urlopen(URL, timeout=120) as source, archive.open('xb') as target:
    for block in iter(lambda: source.read(1024 * 1024), b''):
        total += len(block)
        if total > 40 * 1024 * 1024:
            raise ValueError('ICU source exceeds its pinned download limit.')
        h.update(block); target.write(block)
if h.hexdigest() != SHA512:
    raise ValueError('ICU source SHA-512 differs from the official release.')
with tarfile.open(archive) as source:
    extract_pinned_source(source, root / 'source')
prefix = root / 'runtime'
build = root / 'build'; build.mkdir()
subprocess.run([str(root / 'source/icu/source/runConfigureICU'), 'Linux',
                '--prefix=' + str(prefix), '--disable-static', '--disable-tests',
                '--disable-samples', '--disable-extras'], cwd=build, check=True)
subprocess.run(['make', '-j2'], cwd=build, check=True)
subprocess.run(['make', 'install'], cwd=build, check=True)
for name in ('icudata', 'icuuc', 'icui18n'):
    subprocess.run(['patchelf', '--set-rpath', '$ORIGIN',
                    str(prefix / 'lib' / ('lib' + name + '.so.74.2'))], check=True)
shutil.copyfile(root / 'source/icu/LICENSE', prefix / 'ICU-LICENSE.txt')
(prefix / 'ICU-SOURCE.json').write_text(json.dumps({
    'name': 'ICU', 'version': '74.2', 'source_url': URL, 'sha512': SHA512,
    'components': ['libicudata.so.74', 'libicuuc.so.74', 'libicui18n.so.74'],
    'utilities_included': False, 'library_runpath': '$ORIGIN'}, indent=2))
print('Private ICU 74.2:', prefix)
