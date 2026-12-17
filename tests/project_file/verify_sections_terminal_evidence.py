"""Read-only verification of SN-05 terminal movement evidence and delivery."""
import hashlib
import json
import os
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
E = ROOT / 'docs/validacao/evidencias-secoes-sn05-limite-final'


def sha(path):
    digest = hashlib.sha256()
    with path.open('rb') as source:
        for block in iter(lambda: source.read(1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest()


def main():
    m = json.loads((E / 'manifesto.json').read_text())
    assert m['format'] == 'INDE-NARRATIVE-TERMINAL-SN05-1'
    count = 0
    for group in ['sources', 'evidence']:
        for name, digest in m[group].items():
            path = ROOT / name
            assert path.is_file() and not path.is_symlink() and path.resolve().is_relative_to(ROOT), name
            assert sha(path) == digest, name
            count += 1
    assert 'Alt Down at end of document failed' in (E / 'reproducao-antes.txt').read_text()
    assert '153 narrative section checks OK' in (E / 'core.txt').read_text()
    assert re.search(r'100% tests passed(?:, 0 tests failed)? out of 87', (E / 'ctest.txt').read_text())
    publication = json.loads((E / 'publicacao.json').read_text())
    assert publication['passed'] and len(publication['checks']) == 15
    for directory in ['gtk-teclado', 'pacote-teclado']:
        passed = json.loads((E / directory / 'resultado.json').read_text())['passed']
        assert len(passed) == 35 and len(set(passed)) == 35, directory
        for depth in range(3):
            assert f'Alt baixo no fim deixa {depth} niveis sem mudar prosa ID ou cursor' in passed
        for item in [
            'Desfazer e refazer saida terminal restaura pertencimento',
            'Bloco unico sai da raiz mantendo cabecalho vazio e texto Unicode',
            'Ultimo paragrafo vazio sai da secao sem apagar ou acrescentar linhas',
            'Reabrir conserva ultimo bloco orfao e as secoes anteriores',
        ]:
            assert item in passed, item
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
    print(json.dumps({'valid': True, 'hashes_checked': count, 'core_checks': 153,
                      'native_passed': 87, 'keyboard_checks': 35,
                      'installed_keyboard_checks': 35, 'delivery_checks': 6,
                      'publication_checks': 15, 'remote_ci_executed': False}))


if __name__ == '__main__':
    main()
