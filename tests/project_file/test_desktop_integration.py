"""Use real MIME/desktop databases and Gio dispatch in private XDG directories.

The dispatch probe replaces only a synthetic checkout's binary. No GTK window,
author project, user association, or global database is opened or modified.
"""
import importlib.util
import json
import os
from pathlib import Path
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

BASE = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('inde_desktop', BASE / 'scripts/manutencao/integrar-desktop.py')
desktop = importlib.util.module_from_spec(spec)
spec.loader.exec_module(desktop)
CLI = Path(sys.argv.pop(1)).resolve() if len(sys.argv) > 1 else BASE / 'build-p5/inde_project_file'


class DesktopIntegration(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='inde-desktop-')
        self.root = Path(self.temp.name)
        self.data = self.root / 'data'
        self.env = dict(os.environ, XDG_DATA_HOME=str(self.data),
                        XDG_CONFIG_HOME=str(self.root / 'config'),
                        XDG_STATE_HOME=str(self.root / 'state'),
                        XDG_CACHE_HOME=str(self.root / 'cache'),
                        XDG_DATA_DIRS='/usr/local/share:/usr/share',
                        INDE_DESKTOP_PROBE=str(self.root / 'dispatch.json'))
        self.original_base = desktop.BASE

    def tearDown(self):
        desktop.BASE = self.original_base
        self.temp.cleanup()

    def run_tool(self, *args, **kwargs):
        return subprocess.run([str(a) for a in args], env=self.env, check=True,
                              capture_output=True, text=True, **kwargs).stdout

    def register(self):
        with patch.dict(os.environ, self.env, clear=True):
            desktop.register(self.data)
        self.run_tool('desktop-file-validate', self.data / 'applications/io.github.inde.desktop')

    def content_type(self, path):
        output = self.run_tool('gio', 'info', '-a', 'standard::content-type', path)
        return next(line.split(': ', 1)[1] for line in output.splitlines()
                    if line.strip().startswith('standard::content-type:'))

    def sqlite(self, name, application_id=0, version=1):
        path = self.root / name
        with sqlite3.connect(path) as db:
            db.execute('create table test(v)')
            db.execute('pragma application_id=' + str(application_id))
            db.execute('pragma user_version=' + str(version))
        return path

    def test_real_format_and_content_recognition_without_extension(self):
        self.register()
        project = self.root / 'Árvore da história.inde'
        self.run_tool(CLI, 'demonstrar', project)
        before = project.read_bytes()
        self.assertEqual(self.content_type(project), desktop.MIME)
        unnamed = self.root / 'sem-extensão'
        unnamed.write_bytes(before)
        self.assertEqual(self.content_type(unnamed), desktop.MIME)
        upper = self.root / 'PROJETO.INDE'
        upper.write_bytes(before)
        self.assertEqual(self.content_type(upper), desktop.MIME)
        icons = self.run_tool('gio', 'info', '-a', 'standard::icon', project)
        self.assertIn('application-x-inde-project', icons)
        self.assertEqual(project.read_bytes(), before)
        self.run_tool(CLI, 'verificar', project)

    def test_generic_sqlite_folders_and_false_extension(self):
        self.register()
        other = self.sqlite('outro-banco')
        self.assertEqual(self.content_type(other), 'application/vnd.sqlite3')
        folder = self.root / 'Projeto-antigo.inde'
        folder.mkdir()
        self.assertEqual(self.content_type(folder), 'inode/directory')
        invalid = self.root / 'Não é projeto.inde'
        invalid.write_text('Isto deve continuar intacto.')
        before = invalid.read_bytes()
        self.assertEqual(self.content_type(invalid), desktop.MIME)
        result = subprocess.run([str(CLI), 'verificar', str(invalid)], env=self.env, capture_output=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(invalid.read_bytes(), before)

    def test_future_version_identified_but_refused_by_store(self):
        self.register()
        future = self.sqlite('formato-futuro', 1229866033, 999)
        before = future.read_bytes()
        self.assertEqual(self.content_type(future), desktop.MIME)
        result = subprocess.run([str(CLI), 'verificar', str(future)], env=self.env, capture_output=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(future.read_bytes(), before)

    def make_checkout_probe(self):
        # Exercise both Desktop Entry escaping layers, not shell tokenization.
        checkout = self.root / 'Cópia com espaços " $ ` % \\ e acentos'
        checkout.mkdir()
        for name in ('packaging', 'fontes/inde-integrado-schema37/assets'):
            shutil.copytree(BASE / name, checkout / name)
        for name in ('Abrir-INDE-especial.sh', 'ambiente.py'):
            shutil.copy2(BASE / name, checkout / name)
        binary = checkout / 'build-nativo/inde-especial'
        binary.parent.mkdir()
        binary.write_text('#!' + sys.executable + '\n' +
                          'import os,sys,json\nfrom pathlib import Path\n' +
                          'Path(os.environ["INDE_DESKTOP_PROBE"]).write_text(json.dumps(' +
                          '{"argv":sys.argv[1:], "resources":os.environ.get("INDE_PUBLICACAO_RECURSOS"), ' +
                          '"config":os.environ.get("XDG_CONFIG_HOME")}))\n')
        binary.chmod(0o755)
        desktop.BASE = checkout
        return checkout

    def dispatch(self, paths):
        script = ('from gi.repository import Gio; import sys; '
                  'app=Gio.DesktopAppInfo.new_from_filename(sys.argv[1]); '
                  'assert app; assert app.launch([Gio.File.new_for_path(p) for p in sys.argv[2:]],None)')
        self.run_tool('/usr/bin/python3', '-c', script,
                      self.data / 'applications/io.github.inde.desktop', *paths)
        result = self.root / 'dispatch.json'
        for _ in range(100):
            if result.exists():
                try:
                    return json.loads(result.read_text())
                except json.JSONDecodeError:
                    pass
            time.sleep(.05)
        self.fail('O lançador do desktop não entregou o caminho ao aplicativo.')

    def test_gio_forwards_literal_filename_and_checkout_with_special_characters(self):
        checkout = self.make_checkout_probe()
        self.register()
        target = self.root / 'Obra "á" $() `texto` % \\ espaços.inde'
        target.write_text('caminho literal')
        result = self.dispatch([target])
        self.assertEqual(result['argv'], [str(target)])
        self.assertEqual(result['resources'], str(checkout))
        self.assertEqual(result['config'], str(checkout / 'perfil-especial'))

    def test_menu_does_not_create_or_open_demonstration(self):
        checkout = self.make_checkout_probe()
        self.register()
        self.assertEqual(self.dispatch([])['argv'], [])
        self.assertFalse((checkout / 'demo-nativa').exists())

    def test_idempotent_registration_and_removal_preserve_unrelated_data(self):
        self.register()
        sentinel = self.data / 'applications/outro.desktop'
        sentinel.write_text('[Desktop Entry]\nType=Application\nName=Outro\nExec=true\n')
        sentinel_bytes = sentinel.read_bytes()
        before = {name: (self.data / name).read_bytes() for name in desktop.assets()}
        self.register()
        self.assertEqual(before, {name: (self.data / name).read_bytes() for name in desktop.assets()})
        with patch.dict(os.environ, self.env, clear=True):
            desktop.register(self.data, remove=True)
        self.assertTrue(all(not (self.data / name).exists() for name in before))
        self.assertEqual(sentinel.read_bytes(), sentinel_bytes)

    def test_conflicting_file_and_symlink_refuse_before_writing(self):
        target = self.data / 'mime/packages/io.github.inde.xml'
        target.parent.mkdir(parents=True)
        target.write_text('configuração existente')
        with self.assertRaises(ValueError):
            self.register()
        self.assertFalse((self.data / 'applications/io.github.inde.desktop').exists())
        target.unlink()
        protected = self.root / 'protegido'
        protected.write_text('preservar')
        target.symlink_to(protected)
        with self.assertRaises(ValueError):
            self.register()
        self.assertEqual(protected.read_text(), 'preservar')

    def test_association_can_be_selected_in_isolated_profile(self):
        self.register()
        self.run_tool(sys.executable, BASE / 'scripts/manutencao/integrar-desktop.py', '--padrao')
        self.assertEqual(self.run_tool('xdg-mime', 'query', 'default', desktop.MIME).strip(),
                         'io.github.inde.desktop')


if __name__ == '__main__':
    unittest.main()
