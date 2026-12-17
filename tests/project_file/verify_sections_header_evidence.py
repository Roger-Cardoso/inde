"""Read-only SN-06 header input, hierarchy and delivery evidence checks."""
import hashlib
import json
import os
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
E = ROOT / 'docs/validacao/evidencias-secoes-sn06-cabecalhos'


def sha(path):
    digest = hashlib.sha256()
    with path.open('rb') as source:
        for block in iter(lambda: source.read(1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest()


def main():
    m = json.loads((E / 'manifesto.json').read_text())
    assert m['format'] == 'INDE-NARRATIVE-HEADERS-SN06-1'
    count = 0
    for group in ['sources', 'evidence']:
        for name, digest in m[group].items():
            p = ROOT / name
            assert p.is_file() and not p.is_symlink() and p.resolve().is_relative_to(ROOT), name
            assert sha(p) == digest, name
            count += 1
    assert 'Alt Up skipped the parent with no direct prose' in (E / 'reproducao-antes.txt').read_text()
    assert '172 narrative section checks OK' in (E / 'core.txt').read_text()
    assert re.search(r'100% tests passed(?:, 0 tests failed)? out of 87', (E / 'ctest.txt').read_text())
    publication = json.loads((E / 'publicacao.json').read_text())
    assert publication['passed'] and len(publication['checks']) == 15
    for directory, expected in [('gtk-hierarquia', 23), ('gtk-teclado', 35), ('gtk-regressao', 37),
                                ('pacote-hierarquia', 23), ('pacote-teclado', 35)]:
        passed = json.loads((E / directory / 'resultado.json').read_text())['passed']
        assert len(passed) == expected and len(set(passed)) == expected, directory
    investigation = json.loads((E / 'investigacao-criacao/resultado.json').read_text())['passed']
    assert len(investigation) == 12
    hierarchy = json.loads((E / 'pacote-hierarquia/resultado.json').read_text())['passed']
    for label in [
        'Alt cima entra no pai sem campo proprio antes de chegar a raiz',
        'Entrada no cabecalho cria paragrafo no pai e conserva as tres secoes',
        'Criar escrita propria no pai conserva identidades dos blocos existentes',
        'Cabecalho vazio escreve na propria secao sem criar irma duplicada',
        'Reabrir conserva escrita da secao vazia sem duplicacao',
        'Reabrir conserva pai filho e escrita propria',
        'Delete na entrada vazia nao apaga texto da secao vizinha',
        'Backspace na entrada vazia remove somente a secao',
    ]:
        assert label in hierarchy, label
    packet = json.loads((E / 'pacote/resultado.json').read_text())
    assert len(packet['passed']) == 6 and packet['manifest_files'] == m['delivery']['file_count']
    delivery = m['delivery']
    folder = ROOT / delivery['directory']
    assert sha(folder / 'bin/inde-especial') == delivery['elf_sha256']
    for entry in ['Abrir-INDE-Seções', 'bin/inde', 'bin/inde-especial']:
        assert os.access(folder / entry, os.X_OK), entry
    with (folder / 'bin/inde-especial').open('rb') as f:
        assert f.read(4) == b'\x7fELF'
    assert sha(ROOT / delivery['archive']) == delivery['archive_sha256']
    assert m['remote_ci_executed'] is False
    assert m['spontaneous_duplicate_reproduced'] is False
    print(json.dumps({'valid': True, 'hashes_checked': count, 'core_checks': 172,
                      'native_passed': 87, 'hierarchy_checks': 23,
                      'installed_hierarchy_checks': 23, 'keyboard_checks': 35,
                      'installed_keyboard_checks': 35, 'previous_graphical_checks': 37,
                      'delivery_checks': 6, 'publication_checks': 15,
                      'spontaneous_duplicate_reproduced': False, 'remote_ci_executed': False}))


if __name__ == '__main__':
    main()
