"""Public package manifest compatible with the local UniLit Studio workflow."""

import hashlib
import json
from pathlib import PurePosixPath


MARKER = '.literature-publicacao.json'
REQUIRED = {
    'index.html', 'privacidade.html', 'home/index.html', 'catalogo.json',
    'configuracao-site.json', 'CNAME', 'geracao.json', 'comentarios-manifesto.json',
}
PUBLIC_SUFFIXES = {'.html', '.css', '.js', '.json', '.svg', '.png', '.jpg',
                   '.jpeg', '.webp', '.gif', '.ico', '.woff', '.woff2', '.ttf', '.otf', '.txt'}
PRIVATE_DIRECTORIES = {'autoria', 'node_modules', '__pycache__', 'backend',
                       'scripts', 'tests', 'exports'}
PRIVATE_FILES = {'editorial.json', 'comments-admin.json', 'publicacao-studio.json', 'comentarios-privados.json'}


def public_path(name):
    path = PurePosixPath(name)
    if name in {'CNAME', '.nojekyll'}:
        return True
    return (
        all(not part.startswith('.') and part not in PRIVATE_DIRECTORIES
            for part in path.parts)
        and '\\' not in name
        and path.name not in PRIVATE_FILES
        and path.suffix.lower() in PUBLIC_SUFFIXES
    )


def manifest(output):
    files = {}
    for path in sorted(output.rglob('*')):
        name = path.relative_to(output).as_posix()
        if path.is_symlink():
            raise ValueError('Vínculo simbólico na publicação: ' + name)
        if not path.is_file() or name == MARKER:
            continue
        if not public_path(name):
            raise ValueError('Arquivo fora do contrato do UniLit: ' + name)
        with path.open('rb') as stream:
            files[name] = hashlib.file_digest(stream, 'sha256').hexdigest()
    missing = REQUIRED - files.keys()
    if missing:
        raise ValueError('Pacote do Site incompleto: ' + ', '.join(sorted(missing)))
    checksum = hashlib.sha256(
        json.dumps(files, sort_keys=True, separators=(',', ':')).encode()
    ).hexdigest()
    return {'schema_version': 1, 'arquivos': files, 'conteudo_sha256': checksum}
