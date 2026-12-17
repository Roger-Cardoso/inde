"""Read-only verification of the SN-02 sources, native evidence and delivery."""
import hashlib
import json
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[2]
EVIDENCE=ROOT/'docs/validacao/evidencias-secoes-sn02-estrutura'

def main():
    manifest=json.loads((EVIDENCE/'manifesto.json').read_text())
    assert manifest['format']=='INDE-NARRATIVE-SECTIONS-SN02-STRUCTURE-1'
    count=0
    for group in ['sources','evidence']:
        for name,digest in manifest[group].items():
            path=ROOT/name
            assert path.is_file() and not path.is_symlink() and path.resolve().is_relative_to(ROOT),name
            assert hashlib.sha256(path.read_bytes()).hexdigest()==digest,name
            count+=1
    assert '95 narrative section checks OK' in (EVIDENCE/'core.txt').read_text()
    native=(EVIDENCE/'ctest.txt').read_text()
    assert re.search(r'100% tests passed(?:, 0 tests failed)? out of 87',native)
    gui=json.loads((EVIDENCE/'gtk/resultado.json').read_text())['passed']
    required={
        'Cancelar divisao preserva texto e agrupamentos',
        'Divisao real preserva a prosa e cria outra secao na fronteira escolhida',
        'Desfazer e refazer divisao restauram as mesmas identidades',
        'Cancelar uniao conserva contextos e estrutura',
        'Uniao preserva a segunda identidade e seu contexto como passagem interna',
        'Uniao com heranca promove filhos e retira somente o segundo agrupamento',
        'Arquivo unico reaberto conserva a uniao, a prosa e os filhos promovidos',
    }
    assert len(gui)==37 and len(set(gui))==37 and required.issubset(gui)
    publication=json.loads((EVIDENCE/'publicacao.json').read_text())
    assert publication['passed'] and len(publication['checks'])==15
    package=json.loads((EVIDENCE/'pacote/resultado.json').read_text())
    assert len(package['passed'])==6 and package['manifest_files']>100
    delivery=manifest['delivery']
    artifact=ROOT/delivery['directory']
    assert hashlib.sha256((artifact/'bin/inde-especial').read_bytes()).hexdigest()==delivery['elf_sha256']
    assert hashlib.sha256((ROOT/delivery['archive']).read_bytes()).hexdigest()==delivery['archive_sha256']
    print(json.dumps({'valid':True,'hashes_checked':count,'native_tests':87,
                      'core_checks':95,'graphical_checks':37,'publication_checks':15,
                      'delivery_checks':6,'remote_ci_executed':False}))

if __name__=='__main__':main()
