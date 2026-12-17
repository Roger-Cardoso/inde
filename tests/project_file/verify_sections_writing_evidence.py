"""Check retained evidence for automatic narrative sections and empty scopes."""
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EVIDENCE = ROOT / 'docs/validacao/evidencias-secoes-sn01-escrita'


def main():
    manifest = json.loads((EVIDENCE / 'manifesto.json').read_text())
    if manifest['format'] != 'INDE-NARRATIVE-SECTIONS-SN01-WRITING-1':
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
    if '56 narrative section checks OK' not in (EVIDENCE / 'core.txt').read_text():
        raise ValueError('Núcleo incompleto')
    passed = json.loads((EVIDENCE / 'gtk/resultado.json').read_text())['passed']
    required = {
        'Primeiro Enter cria uma secao sem cadastro',
        'Enter escrever apagar e voltar ao paragrafo vazio conserva secao editavel',
        'Apagar separador conserva ambos os cabecalhos e a arvore editavel',
        'Herdar conserva a redacao recem digitada e atualiza o valor efetivo',
        'Arquivo salvo conserva pertencimento e recusa captura fora do escopo',
        'Restauracao permite escrever sem duplicar a secao preservada',
    }
    if len(passed) != 22 or len(passed) != len(set(passed)) or not required.issubset(passed):
        raise ValueError('Percurso gráfico incompleto')
    saved = json.loads((EVIDENCE / 'saved-document.json').read_text())
    if len(saved['semantics']['annotations']) != 4 or any(a['state'] != 'resolved' for a in saved['semantics']['anchors']):
        raise ValueError('Seções salvas com dados ausentes ou limites indisponíveis')
    publication = json.loads((EVIDENCE / 'publicacao.json').read_text())
    if not publication['passed'] or len(publication['checks']) != 15:
        raise ValueError('Publicação incompleta')
    print(json.dumps({'format': manifest['format'], 'hashes_checked': checked,
                      'native_passed': 87, 'core_checks': 56,
                      'graphical_checks': 22, 'publication_checks': 15,
                      'remote_ci_executed': False, 'valid': True}))


if __name__ == '__main__':
    main()
