#!/usr/bin/env python3
"""Monta um candidato Linux relocável, sem registrar nada no desktop pessoal."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tarfile
import tempfile


def run(*args, **kwargs):
    return subprocess.run([str(a) for a in args], check=True, **kwargs)


def sha256_file(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=Path('build-nativo'))
    parser.add_argument('--saida', type=Path, required=True)
    parser.add_argument('--base-linux', choices=('ubuntu-24.04', 'debian-12'), required=True,
                        help='Base mínima verificada para os requisitos do executável')
    parser.add_argument('--demo-secoes', type=Path,
                        help='Projeto fictício .inde, incluído como modelo de teste isolado')
    parser.add_argument('--corte-secoes', default='SN-02')
    parser.add_argument('--roteiro-secoes', type=Path)
    args = parser.parse_args()
    build = args.build.resolve()
    destination = args.saida.resolve()
    if destination.exists():
        parser.error('O arquivo de saída já existe; escolha um caminho novo.')
    demo = args.demo_secoes.resolve() if args.demo_secoes else None
    if demo and (not demo.is_file() or demo.suffix != '.inde'):
        parser.error('A demonstração deve ser um arquivo único .inde existente.')
    guide = args.roteiro_secoes.resolve() if args.roteiro_secoes else Path(__file__).resolve().parents[2] / 'docs/roteiros/SECOES-NARRATIVAS-SN-02.md'
    if demo and not guide.is_file():
        parser.error('O roteiro de demonstração deve existir.')
    # Refuse a compiler/runtime newer than the advertised distribution before
    # installing or creating a package. This only inspects ELF metadata.
    abi_checker = Path(__file__).with_name('verificar-abi-linux.py')
    abi = json.loads(subprocess.check_output([
        sys.executable, str(abi_checker), '--base', args.base_linux,
        str(build / 'inde-especial'), str(build / 'inde_web_bridge')], text=True))
    # Required desktop gate includes actual installed service diagnostics.
    run('cmake', '--build', build, '--target', 'inde_distribution_checks', '-j2')
    with tempfile.TemporaryDirectory(prefix='inde-pacote-') as temporary:
        root = Path(temporary)
        stage = root / 'stage'
        prefix = Path('/opt/inde')
        run('cmake', '--install', build, '--prefix', prefix,
            env=dict(os.environ, DESTDIR=str(stage)))
        installed = stage / prefix.relative_to('/')
        name = 'INDE-linux-' + platform.machine() + '-candidato'
        package = root / name
        installed.rename(package)
        (package / 'LEIA-ME.txt').write_text(
            'INDE — candidato Linux para conferência local\n\n'
            'Extraia a pasta inteira. No terminal dessa pasta, confira:\n'
            '  ./bin/inde --verificar-servicos\n'
            'Depois abra o aplicativo:\n'
            '  ./bin/inde\n\n'
            'Comentários: Publicação → Edição e Catálogo do Site → Serviços.\n'
            'Conecte sua conta e prepare a instalação ou a reconexão.\n'
            'GitHub: use a aba GitHub para conectar, escolher repo e branch;\n'
            'no Catálogo, prepare, compare e confirme o envio do Site.\n'
            'Cada computador autoriza sua própria conexão; tokens não são\n'
            'transportados no Projeto ou neste pacote. O cliente OAuth incluído\n'
            'permanece privado aos membros autorizados da conta de cadastro.\n\n'
            'Requer Python 3, GTKmm 4.8+, libsoup 3, libsecret, xdg-utils, zip,\n'
            'as bibliotecas nativas indicadas em BIBLIOTECAS.json e um desktop\n'
            'com Secret Service. O cofre poderá pedir desbloqueio ao conectar.\n'
            'As bibliotecas do desktop não estão embutidas. ICU privada, quando\n'
            'incluída, consta em BIBLIOTECAS.json e acompanha a licença. O candidato\n'
            'foi montado no sistema registrado em BIBLIOTECAS.json; não presume\n'
            'compatibilidade com distribuições anteriores ou outros sistemas.\n\n'
            'A extração não registra o aplicativo no menu nem escolhe o padrão\n'
            'de arquivos .inde. Os metadados estão em share para o empacotador.\n'
            'Não requer Codex, Node, Wrangler, MCP, gh ou git no fluxo nativo.\n'
            'Não contém projetos autorais, perfis ou credenciais.\n'
            'Aceite humano, instalação em outro computador e rodada global\n'
            'continuam pendentes. Não constitui release pública.\n', encoding='utf-8')
        if demo:
            shutil.copyfile(demo, package / 'DEMONSTRACAO.inde')
            shutil.copyfile(guide, package / 'ROTEIRO.md')
            (package / 'Abrir-INDE-Seções').write_text('''#!/usr/bin/env python3
"""Open the compiled native candidate with a fresh synthetic project/profile."""
import os
from pathlib import Path
import shutil
import sys
import tempfile

if len(sys.argv) != 1:
    raise SystemExit('Esta entrada abre somente a demonstração. Para outros projetos, use bin/inde.')
base = Path(__file__).resolve().parent
tests = base / 'testes'
tests.mkdir(exist_ok=True)
run = Path(tempfile.mkdtemp(prefix='secoes-', dir=tests))
project = run / 'Projeto.inde'
shutil.copyfile(base / 'DEMONSTRACAO.inde', project)
env = dict(os.environ)
for key, leaf in [('XDG_CONFIG_HOME', 'config'), ('XDG_DATA_HOME', 'dados'),
                  ('XDG_STATE_HOME', 'estado'), ('XDG_CACHE_HOME', 'cache')]:
    env[key] = str(run / 'perfil' / leaf)
print('INDE nativo já compilado — cópia fictícia de teste:', project, flush=True)
launcher = base / 'bin' / 'inde'
os.execve(launcher, [str(launcher), str(project)], env)
''', encoding='utf-8')
            (package / 'Abrir-INDE-Seções').chmod(0o755)
            original = (package / 'LEIA-ME.txt').read_text()
            steps = (
                'Abra Escrita → Dividir e unir — laboratório → Seções Narrativas.\n'
                'Posicione o cursor no início do segundo parágrafo, clique com\n'
                'botão direito no primeiro cabeçalho e escolha Dividir no cursor.\n'
                'Revise a prévia; confirme, desfaça/refaça. No mesmo menu, use\n'
                'Unir à próxima seção e compare as duas políticas de contexto.\n'
                if args.corte_secoes == 'SN-02' else
                'Abra Escrita → Teclado — seções → Seções Narrativas.\n'
                'No início de Solto., Backspace incorpora à Base, depois Filha\n'
                'e Profunda. Enter cria parágrafos na seção. Alt+↑/↓ reordena\n'
                'o bloco, permitindo entrar e sair das seções. Veja ROTEIRO.md.\n')
            if args.corte_secoes in ('EDITOR-03','EDITOR-04','EDITOR-05'):
                steps = (
                    'Abra Escrita → A casa da avó — composição.\n'
                    'Manuscrito mostra as organizações; Texto reúne parágrafo,\n'
                    'réguas e preparação de saída. Use o clique direito nos objetos.\n'
                    'Ctrl+arrastar move um objeto flutuante; Ctrl+Shift+arrastar\n'
                    'redimensiona. Escape cancela. Veja ROTEIRO.md e seus limites.\n')
                if args.corte_secoes == 'EDITOR-05':
                    steps = ('Abra Escrita → Manuscrito de performance. Role deixando o cursor\n'
                             'para trás e alterne Leitura limpa, especialidades, faixa e ferramentas.\n'
                             'Abra Impressão/HTML e volte à escrita; teste vazios, histórico e ordem.\n'
                             'Notas de performance permite conferir a ida e volta entre documentos.\n'
                             'Cada abertura usa uma cópia fictícia e perfil novos. Veja ROTEIRO.md.\n')
                if args.corte_secoes == 'EDITOR-04':
                    steps = ('Abra Escrita → Conversa — marcações. Selecione um trecho e clique\n'
                             'direito: Novo elemento cria e vincula uma ficha. Ctrl+M abre os tipos.\n'
                             'Use Voltar para trocar o tipo, escolha nomes/pseudônimos e a fala\n'
                             'Respondendo a. Passe o ponteiro pelas marcações. Veja ROTEIRO.md.\n')
                shutil.copyfile(package / 'Abrir-INDE-Seções', package / 'Abrir-INDE-Editor')
                (package / 'Abrir-INDE-Editor').chmod(0o755)
            if args.corte_secoes in ('SN-04', 'SN-05', 'SN-06', 'SN-07'):
                steps += (
                    'Confira também os documentos Subseção parcial — movimento e\n'
                    'Movimento — subseção removida. Ctrl+Tab percorre os campos do\n'
                    'cabeçalho; Ctrl+Shift+Tab faz o caminho inverso. As subseções\n'
                    'aparecem diretamente sob seus pais na árvore.\n')
            if args.corte_secoes in ('SN-05', 'SN-06', 'SN-07'):
                steps += (
                    'No documento Limite final — seções, posicione o cursor em\n'
                    'Solto. e pressione Alt+↓ três vezes: sai da Profunda, da\n'
                    'Filha e da Base, ficando órfão no fim do documento.\n')
            if args.corte_secoes in ('SN-06', 'SN-07'):
                steps += (
                    'Em Pai sem texto próprio, Alt+↑ em Dentro. passa primeiro\n'
                    'ao Pai sem prosa. Cabeçalhos sem escrita própria têm uma\n'
                    'entrada para escrever diretamente na seção escolhida.\n')
            if args.corte_secoes == 'SN-07':
                steps += (
                    'Em Último bloco — seção ou Último bloco — subseção, mova\n'
                    'Alvo. para fora com Alt+setas. A origem recebe um vazio\n'
                    'novo e os vizinhos conservam seu pertencimento.\n')
            (package / 'LEIA-ME.txt').write_text(
                f'INDE — candidato nativo {args.corte_secoes}\n\n'
                + ('Abra ./Abrir-INDE-Editor. O programa já está compilado.\n'
                 if args.corte_secoes in ('EDITOR-03','EDITOR-04','EDITOR-05') else
                 'Abra ./Abrir-INDE-Seções. O programa já está compilado.\n')
                + 'Cada abertura cria uma cópia fictícia e um perfil novo em testes/.\n'
                + steps +
                'O arquivo DEMONSTRACAO.inde é apenas o modelo e não é editado.\n'
                'Para retomar uma cópia, abra bin/inde testes/<pasta>/Projeto.inde.\n'
                'O ELF nativo é bin/inde-especial; bin/inde prepara seus recursos.\n'
                'Para seus próprios projetos, a entrada normal continua bin/inde.\n\n'
                + original, encoding='utf-8')
        if demo and args.corte_secoes == 'IR-01':
            second=demo.parent/'OUTRO-PROJETO.inde'
            dictionary=demo.parent/'dictionaries.json'
            if not second.is_file() or not dictionary.is_file():
                raise RuntimeError('IR-01 requer o segundo projeto e o dicionário fictícios.')
            shutil.copyfile(second,package/second.name)
            shutil.copyfile(dictionary,package/dictionary.name)
            launcher=Path(__file__).resolve().parents[2]/'scripts/demos/abrir-implementacao-reparo.py'
            shutil.copyfile(launcher,package/'Abrir-INDE-Implementacao-e-Reparo')
            (package/'Abrir-INDE-Implementacao-e-Reparo').chmod(0o755)
            (package/'Abrir-INDE-Seções').unlink()
            (package/'LEIA-ME.txt').write_text(
                'INDE — Implementação e Reparo IR-01 · candidato de compatibilidade Linux\n\n'
                'Abra ./Abrir-INDE-Implementacao-e-Reparo para testar os dados fictícios.\n'
                'A primeira abertura cria cópias e um perfil isolado; as seguintes retomam a mesma execução.\n'
                'Use --nova para começar outro teste, ou --outro-projeto para conferir o isolamento.\n'
                'F2 ou clique na roda do mouse abre e fecha o navegador. Girar a roda continua rolando.\n'
                'F2 → 3 → 1 abre a Biblioteca; escolha A ponte.\n'
                'F2 → 2 → 2 abre Personagens e mundo; procure Lia e pressione Enter.\n'
                'F2 → 0 retoma a origem. Abas e instrumentos ficam visíveis diretamente nas páginas. F2 → I é um acesso alternativo.\n'
                'Salve com Ctrl+S, encerre e abra novamente para conferir a retomada.\n'
                'Leia ROTEIRO.md para fórmulas, objetos, previsões, mapas e limites.\n\n'
                'O executável nativo está em bin/inde-especial; bin/inde abre projetos normalmente.\n'
                'Os modelos fictícios não são editados pelo lançador. Não contém projetos autorais, perfis ou credenciais.\n\n'
                + original,encoding='utf-8')
        dependencies = {}
        for path in ('bin/inde-especial', 'share/inde/build-nativo/inde_web_bridge'):
            output = run('ldd', package / path, capture_output=True, text=True).stdout
            if 'not found' in output:
                raise RuntimeError('Biblioteca ausente na montagem: ' + output)
            dependencies[path] = sorted({line.strip().split()[0]
                                         for line in output.splitlines() if line.strip()})
        baseline = platform.freedesktop_os_release()
        (package / 'BIBLIOTECAS.json').write_text(json.dumps({
            'architecture': platform.machine(), 'build_system': baseline,
            'libc': list(platform.libc_ver()), 'linked_libraries': dependencies,
            'linux_baseline': args.base_linux, 'binary_requirements': abi,
            'runtime_additions': ['Python 3', 'libsecret-1.so.0', 'xdg-open', 'zip', 'Secret Service'],
            'libraries_bundled': (package / 'lib/inde/libicuuc.so.74').is_file(),
            'private_runtime': ['ICU 74.2'] if (package / 'lib/inde/libicuuc.so.74').is_file() else []}, indent=2, ensure_ascii=False) + '\n')
        files = {}
        for path in sorted(package.rglob('*')):
            if path.is_symlink():
                raise RuntimeError('Revisar link simbólico antes de distribuir: ' + str(path))
            if path.is_file():
                files[str(path.relative_to(package))] = sha256_file(path)
        (package / 'MANIFESTO.json').write_text(json.dumps({
            'kind': 'local_linux_candidate', 'global_round': 'deferred',
            'credentials_included': False, 'files': files}, indent=2, ensure_ascii=False) + '\n')
        destination.parent.mkdir(parents=True, exist_ok=True)
        # Exclusive creation prevents overwriting an earlier candidate.
        with destination.open('xb') as stream:
            # Local test candidates prioritize turnaround; every uncompressed
            # file is still covered by MANIFESTO.json and the installed gate.
            with tarfile.open(fileobj=stream, mode='w:gz', compresslevel=1) as archive:
                archive.add(package, arcname=name)
        digest = sha256_file(destination)
        receipt = {'archive': str(destination), 'sha256': digest, 'file_count': len(files),
                   'global_round': 'deferred', 'desktop_registered': False,
                   'credentials_included': False}
        destination.with_suffix(destination.suffix + '.json').write_text(json.dumps(receipt, indent=2) + '\n')
        print(json.dumps(receipt), flush=True)


if __name__ == '__main__':
    main()
