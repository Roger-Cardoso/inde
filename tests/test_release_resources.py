import hashlib
import importlib.util
import io
import tarfile
import tempfile
import unittest
from pathlib import Path

script = Path(__file__).resolve().parents[1] / 'scripts/manutencao/restaurar-recursos-release.py'
spec = importlib.util.spec_from_file_location('release_resources', script)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class ReleaseResources(unittest.TestCase):
    def fixture(self, root, members):
        archive = root / 'resources.tar.gz'
        with tarfile.open(archive, 'w:gz') as tar:
            for name, data in members:
                item = tarfile.TarInfo('package/maps/' + name)
                item.size = len(data)
                tar.addfile(item, io.BytesIO(data))
        return archive, {'sha256': module.digest(archive), 'tar_prefix': 'package/maps/',
                         'files': {'world/dist/data.js': hashlib.sha256(b'world').hexdigest()}}

    def test_offline_restore_and_verify_without_writing(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            archive, info = self.fixture(root, [('world/dist/data.js', b'world')])
            target = root / 'restored'
            self.assertEqual(module.restore(archive, target, info, True), 1)
            self.assertFalse(target.exists())
            self.assertEqual(module.restore(archive, target, info), 1)
            self.assertEqual((target / 'world/dist/data.js').read_bytes(), b'world')

    def test_wrong_archive_is_refused_before_writing(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            archive, info = self.fixture(root, [('world/dist/data.js', b'world')])
            info['sha256'] = '0' * 64
            with self.assertRaises(ValueError):
                module.restore(archive, root / 'restored', info)
            self.assertFalse((root / 'restored').exists())

    def test_wrong_resource_does_not_replace_existing_file(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            archive, info = self.fixture(root, [('world/dist/data.js', b'corrupt')])
            target = root / 'restored/world/dist/data.js'
            target.parent.mkdir(parents=True)
            target.write_bytes(b'preserved')
            with self.assertRaises(ValueError):
                module.restore(archive, root / 'restored', info)
            self.assertEqual(target.read_bytes(), b'preserved')
            self.assertEqual(list(target.parent.iterdir()), [target])

    def test_path_escape_is_refused(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            archive, info = self.fixture(root, [('../outside', b'world')])
            info['files'] = {'../outside': hashlib.sha256(b'world').hexdigest()}
            with self.assertRaises(ValueError):
                module.restore(archive, root / 'restored', info)
            self.assertFalse((root / 'outside').exists())


if __name__ == '__main__':
    unittest.main()
