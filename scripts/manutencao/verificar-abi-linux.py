#!/usr/bin/env python3
"""Inspect native ELF requirements without executing the program or changing Linux."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys

BASELINES = {
    'ubuntu-24.04': {'GLIBC': '2.39', 'GLIBCXX': '3.4.32', 'CXXABI': '1.3.14'},
    'debian-12': {'GLIBC': '2.36', 'GLIBCXX': '3.4.30', 'CXXABI': '1.3.13'},
}


def version(value):
    return tuple(map(int, value.split('.')))


def inspect(binary, baseline=None):
    result = subprocess.run(['readelf', '--version-info', '--', str(binary)],
                            check=True, capture_output=True, text=True,
                            env={'PATH': '/usr/bin:/bin', 'LC_ALL': 'C'})
    symbols = re.findall(r'\b(GLIBCXX|GLIBC|CXXABI)_([0-9]+(?:\.[0-9]+)+)', result.stdout)
    required = {kind: max((v for k, v in symbols if k == kind), key=version)
                for kind in ('GLIBC', 'GLIBCXX', 'CXXABI') if any(k == kind for k, _ in symbols)}
    if not required:
        raise ValueError('O arquivo não apresenta os requisitos ELF dinâmicos esperados.')
    failures = [f'{kind}_{value} excede {kind}_{BASELINES[baseline][kind]}'
                for kind, value in required.items()
                if baseline and version(value) > version(BASELINES[baseline][kind])]
    return {'binary': str(binary), 'baseline': baseline, 'required': required,
            'passed': not failures, 'failures': failures}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base', choices=BASELINES)
    parser.add_argument('binarios', nargs='+', type=Path)
    args = parser.parse_args()
    reports = [inspect(path, args.base) for path in args.binarios]
    print(json.dumps(reports, ensure_ascii=False, indent=2))
    return 0 if all(r['passed'] for r in reports) else 1


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit('Não foi possível conferir a ABI: ' + str(error))
