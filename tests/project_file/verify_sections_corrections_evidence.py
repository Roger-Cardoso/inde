"""Read-only verification of SN-04 correction evidence and native delivery."""
import hashlib
import json
import os
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
E = ROOT / 'docs/validacao/evidencias-secoes-sn04-correcoes'


def sha(path):
    digest = hashlib.sha256()
    with path.open('rb') as source:
        for block in iter(lambda: source.read(1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest()


def main():
    m = json.loads((E / 'manifesto.json').read_text())
    assert m['format'] == 'INDE-NARRATIVE-CORRECTIONS-SN04-1'
    count = 0
    for group in ['sources', 'evidence']:
        for name, digest in m[group].items():
            path = ROOT / name
            assert path.is_file() and not path.is_symlink() and path.resolve().is_relative_to(ROOT), name
            assert sha(path) == digest, name
            count += 1
    assert 'Este movimento partiria ou inverteria um trecho marcado' in (E / 'reproducao-antes.txt').read_text()
    assert '135 narrative section checks OK' in (E / 'core.txt').read_text()
    assert re.search(r'100% tests passed(?:, 0 tests failed)? out of 87', (E / 'ctest.txt').read_text())
    publication = json.loads((E / 'publicacao.json').read_text())
    assert publication['passed'] and len(publication['checks']) == 15
    for directory, expected in [('gtk-regressao', 37), ('gtk-teclado', 28), ('pacote-teclado', 28)]:
        passed = json.loads((E / directory / 'resultado.json').read_text())['passed']
        assert len(passed) == expected and len(set(passed)) == expected, directory
    keys = json.loads((E / 'pacote-teclado/resultado.json').read_text())['passed']
    for item in [
        'Arvore exibe subsecoes diretamente sem grupo Passagens',
        'Ctrl Tab percorre titulo POV tempo lugar e devolve foco ao texto',
        'Ctrl Shift Tab percorre o caminho inverso dentro da folha',
        'Remover subsecao libera bloco promovido sem trocar sua identidade',
        'Paragrafo criado por Enter no bloco promovido tambem se move',
    ]:
        assert item in keys, item
    packet = json.loads((E / 'pacote/resultado.json').read_text())
    assert len(packet['passed']) == 6 and packet['manifest_files'] == m['delivery']['file_count']
    delivery = m['delivery']
    folder = ROOT / delivery['directory']
    assert sha(folder / 'bin/inde-especial') == delivery['elf_sha256']
    assert (folder / 'bin/inde-especial').read_bytes()[:4] == b'\x7fELF'
    for entry in ['Abrir-INDE-Seções', 'bin/inde', 'bin/inde-especial']:
        assert os.access(folder / entry, os.X_OK), entry
    assert sha(ROOT / delivery['archive']) == delivery['archive_sha256']
    assert m['remote_ci_executed'] is False
    print(json.dumps({'valid': True, 'hashes_checked': count, 'core_checks': 135,
                      'native_passed': 87, 'graphical_regression': 37,
                      'keyboard_checks': 28, 'installed_keyboard_checks': 28,
                      'delivery_checks': 6, 'publication_checks': 15,
                      'remote_ci_executed': False}))


if __name__ == '__main__':
    main()
