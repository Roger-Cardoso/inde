#!/usr/bin/env python3
"""Restore mandatory cartographic assets from a verified INDE release, once."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import stat
import subprocess
import sys
import tarfile
import tempfile
from urllib.request import urlopen

BASE = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(BASE))
from inde_safe_files import resource_parent, restore_file, verify_file
MANIFEST = BASE / 'metadata/RECURSOS-CARTOGRAFIA-0.3.0-alpha.1.json'
MAX_RESOURCE_BYTES = 512 * 1024 * 1024
MAX_TOTAL_BYTES = 2 * 1024 * 1024 * 1024
MAX_ARCHIVE_BYTES = 768 * 1024 * 1024
DISK_RESERVE_BYTES = 16 * 1024 * 1024



def digest(path):
    h = hashlib.sha256()
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC)
    with os.fdopen(fd, 'rb') as stream:
        info = os.fstat(stream.fileno())
        if not stat.S_ISREG(info.st_mode) or info.st_size > MAX_ARCHIVE_BYTES:
            raise ValueError('O pacote precisa ser um arquivo regular dentro do limite de tamanho.')
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def download(url, archive):
    with urlopen(url, timeout=120) as response:
        length = response.headers.get('Content-Length')
        expected_size = int(length) if length is not None else MAX_ARCHIVE_BYTES
        if not 0 <= expected_size <= MAX_ARCHIVE_BYTES:
            raise ValueError('O download excede o limite do pacote aprovado.')
        if shutil.disk_usage(archive.parent).free < expected_size + DISK_RESERVE_BYTES:
            raise OSError(28, 'Espaço insuficiente para baixar o pacote de recursos.')
        total = 0
        with archive.open('wb') as output:
            for block in iter(lambda: response.read(1024 * 1024), b''):
                total += len(block)
                if total > MAX_ARCHIVE_BYTES:
                    raise ValueError('O download excede o limite do pacote aprovado.')
                output.write(block)


def restore(archive, destination, spec, verify_only=False):
    if digest(archive) != spec['sha256']:
        raise ValueError('SHA-256 do pacote diverge do manifesto da versão.')
    expected = spec['files']
    # Validate the complete whitelist before creating any destination file.
    for name in expected:
        parts = PurePosixPath(name)
        if not parts.parts or parts.is_absolute() or '..' in parts.parts or str(parts) != name:
            raise ValueError('Caminho inválido no manifesto de recursos.')
    seen = set()
    total = 0
    with tarfile.open(archive, 'r:gz') as tar:
        for member in tar:
            if not member.name.startswith(spec['tar_prefix']):
                continue
            name = member.name[len(spec['tar_prefix']):]
            if member.isdir():
                continue
            if not member.isfile() or name not in expected or name in seen:
                raise ValueError('Entrada inesperada no pacote: ' + name)
            total += member.size
            if not 0 <= member.size <= MAX_RESOURCE_BYTES or total > MAX_TOTAL_BYTES:
                raise ValueError('Recursos excedem o limite de extração.')
            if verify_only:
                verify_file(tar, member, expected[name])
            else:
                with resource_parent(destination, PurePosixPath(name)) as parent:
                    restore_file(tar, member, parent, PurePosixPath(name).name, expected[name])
            seen.add(name)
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
            download(spec['url'], archive)
        count = restore(archive, root / 'mapas', spec, args.verificar_pacote)
        print(f'{count} recursos verificados' + ('.' if args.verificar_pacote else ' e restaurados. O aplicativo funciona offline.'))


if __name__ == '__main__':
    main()
