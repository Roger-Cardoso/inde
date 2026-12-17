"""Read-only SN-07 last-block reservation and native delivery verification."""
import hashlib
import json
import os
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
E = ROOT / 'docs/validacao/evidencias-secoes-sn07-reserva-vazia'


def sha(path):
    digest = hashlib.sha256()
    with path.open('rb') as source:
        for block in iter(lambda: source.read(1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest()


def main():
    m = json.loads((E / 'manifesto.json').read_text())
    assert m['format'] == 'INDE-NARRATIVE-REFILL-SN07-1'
    count = 0
    for group in ['sources', 'evidence']:
        for name, digest in m[group].items():
            p = ROOT / name
            assert p.is_file() and not p.is_symlink() and p.resolve().is_relative_to(ROOT), name
            assert sha(p) == digest, name
            count += 1
    assert 'Moving the last root block did not leave a new empty paragraph' in (E / 'reproducao-antes.txt').read_text()
    assert '235 narrative section checks OK' in (E / 'core.txt').read_text()
    assert re.search(r'100% tests passed(?:, 0 tests failed)? out of 87', (E / 'ctest.txt').read_text())
    publication = json.loads((E / 'publicacao.json').read_text())
    assert publication['passed'] and len(publication['checks']) == 15
    expected = {'gtk-reserva': 24, 'pacote-reserva': 24, 'gtk-hierarquia': 23,
                'gtk-teclado': 35, 'pacote-teclado': 35, 'gtk-regressao': 37, 'pacote': 6}
    for directory, total in expected.items():
        passed = json.loads((E / directory / 'resultado.json').read_text())['passed']
        assert len(passed) == total and len(set(passed)) == total, directory
    for directory in ['gtk-reserva', 'pacote-reserva']:
        passed = json.loads((E / directory / 'resultado.json').read_text())['passed']
        assert 'Raiz esvaziada nao captura o vizinho seguinte' in passed
        assert 'Novo vazio e um campo real de escrita da secao de origem' in passed
        assert 'Um desfazer restaura texto e IDs e retira o vazio criado' in passed
    packet = json.loads((E / 'pacote/resultado.json').read_text())
    delivery = m['delivery']
    assert packet['manifest_files'] == delivery['file_count']
    folder = ROOT / delivery['directory']
    assert sha(folder / 'bin/inde-especial') == delivery['elf_sha256']
    assert sha(folder / 'DEMONSTRACAO.inde') == delivery['model_sha256']
    for entry in ['Abrir-INDE-Seções', 'bin/inde', 'bin/inde-especial']:
        assert os.access(folder / entry, os.X_OK), entry
    with (folder / 'bin/inde-especial').open('rb') as source:
        assert source.read(4) == b'\x7fELF'
    assert sha(ROOT / delivery['archive']) == delivery['archive_sha256']
    assert m['remote_ci_executed'] is False
    print(json.dumps({'valid': True, 'hashes_checked': count, 'core_checks': 235,
                      'native_passed': 87, 'graphical_checks': expected,
                      'publication_checks': 15, 'remote_ci_executed': False}))


if __name__ == '__main__':
    main()
