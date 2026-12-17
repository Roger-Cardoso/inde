#!/usr/bin/env python3
"""Restore mandatory cartographic assets from a verified INDE release, once."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import subprocess
import tarfile
import tempfile
from urllib.request import urlopen

BASE = Path(__file__).resolve().parents[2]
MANIFEST = BASE / 'metadata/RECURSOS-CARTOGRAFIA-0.3.0-alpha.1.json'


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def restore(archive, destination, spec, verify_only=False):
    if digest(archive) != spec['sha256']:
        raise ValueError('SHA-256 do pacote diverge do manifesto da versão.')
    expected = spec['files']
    # Validate the complete whitelist before creating any destination file.
    for name in expected:
        parts = PurePosixPath(name)
        if parts.is_absolute() or '..' in parts.parts or str(parts) != name:
            raise ValueError('Caminho inválido no manifesto de recursos.')
    seen = set()
    with tarfile.open(archive, 'r:gz') as tar:
        for member in tar:
            if not member.name.startswith(spec['tar_prefix']):
                continue
            name = member.name[len(spec['tar_prefix']):]
            if member.isdir():
                continue
            if not member.isfile() or name not in expected or name in seen:
                raise ValueError('Entrada inesperada no pacote: ' + name)
            target = destination / name
            if not verify_only:
                destination.mkdir(parents=True, exist_ok=True)
                target.parent.mkdir(parents=True, exist_ok=True)
                if not target.parent.resolve().is_relative_to(destination.resolve()):
                    raise ValueError('Destino de recurso sai da pasta escolhida.')
            h = hashlib.sha256()
            temporary = None
            try:
                if not verify_only:
                    temporary = tempfile.NamedTemporaryFile(dir=target.parent, delete=False)
                stream = tar.extractfile(member)
                for block in iter(lambda: stream.read(1024 * 1024), b''):
                    h.update(block)
                    if temporary:
                        temporary.write(block)
                if temporary:
                    temporary.close()
                if h.hexdigest() != expected[name]:
                    raise ValueError('Recurso divergente: ' + name)
                if temporary:
                    os.replace(temporary.name, target)
                seen.add(name)
            finally:
                if temporary:
                    temporary.close()
                    Path(temporary.name).unlink(missing_ok=True)
    if seen != set(expected):
        raise ValueError('O pacote não contém todos os recursos obrigatórios.')
    return len(seen)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pacote', type=Path, help='Pacote já baixado: preparação offline')
    parser.add_argument('--verificar-pacote', action='store_true', help='Conferir sem extrair')
    args = parser.parse_args()
    root = BASE / 'recursos/cartografia-referencia'
    if not args.verificar_pacote:
        result = subprocess.run(['python3', str(BASE / 'scripts/manutencao/verificar-cartografia-interna.py'), str(root)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if result.returncode == 0:
            print('Recursos cartográficos obrigatórios já disponíveis localmente.')
            return
    spec = json.loads(MANIFEST.read_text())
    with tempfile.TemporaryDirectory(prefix='inde-recursos-') as folder:
        archive = args.pacote.resolve() if args.pacote else Path(folder) / 'release.tar.gz'
        if not args.pacote:
            print('Baixando uma vez os recursos da versão aprovada (~694 MiB).', flush=True)
            with urlopen(spec['url'], timeout=120) as response, archive.open('wb') as output:
                for block in iter(lambda: response.read(1024 * 1024), b''):
                    output.write(block)
        count = restore(archive, root / 'mapas', spec, args.verificar_pacote)
        print(f'{count} recursos verificados' + ('.' if args.verificar_pacote else ' e restaurados. O aplicativo funciona offline.'))


if __name__ == '__main__':
    main()
