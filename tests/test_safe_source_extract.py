import io
import os
from pathlib import Path
import stat
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from inde_safe_files import extract_pinned_source


class SourceExtraction(unittest.TestCase):
    def archive(self, members):
        data = io.BytesIO()
        with tarfile.open(fileobj=data, mode='w') as tar:
            for name, kind in members:
                item = tarfile.TarInfo(name); item.type = kind; item.mode = 0o6755
                if kind == tarfile.REGTYPE:
                    item.size = 4; tar.addfile(item, io.BytesIO(b'data'))
                else:
                    item.linkname = '/outside'; tar.addfile(item)
        data.seek(0)
        return tarfile.open(fileobj=data, mode='r:')

    def test_works_without_extractall_or_filter_api(self):
        with tempfile.TemporaryDirectory() as folder, self.archive([('tools/run', tarfile.REGTYPE)]) as tar:
            with patch.object(tar, 'extractall', side_effect=AssertionError('Unsafe extraction API used')):
                extract_pinned_source(tar, Path(folder))
            path = Path(folder) / 'tools/run'
            self.assertEqual(path.read_bytes(), b'data')
            self.assertTrue(path.stat().st_mode & stat.S_IXUSR)
            self.assertFalse(path.stat().st_mode & (stat.S_ISUID | stat.S_ISGID))

    def test_escape_is_refused_before_any_files_are_written(self):
        with tempfile.TemporaryDirectory() as folder, self.archive([('valid', tarfile.REGTYPE), ('../outside', tarfile.REGTYPE)]) as tar:
            target = Path(folder) / 'source'
            with self.assertRaises(ValueError):
                extract_pinned_source(tar, target)
            self.assertFalse(target.exists())

    def test_links_and_special_files_in_archive_are_refused(self):
        for kind in (tarfile.SYMTYPE, tarfile.LNKTYPE, tarfile.FIFOTYPE, tarfile.CHRTYPE):
            with self.subTest(kind=kind), tempfile.TemporaryDirectory() as folder, self.archive([('file', kind)]) as tar:
                with self.assertRaises(ValueError):
                    extract_pinned_source(tar, Path(folder) / 'source')
                self.assertEqual(list(Path(folder).iterdir()), [])

    def test_existing_parent_link_cannot_create_outside_directory(self):
        with tempfile.TemporaryDirectory() as folder, self.archive([('tools/deep/run', tarfile.REGTYPE)]) as tar:
            root = Path(folder); outside = root / 'outside'; outside.mkdir()
            target = root / 'source'; target.mkdir(); (target / 'tools').symlink_to(outside)
            with self.assertRaises(ValueError):
                extract_pinned_source(tar, target)
            self.assertEqual(list(outside.iterdir()), [])

    def test_duplicates_are_refused_before_writing(self):
        with tempfile.TemporaryDirectory() as folder, self.archive([('file', tarfile.REGTYPE), ('./file', tarfile.REGTYPE)]) as tar:
            with self.assertRaises(ValueError):
                extract_pinned_source(tar, Path(folder) / 'source')
            self.assertEqual(list(Path(folder).iterdir()), [])


if __name__ == '__main__':
    unittest.main()
