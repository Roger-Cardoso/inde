"""Read-only verification of compact narrative headers and implicit inheritance."""
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EVIDENCE = ROOT / 'docs/validacao/evidencias-secoes-sn01-compacto'


def main():
    manifest = json.loads((EVIDENCE / 'manifesto.json').read_text())
    if manifest['format'] != 'INDE-NARRATIVE-SECTIONS-SN01-COMPACT-1':
        raise ValueError('Formato desconhecido')
    checked = 0
    for group in ['sources', 'evidence']:
        for name, digest in manifest[group].items():
            path = ROOT / name
            if path.is_symlink() or not path.is_file() or not path.resolve().is_relative_to(ROOT):
                raise ValueError('Caminho inválido: ' + name)
            if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
                raise ValueError('Hash divergente: ' + name)
            checked += 1
    if '65 narrative section checks OK' not in (EVIDENCE / 'core.txt').read_text():
        raise ValueError('Núcleo incompleto')
    full = (EVIDENCE / 'ctest.txt').read_text()
    if '99% tests passed, 1 tests failed out of 87' not in full or '33 - inde_project_file_desktop_tests (Failed)' not in full:
        raise ValueError('Resultado inicial da suíte diverge do registro')
    if '100% tests passed out of 1' not in (EVIDENCE / 'desktop-recheck.txt').read_text():
        raise ValueError('Repetição do desktop incompleta')
    passed = json.loads((EVIDENCE / 'gtk/resultado.json').read_text())['passed']
    required = {
        'Tres campos de contexto alinhados em uma unica linha',
        'Cabecalho sem botoes Herdar Encerrar ou X',
        'Backspace na primeira linha remove somente a secao e preserva a prosa',
        'Focar sem editar mantem a heranca automatica',
        'Editar o campo herdado cria independencia sem botao',
        'Remover secao promove os filhos e reconecta os campos herdados',
        'Remover raiz conserva prosa e valores independentes dos filhos',
    }
    if len(passed) != 30 or len(passed) != len(set(passed)) or not required.issubset(passed):
        raise ValueError('Percurso gráfico incompleto')
    publication = json.loads((EVIDENCE / 'publicacao.json').read_text())
    if not publication['passed'] or len(publication['checks']) != 15:
        raise ValueError('Publicação incompleta')
    print(json.dumps({'format': manifest['format'], 'hashes_checked': checked,
                      'native_initial_passed': 86, 'native_initial_total': 87,
                      'native_failed_recheck_passed': 1, 'core_checks': 65,
                      'graphical_checks': 30, 'publication_checks': 15,
                      'remote_ci_executed': False, 'valid': True}))


if __name__ == '__main__':
    main()
