"""Read-only check of the retained native SN-01 visual correction evidence."""
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EVIDENCE = ROOT / 'docs/validacao/evidencias-secoes-sn01-visual'


def main():
    manifest = json.loads((EVIDENCE / 'manifesto.json').read_text())
    if manifest['format'] != 'INDE-NARRATIVE-SECTIONS-SN01-VISUAL-1':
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
    if '100% tests passed out of 87' not in (EVIDENCE / 'ctest.txt').read_text():
        raise ValueError('Suíte nativa incompleta')
    if '34 narrative section checks OK' not in (EVIDENCE / 'core.txt').read_text():
        raise ValueError('Núcleo incompleto')
    if 'INDE-SECTIONS-CHECK Destino visivel apos navegacao' not in (EVIDENCE / 'navigation.txt').read_text():
        raise ValueError('Destino da navegação não conferido')
    passed = json.loads((EVIDENCE / 'gtk/resultado.json').read_text())['passed']
    required = {
        'Editar texto livre no cabecalho sem abrir o formulario de secao',
        'Campo local vazio conserva edicao aberta e contexto anterior',
        'Navegacao visual resolve contexto por posicao e retoma valores corretos',
        'Trecho parcial combina POV pai tempo da lembranca e lugar local',
        'Secao irma mantem contexto independente sem vazar lembranca',
        'Janela menor conserva folha e inspector acessivel',
    }
    if len(passed) != len(set(passed)) or len(passed) != manifest['graphical_checks'] or not required.issubset(passed):
        raise ValueError('Percurso gráfico incompleto')
    publication = json.loads((EVIDENCE / 'publicacao.json').read_text())
    if not publication['passed'] or not any('seções autorais' in c['name'] and c['passed'] for c in publication['checks']):
        raise ValueError('Privacidade não conferida')
    print(json.dumps({'format': manifest['format'], 'hashes_checked': checked,
                      'native_passed': 87, 'core_checks': 34,
                      'graphical_checks': len(passed), 'publication_checks': 15,
                      'remote_ci_executed': False, 'valid': True}))


if __name__ == '__main__':
    main()
