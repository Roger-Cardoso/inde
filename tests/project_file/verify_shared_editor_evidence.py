"""Verify EDITOR-02 sources, local test receipts and the delivered native package."""
import argparse
import hashlib
import json
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[2]
E=ROOT/'docs/validacao/evidencias-editor-vistas-compartilhadas-02'
def sha(path):
    digest=hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda:stream.read(1024*1024),b''):digest.update(block)
    return digest.hexdigest()
def main():
    args=argparse.ArgumentParser();args.add_argument('--pacote',action='store_true');args=args.parse_args()
    m=json.loads((E/'manifesto.json').read_text())
    assert m['format']=='INDE-SHARED-EDITOR-02-1'
    for base,group in [(ROOT,m['sources']),(E,m['evidence'])]:
        for name,digest in group.items():
            path=base/name
            assert path.is_file() and not path.is_symlink() and path.resolve().is_relative_to(base),name
            assert sha(path)==digest,name
    for field in ['native','archive']:
        assert sha(ROOT/m[field]['path'])==m[field]['sha256'],field
    # The full run timed out only in loopback GitHub. Require its clean CTest
    # rerun as well as all 88 other uniquely numbered approvals.
    ctest=(E/'ctest-release.log').read_text()
    passed=re.findall(r'^\s*\d+/89 Test\s+#(\d+):.*\bPassed\b',ctest,re.M)
    assert len(passed)==88 and {int(v) for v in passed}==set(range(1,90))-{37}
    assert '37 - inde_github_native_tests (Timeout)' in ctest
    retry=(E/'ctest-github-isolado.log').read_text()
    assert re.search(r'Test\s+#37: inde_github_native_tests.*Passed',retry)
    assert re.search(r'100% tests passed(?:, 0 tests failed)? out of 1',retry)
    shared=json.loads((E/'compartilhadas/resultado.json').read_text())['passed']
    assert len(shared)>=90 and len(set(shared))==len(shared)
    assert sum(s.startswith('Cabecalhos e reordenacao simultaneos ') for s in shared)==20
    assert sum(s.startswith('Leitura limpa preserva documento e vistas ') for s in shared)==20
    assert sum(s.startswith('Mover bloco real preserva identidade ') for s in shared)==10
    for label in ['Enter seguido de digitacao imediata escreve no paragrafo novo',
                  'Desfazer linha pelo botao comum preserva a ultima escrita',
                  'Refazer e desfazer linha permanecem no historico da composicao',
                  'SQLite e referencias integros apos salvar e reabrir']:
        assert label in shared,label
    counts={}
    for folder,count in [('keys',35),('hierarchy',23),('refill',24),('positions',26),('chrome',61)]:
        result=json.loads((E/f'validacoes/{folder}/resultado.json').read_text())['passed']
        assert len(result)==count and len(set(result))==count,folder
        counts[folder]=count
    native=(E/'native.log').read_text()
    assert re.search(r'Ran 4 tests',native) and re.search(r'^OK$',native,re.M)
    package=json.loads((E/'pacote/resultado.json').read_text())['passed']
    assert len(package)==6
    fluency=json.loads((E/'fluidez-isolada/fluency.json').read_text())
    assert fluency['normal_exit'] and fluency['saved_text_exact']
    assert any(s['paragraphs']==200 for s in fluency['samples'])
    unchanged=json.loads((E/'nucleo-preservado.json').read_text())
    assert len(unchanged)==5 and all(v['unchanged'] and sha(ROOT/k)==v['sha256'] for k,v in unchanged.items())
    for file in ['cpp/object_native_ui.cpp','cpp/writing_narrative_sections.cpp','cpp/writing_object_integration.cpp']:
        assert not re.search(r'\b(move_narrative_section|move_block_to_narrative_position)\s*\(', (ROOT/file).read_text())
    assert m['remote_ci_executed'] is False and m['section_commands_exposed'] is False and m['schema_changed'] is False
    generated=json.loads((E/'geracao-deterministica.json').read_text())
    assert generated['identical'] and all(sha(ROOT/k)==v for k,v in generated['files'].items())
    installed=0
    if args.pacote:
        folder=ROOT/m['package_directory']
        assert sha(folder/'bin/inde-especial')==m['native']['sha256']
        for name,digest in json.loads((folder/'MANIFESTO.json').read_text())['files'].items():
            assert sha(folder/name)==digest,name
            installed+=1
    print(json.dumps({'valid':True,'sources':len(m['sources']),'evidence_files':len(m['evidence']),
                      'native_tests':89,'shared_checks':len(shared),'graphical_regressions':counts,
                      'native_integration_tests':4,'installed_checks':6,'installed_hashes':installed,
                      'remote_ci_executed':False,'section_commands_exposed':False}))
if __name__=='__main__':main()
