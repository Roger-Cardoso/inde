"""Check the retained sources, outcomes and hashes of the local P5-D9 cut."""
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EVIDENCE = ROOT / 'docs/validacao/evidencias-p5-d9'


def need(condition, message):
    if not condition:
        raise ValueError(message)


def main():
    record = json.loads((EVIDENCE/'manifesto.json').read_text())
    need(record['format'] == 'INDE-P5-D9-EVIDENCE-1', 'Formato desconhecido')
    total = 0
    for group in ['sources', 'evidence']:
        for name, digest in record[group].items():
            path = ROOT/name
            need(path.is_file() and not path.is_symlink() and path.resolve().is_relative_to(ROOT), 'Caminho inválido: '+name)
            need(hashlib.sha256(path.read_bytes()).hexdigest() == digest, 'Hash diferente: '+name)
            total += 1
    need('100% tests passed out of 86' in (EVIDENCE/'nativo-completo.txt').read_text(), 'Suíte nativa incompleta')
    need('32 checks OK' in (EVIDENCE/'nativo-completo-detalhado.txt').read_text(), 'Verificações de importação incompletas')
    need('100% tests passed out of 5' in (EVIDENCE/'sanitizers-final.txt').read_text(), 'Instrumentação incompleta')
    expected = record['graphical_cases']
    need(len(expected) == len(set(expected)) == 50, 'Casos gráficos inválidos')
    for scene in ['session', 'confirmation', 'operations', 'preparation']:
        found = []
        for line in (EVIDENCE/'gtk-entrega'/(scene+'.txt')).read_text().splitlines():
            if line.startswith('INDE-GTK-CHECKPOINT '):
                found.extend(json.loads(line.removeprefix('INDE-GTK-CHECKPOINT ')))
        need(found == [case for case in expected if case.startswith(scene[0].upper())], 'Checkpoints incompletos: '+scene)
    file_only = json.loads((EVIDENCE/'interface-resultado.json').read_text())['passed']
    need(len(file_only) == 14, 'Percurso de arquivo único incompleto')
    comic = json.loads((EVIDENCE/'comic-resultado.json').read_text())['passed']
    need(len(comic) == 8, 'Percurso Comic incompleto')
    demo = json.loads((EVIDENCE/'demo-resultado.json').read_text())
    need(demo['native_window'] and demo['keyboard_save'] and demo['keyboard_quit'] and demo['verified_single_file'], 'Lançador normal não aprovado')
    for name, count in [('obj01-gtk.txt', 4),
                        ('planejamento-gtk-com-janelas.txt', 3),
                        ('entrada-real.txt', 3),
                        ('sessao-publicacao-final.txt', 4),
                        ('fontes-matematica.txt', 1)]:
        log = (EVIDENCE/name).read_text()
        need(f'Ran {count} test' in log and '\nOK\n' in log and
             'FAILED (' not in log and 'skipped=' not in log,
             'Regressão incompleta: '+name)
    for name in ['fluency.json', 'reordering.json']:
        outcome = json.loads((EVIDENCE/'entrada-real'/name).read_text())
        need(outcome['normal_exit'] and outcome['saved_text_exact'],
             'Leitura do arquivo salvo incompleta: '+name)
    print(json.dumps({'format': record['format'], 'hashes_checked': total,
                      'native_passed': 86, 'import_checks': 32,
                      'graphical_passed': 50, 'file_only_checks': 14,
                      'comic_checks': 8, 'valid': True,
                      'remote_ci_executed': record['remote_ci_executed']}))


if __name__ == '__main__':
    main()
