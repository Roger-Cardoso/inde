import hashlib
import importlib.util
import io
import os
import tarfile
import tempfile
import unittest
from unittest import mock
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

    def test_parent_link_cannot_create_directories_outside_destination(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            archive, info = self.fixture(root, [('world/dist/data.js', b'world')])
            outside = root / 'outside'; outside.mkdir()
            target = root / 'restored'; target.mkdir()
            (target / 'world').symlink_to(outside, target_is_directory=True)
            with self.assertRaises(ValueError):
                module.restore(archive, target, info)
            self.assertEqual(list(outside.iterdir()), [])

    def test_destination_link_is_refused(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            archive, info = self.fixture(root, [('world/dist/data.js', b'world')])
            outside = root / 'outside'; outside.mkdir()
            target = root / 'restored'; target.symlink_to(outside, target_is_directory=True)
            with self.assertRaises(ValueError):
                module.restore(archive, target, info)
            self.assertEqual(list(outside.iterdir()), [])

    def test_leaf_link_does_not_overwrite_its_target(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            archive, info = self.fixture(root, [('world/dist/data.js', b'world')])
            outside = root / 'outside'; outside.write_bytes(b'preserved')
            target = root / 'restored/world/dist/data.js'; target.parent.mkdir(parents=True)
            target.symlink_to(outside)
            module.restore(archive, root / 'restored', info)
            self.assertEqual(outside.read_bytes(), b'preserved')
            self.assertFalse(target.is_symlink())
            self.assertEqual(target.read_bytes(), b'world')

    def test_disk_full_preserves_existing_file_and_cleans_temporary(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            archive, info = self.fixture(root, [('world/dist/data.js', b'world')])
            target = root / 'restored/world/dist/data.js'; target.parent.mkdir(parents=True)
            target.write_bytes(b'preserved')
            with mock.patch.object(module.os, 'fsync', side_effect=OSError(28, 'No space left on device')):
                with self.assertRaises(OSError):
                    module.restore(archive, root / 'restored', info)
            self.assertEqual(target.read_bytes(), b'preserved')
            self.assertEqual(list(target.parent.iterdir()), [target])

    def test_oversized_member_is_refused(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            archive, info = self.fixture(root, [('world/dist/data.js', b'world')])
            with mock.patch.object(module, 'MAX_RESOURCE_BYTES', 4):
                with self.assertRaises(ValueError):
                    module.restore(archive, root / 'restored', info)
            self.assertFalse((root / 'restored').exists())

    def test_insufficient_space_preserves_existing_file(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            archive, info = self.fixture(root, [('world/dist/data.js', b'world')])
            target = root / 'restored/world/dist/data.js'; target.parent.mkdir(parents=True)
            target.write_bytes(b'preserved')
            capacity = mock.Mock(f_bavail=0, f_frsize=4096)
            with mock.patch.object(module.os, 'fstatvfs', return_value=capacity):
                with self.assertRaises(OSError):
                    module.restore(archive, root / 'restored', info)
            self.assertEqual(target.read_bytes(), b'preserved')
            self.assertEqual(list(target.parent.iterdir()), [target])

    def test_download_size_limit_checks_stream_even_without_content_length(self):
        with tempfile.TemporaryDirectory() as folder:
            response = io.BytesIO(b'too large'); response.headers = {}
            with mock.patch.object(module, 'urlopen', return_value=response), \
                 mock.patch.object(module, 'MAX_ARCHIVE_BYTES', 4):
                with self.assertRaises(ValueError):
                    module.download('https://example.invalid/', Path(folder) / 'download')

    def test_download_rejects_oversized_header_before_writing(self):
        with tempfile.TemporaryDirectory() as folder:
            response = io.BytesIO(b''); response.headers = {'Content-Length': str(module.MAX_ARCHIVE_BYTES + 1)}
            with mock.patch.object(module, 'urlopen', return_value=response):
                with self.assertRaises(ValueError):
                    module.download('https://example.invalid/', Path(folder) / 'download')
            self.assertFalse((Path(folder) / 'download').exists())

    def test_local_package_refuses_fifo_without_blocking(self):
        with tempfile.TemporaryDirectory() as folder:
            path=Path(folder)/'pipe';os.mkfifo(path)
            with self.assertRaises(ValueError):
                module.digest(path)

    def test_local_package_size_limit_is_checked_before_restoration(self):
        with tempfile.TemporaryDirectory() as folder:
            root=Path(folder)
            archive,info=self.fixture(root,[('world/dist/data.js',b'world')])
            with mock.patch.object(module,'MAX_ARCHIVE_BYTES',4):
                with self.assertRaises(ValueError):
                    module.restore(archive,root/'restored',info)
            self.assertFalse((root/'restored').exists())


if __name__ == '__main__':
    unittest.main()
