#!/usr/bin/env python3
"""Register this prepared checkout with an XDG desktop, without sudo."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

BASE = Path(__file__).resolve().parents[2]
DESKTOP = 'io.github.inde.desktop'
MIME = 'application/x-inde-project'


def desktop_argument(value):
    # Desktop Entry has string escaping followed by Exec argument escaping.
    # This is not shell quoting; literal percent signs must also be doubled.
    value = str(value)
    if any(c in value for c in '\n\r\x00'):
        raise ValueError('Caminho com quebra de linha não pode ser registrado no desktop.')
    value = value.replace('%', '%%')
    for char in ('\\', '"', '`', '$'):
        value = value.replace(char, '\\' + char)
    return '"' + value.replace('\\', '\\\\') + '"'


def assets():
    shell = shutil.which('sh')
    if not shell:
        raise RuntimeError('O interpretador sh não está disponível.')
    text = (BASE / 'packaging' / DESKTOP).read_text()
    text = text.replace('Exec=inde %f', 'Exec=' + desktop_argument(shell) + ' ' +
                        desktop_argument(BASE / 'Abrir-INDE-especial.sh') + ' --vazio %f')
    # TryExec is a string, not an Exec argument. Use sh; the script checks the binary.
    text = text.replace('TryExec=inde', 'TryExec=' + shell)
    return {
        'applications/' + DESKTOP: text.encode(),
        'mime/packages/io.github.inde.xml': (BASE / 'packaging/io.github.inde.xml').read_bytes(),
        'icons/hicolor/scalable/mimetypes/application-x-inde-project.svg':
            (BASE / 'packaging/application-x-inde-project.svg').read_bytes(),
        'icons/hicolor/256x256/apps/inde.png':
            (BASE / 'fontes/inde-integrado-schema37/assets/inde.png').read_bytes(),
    }


def atomic_write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, name = tempfile.mkstemp(prefix='.inde-desktop-', dir=path.parent)
    try:
        with os.fdopen(fd, 'wb') as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        os.chmod(name, 0o644)
        os.replace(name, path)
    finally:
        if os.path.exists(name):
            os.unlink(name)


def register(data_home, remove=False):
    files = assets()
    tools = {name: shutil.which(name) for name in ('update-mime-database', 'update-desktop-database')}
    if not all(tools.values()):
        raise RuntimeError('Instale shared-mime-info e desktop-file-utils antes de registrar o INDE.')
    # Preflight all owned paths before changing any of them.
    for name, expected in files.items():
        target = data_home / name
        for part in [target, *target.parents]:
            if part.is_symlink():
                raise ValueError('A integração recusa links: ' + str(part))
            if part == data_home:
                break
        if target.exists() and (not target.is_file() or target.read_bytes() != expected):
            raise ValueError('Arquivo já existente e diferente; foi preservado: ' + str(target))
    for name, expected in files.items():
        target = data_home / name
        if remove:
            target.unlink(missing_ok=True)
        elif not target.exists():
            atomic_write(target, expected)
    for command, folder in [('update-mime-database', 'mime'),
                            ('update-desktop-database', 'applications')]:
        tool = tools[command]
        if (data_home / folder).is_dir():
            subprocess.run([tool, str(data_home / folder)], check=True)
    tool = shutil.which('gtk-update-icon-cache')
    if tool and (data_home / 'icons/hicolor').is_dir():
        subprocess.run([tool, '-f', '-t', str(data_home / 'icons/hicolor')], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--dados', type=Path, default=Path(os.environ.get('XDG_DATA_HOME') or
                                                        Path.home() / '.local/share'))
    parser.add_argument('--padrao', action='store_true', help='Escolher o INDE para abrir projetos .inde')
    parser.add_argument('--remover', action='store_true', help='Retirar somente os quatro arquivos desta integração')
    args = parser.parse_args()
    if args.padrao and args.remover:
        parser.error('--padrao e --remover são incompatíveis')
    if not args.dados.is_absolute():
        parser.error('--dados/XDG_DATA_HOME deve ser um caminho absoluto')
    if args.padrao and args.dados != Path(os.environ.get('XDG_DATA_HOME') or Path.home() / '.local/share'):
        parser.error('--padrao exige o diretório XDG_DATA_HOME da sessão')
    binary = BASE / 'build-nativo/inde-especial'
    if not args.remover and not os.access(binary, os.X_OK):
        parser.error('Prepare o aplicativo primeiro: sh Preparar-INDE-especial.sh')
    register(args.dados, args.remover)
    if args.padrao:
        subprocess.run(['xdg-mime', 'default', DESKTOP, MIME], check=True)
    print('Integração removida.' if args.remover else 'Integração instalada: ' + str(args.dados))
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
