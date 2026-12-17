"""Read-only checks of SN-03 keyboard evidence and the compiled delivery."""
import hashlib,json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
E=ROOT/'docs/validacao/evidencias-secoes-sn03-teclado'
def main():
    m=json.loads((E/'manifesto.json').read_text());assert m['format']=='INDE-NARRATIVE-KEYBOARD-SN03-1'
    count=0
    for group in ['sources','evidence']:
        for name,digest in m[group].items():
            p=ROOT/name;assert p.is_file() and not p.is_symlink() and p.resolve().is_relative_to(ROOT),name
            assert hashlib.sha256(p.read_bytes()).hexdigest()==digest,name
            count+=1
    assert '119 narrative section checks OK' in (E/'core.txt').read_text()
    assert re.search(r'100% tests passed(?:, 0 tests failed)? out of 87',(E/'ctest-inicial.txt').read_text())
    final=(E/'ctest.txt').read_text()
    assert '99% tests passed, 1 tests failed out of 87' in final and '37 - inde_github_native_tests (Failed)' in final
    assert 'timed out after 30 seconds' in final
    assert re.search(r'100% tests passed(?:, 0 tests failed)? out of 1',(E/'github-recheck.txt').read_text())
    publication=json.loads((E/'publicacao.json').read_text());assert publication['passed'] and len(publication['checks'])==15
    for directory,expected in [('gtk-regressao',37),('gtk-teclado',17),('pacote-teclado',17)]:
        passed=json.loads((E/directory/'resultado.json').read_text())['passed']
        assert len(passed)==expected and len(set(passed))==expected,directory
    keys=json.loads((E/'pacote-teclado/resultado.json').read_text())['passed']
    assert 'Enter mantem contexto e leva foco real ao novo paragrafo' in keys
    assert 'Apagar paragrafo vazio nao remove a secao' in keys
    assert 'Enter na especialidade Texto conserva a mesma jurisdicao' in keys
    for level in range(1,4):assert f'Backspace incorpora nivel {level} sem apagar texto nem secoes' in keys
    packet=json.loads((E/'pacote/resultado.json').read_text());assert len(packet['passed'])==6 and packet['manifest_files']>100
    delivery=m['delivery'];folder=ROOT/delivery['directory']
    assert hashlib.sha256((folder/'bin/inde-especial').read_bytes()).hexdigest()==delivery['elf_sha256']
    assert hashlib.sha256((ROOT/delivery['archive']).read_bytes()).hexdigest()==delivery['archive_sha256']
    print(json.dumps({'valid':True,'hashes_checked':count,'core_checks':119,'native_initial_passed':87,'native_final_passed':86,'native_total':87,'failed_group_recheck_passed':1,
                      'graphical_regression':37,'keyboard_checks':17,'installed_keyboard_checks':17,
                      'delivery_checks':6,'remote_ci_executed':False}))
if __name__=='__main__':main()
