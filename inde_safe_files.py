"""Descriptor-relative writes for pinned source archives and release resources.

Linux only. Parent symlinks are refused before creating descendants. Works with
Python versions without TarFile.extractall(filter=...), without an unsafe fallback.
"""
from contextlib import contextmanager
import hashlib
import os
from pathlib import Path, PurePosixPath
import secrets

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


def restore_file(tar, member, parent, name, checksum, mode=0o644):
    available = os.fstatvfs(parent)
    if available.f_bavail * available.f_frsize < member.size + DISK_RESERVE_BYTES:
        raise OSError(28, 'Espaço insuficiente para restaurar o recurso com segurança.')
    temporary = '.inde-recurso-' + secrets.token_hex(16)
    fd = os.open(temporary, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW |
                 os.O_CLOEXEC, mode, dir_fd=parent)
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
    if checksum is not None and h.hexdigest() != checksum:
        raise ValueError('Recurso divergente: ' + member.name)



def extract_pinned_source(source, destination):
    """Caller must verify the complete archive SHA-256 before invoking this."""
    members = source.getmembers()
    if len(members) > 10000 or sum(m.size for m in members) > 256 * 1024 * 1024:
        raise ValueError('Fonte arquivada excede o limite de extração.')
    seen = set()
    # Validate all metadata first, including types and duplicate destinations.
    for member in members:
        path = PurePosixPath(member.name)
        if (not path.parts or path.is_absolute() or '..' in path.parts or
                not (member.isfile() or member.isdir()) or member.size < 0 or
                path in seen):
            raise ValueError('Entrada inválida na fonte arquivada: ' + member.name)
        seen.add(path)
    for member in members:
        path = PurePosixPath(member.name)
        if member.isdir():
            with resource_parent(destination, path / '__directory__'):
                pass
        else:
            with resource_parent(destination, path) as parent:
                mode = 0o755 if member.mode & 0o111 else 0o644
                restore_file(source, member, parent, path.name, None, mode)
