#!/usr/bin/env python3
"""Restore mandatory cartographic assets from a verified INDE release, once."""
import argparse
from contextlib import contextmanager
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import secrets
import shutil
import subprocess
import tarfile
import tempfile
from urllib.request import urlopen

BASE = Path(__file__).resolve().parents[2]
MANIFEST = BASE / 'metadata/RECURSOS-CARTOGRAFIA-0.3.0-alpha.1.json'
MAX_RESOURCE_BYTES = 512 * 1024 * 1024
MAX_TOTAL_BYTES = 2 * 1024 * 1024 * 1024
MAX_ARCHIVE_BYTES = 768 * 1024 * 1024
DISK_RESERVE_BYTES = 16 * 1024 * 1024


@contextmanager
def resource_parent(destination, relative):
    """Walk with directory descriptors: never follow links or reopen a checked path."""
    path = Path(os.path.abspath(destination))
    descriptor = os.open('/', os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC)
    try:
        for part in (*path.parts[1:], *relative.parts[:-1]):
            try:
                os.mkdir(part, mode=0o755, dir_fd=descriptor)
            except FileExistsError:
                pass
            try:
                child = os.open(part, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW |
                                os.O_CLOEXEC, dir_fd=descriptor)
            except OSError as error:
                raise ValueError('Destino de recursos contém link ou pasta inválida: ' + part) from error
            os.close(descriptor)
            descriptor = child
        yield descriptor
    finally:
        os.close(descriptor)


def restore_file(tar, member, parent, name, checksum):
    available = os.fstatvfs(parent)
    if available.f_bavail * available.f_frsize < member.size + DISK_RESERVE_BYTES:
        raise OSError(28, 'Espaço insuficiente para restaurar o recurso com segurança.')
    temporary = '.inde-recurso-' + secrets.token_hex(16)
    fd = os.open(temporary, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW |
                 os.O_CLOEXEC, 0o644, dir_fd=parent)
    try:
        with os.fdopen(fd, 'wb') as output:
            verify_file(tar, member, checksum, output)
            output.flush()
            os.fsync(output.fileno())
        # Replaces the directory entry itself, including a leaf symlink, never its target.
        os.replace(temporary, name, src_dir_fd=parent, dst_dir_fd=parent)
        os.fsync(parent)
    finally:
        try:
            os.unlink(temporary, dir_fd=parent)
        except FileNotFoundError:
            pass


def verify_file(tar, member, checksum, output=None):
    h = hashlib.sha256()
    with tar.extractfile(member) as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(block)
            if output is not None:
                output.write(block)
    if h.hexdigest() != checksum:
        raise ValueError('Recurso divergente: ' + member.name)


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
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
