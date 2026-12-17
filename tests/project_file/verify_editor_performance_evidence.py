"""Conferência local dos hashes do corte EDITOR-05; não executa o editor."""
import argparse
import hashlib
import json
from pathlib import Path


def digest(path):
    result = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            result.update(block)
    return result.hexdigest()


def inside(base, name):
    path = (base / name).resolve()
    if not path.is_relative_to(base.resolve()):
        raise ValueError('Caminho fora da raiz: ' + name)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pacote', type=Path)
    parser.add_argument('--arquivo', type=Path, help='Opcional: também conferir o tar.gz')
    args = parser.parse_args()
    repo = Path(__file__).resolve().parents[2]
    evidence = repo / 'docs/validacao/evidencias-editor-performance-05'
    manifest = json.loads((evidence / 'manifesto.json').read_text())
    count = 0
    for field, base in [('sources', repo), ('evidence', evidence)]:
        for name, expected in manifest[field].items():
            assert digest(inside(base, name)) == expected, field + ': ' + name
            count += 1
    files = 0
    if args.pacote:
        package = args.pacote.resolve()
        assert digest(package / 'MANIFESTO.json') == manifest['artifact']['installed_manifest_sha256']
        installed = json.loads((package / 'MANIFESTO.json').read_text())
        assert len(installed['files']) == manifest['artifact']['files']
        for name, expected in installed['files'].items():
            assert digest(inside(package, name)) == expected, 'pacote: ' + name
            files += 1
        assert digest(package / 'bin/inde-especial') == manifest['artifact']['elf_sha256']
        assert digest(package / 'DEMONSTRACAO.inde') == manifest['artifact']['demo_sha256']
        with (package / 'bin/inde-especial').open('rb') as stream:
            assert stream.read(4) == b'\x7fELF'
    if args.arquivo:
        assert digest(args.arquivo) == manifest['artifact']['sha256'], 'arquivo tar.gz'
    print(json.dumps({'ok': True, 'source_and_evidence_files': count,
                      'package_files': files, 'archive_checked': bool(args.arquivo)},
                     ensure_ascii=False))


if __name__ == '__main__':
    main()
