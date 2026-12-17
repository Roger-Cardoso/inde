"""Verify the frozen EDITOR-01 evidence and native delivery without opening projects."""
import argparse
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
E = ROOT / 'docs/validacao/evidencias-editor-faixa-temas-01'


def sha(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest()


def read(name):
    return json.loads((E / name).read_text())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pacote', action='store_true', help='Also check every installed resource hash')
    args = parser.parse_args()
    m = read('manifesto.json')
    for name, digest in m['sources'].items():
        assert sha(ROOT / name) == digest, 'Source changed since this receipt: ' + name
    for name, digest in m['evidence'].items():
        assert sha(E / name) == digest, 'Evidence changed: ' + name
    assert sha(ROOT / m['native']['path']) == m['native']['sha256']
    assert sha(ROOT / m['archive']['path']) == m['archive']['sha256']
    ctest = (E / 'ctest-release.log').read_text()
    # CTest versions differ in whether the zero-failures clause is printed.
    # Require both the success summary and every numbered passing record.
    assert re.search(r'100% tests passed(?:, 0 tests failed)? out of 89\b', ctest)
    passed = re.findall(r'^\s*(\d+)/89\s+Test\s+#(\d+):.*\bPassed\b', ctest, re.M)
    assert len(passed) == 89
    assert {int(index) for index, _ in passed} == set(range(1, 90))
    assert {int(test) for _, test in passed} == set(range(1, 90))
    assert '***Failed' not in ctest
    ui = read('interface/resultado.json')
    assert len(ui['passed']) == 61
    assert len([s for s in ui['passed'] if s.startswith('Título narrativo contrasta')]) == 6
    states = ui['states']
    original = states['claro-text']
    identities = [p['paragraph'] for p in original['objects']['paragraphs']]
    for theme in ['claro', 'escuro']:
        for specialty in ['text', 'narrative', 'semantic', 'linguistic', 'structure', 'bindings', 'composition', 'tables', 'formulas', 'math']:
            s = states[theme + '-' + specialty]
            assert s['content'] == original['content']
            assert [p['paragraph'] for p in s['objects']['paragraphs']] == identities
    expected = {'teclado': 35, 'hierarquia': 23, 'vazios': 24, 'posicoes': 26, 'pacote': 6}
    for name, count in expected.items():
        assert len(read(name + '/resultado.json')['passed']) == count, name
    for name, count in [('gtk-nativo.log', 4), ('uso-real.log', 1), ('fluidez.log', 1), ('reordenacao.log', 1)]:
        log = (E / name).read_text()
        assert re.search(r'^OK$', log, re.M) and f'Ran {count} test' in log, name
    for name in ['fluidez/fluency.json', 'reordenacao/reordering.json']:
        result = read(name)
        assert result['normal_exit'] and result['saved_text_exact'], name
    assert read('arranjo-antes.json')['code'] == 1
    assert 'Owner replacement split unaffected object row' in read('arranjo-antes.json')['stderr']
    assert 'schema37: OK' in (E / 'arranjo-depois.log').read_text()
    assert '6561 display contrast cases OK' in (E / 'contraste-asan-ubsan-lsan.log').read_text()
    assert read('escopo-sanitizers.json')['whole_editor_sanitized'] is False
    assert read('geracao-deterministica.json')['generated_files_unchanged'] == 31
    for name, digest in m['section_foundation'].items():
        assert sha(ROOT / name) == digest
    for name in ['cpp/object_native_ui.cpp', 'cpp/writing_editor_chrome.cpp', 'cpp/writing_narrative_sections.cpp']:
        assert not re.search(r'\b(move_narrative_section|move_block_to_narrative_position)\s*\(', (ROOT / name).read_text())
    assert not m['remote_ci_executed'] and not m['section_commands_exposed']
    installed_files = 0
    if args.pacote:
        package = ROOT / m['package_directory']
        for name, digest in json.loads((package / 'MANIFESTO.json').read_text())['files'].items():
            assert sha(package / name) == digest, 'Installed resource changed: ' + name
            installed_files += 1
        assert installed_files == 8294
    print(json.dumps({'valid': True, 'sources': len(m['sources']), 'evidence_files': len(m['evidence']),
                      'native_tests': 89, 'graphical_checks': 61, 'narrative_checks': 108,
                      'contrast_cases': 6561, 'installed_checks': 6, 'installed_hashes': installed_files,
                      'remote_ci_executed': False, 'whole_editor_sanitized': False}))


if __name__ == '__main__':
    main()
