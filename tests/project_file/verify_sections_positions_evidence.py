"""Read-only verification of SN-08 internal section ordering and empty slots."""
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
E = ROOT / 'docs/validacao/evidencias-secoes-sn08-posicoes'


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def main():
    m = json.loads((E / 'manifesto.json').read_text())
    assert m['format'] == 'INDE-NARRATIVE-POSITIONS-SN08-1'
    total = 0
    for group in ['sources', 'evidence']:
        for name, digest in m[group].items():
            path = ROOT / name
            assert path.is_file() and not path.is_symlink() and path.resolve().is_relative_to(ROOT), name
            assert sha(path) == digest, name
            total += 1
    assert '71 narrative structure checks OK' in (E / 'estrutura.txt').read_text()
    assert '235 narrative section checks OK' in (E / 'gtk-posicoes-execucao.txt').read_text()
    assert re.search(r'100% tests passed(?:, 0 tests failed)? out of 88', (E / 'ctest.txt').read_text())
    assert re.search(r'100% tests passed(?:, 0 tests failed)? out of 1', (E / 'ctest-protecao-final.txt').read_text())
    expected = {'gtk-posicoes': 26, 'gtk-teclado': 35, 'gtk-hierarquia': 23, 'gtk-reserva': 24}
    for directory, count in expected.items():
        passed = json.loads((E / directory / 'resultado.json').read_text())['passed']
        assert len(passed) == count and len(set(passed)) == count, directory
    positions = json.loads((E / 'gtk-posicoes/resultado.json').read_text())['passed']
    for scope in ['Seção de origem', 'Subseção de origem']:
        for label in ['Backspace em Texto conserva agrupamento oculto: ',
                      'Limpar vazio nao captura o vizinho: ',
                      'Reordenar para secao vazia conserva ID e prosa: ']:
            assert label + scope in positions
    pub = json.loads((E / 'publicacao.json').read_text())
    assert pub['passed'] and len(pub['checks']) == 15
    old = ROOT / m['ui_reference']['path']
    assert sha(old) == m['ui_reference']['sha256']
    reference = json.loads(old.read_text())['sources']
    unchanged = json.loads((E / 'interface-preservada.json').read_text())['unchanged']
    assert len(unchanged) == 34
    for name in unchanged:
        assert sha(ROOT / name) == reference[name], name
    # Future section commands are not reachable through UI source bindings.
    for name in unchanged:
        source = (ROOT / name).read_text()
        assert not re.search(r'\b(move_narrative_section|move_block_to_narrative_position)\s*\(', source), name
    assert sha(ROOT / m['native_build']['path']) == m['native_build']['sha256']
    assert m['remote_ci_executed'] is False and m['section_commands_exposed'] is False
    print(json.dumps({'valid': True, 'hashes_checked': total,
                      'native_passed': 88, 'structure_checks': 71,
                      'narrative_checks': 235, 'graphical_checks': expected,
                      'unchanged_ui_sources': 34, 'publication_checks': 15,
                      'section_commands_exposed': False, 'remote_ci_executed': False}))


if __name__ == '__main__':
    main()
