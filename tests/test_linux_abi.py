import importlib.util
from pathlib import Path
from types import SimpleNamespace
import unittest
from unittest.mock import patch

source = Path(__file__).resolve().parents[1] / 'scripts/manutencao/verificar-abi-linux.py'
spec = importlib.util.spec_from_file_location('linux_abi', source)
module = importlib.util.module_from_spec(spec); spec.loader.exec_module(module)


class LinuxABI(unittest.TestCase):
    def report(self, text, baseline):
        with patch.object(module.subprocess, 'run', return_value=SimpleNamespace(stdout=text)) as run:
            report = module.inspect(Path('/tmp/program with spaces'), baseline)
            self.assertEqual(run.call_args.args[0], ['readelf', '--version-info', '--', '/tmp/program with spaces'])
            return report

    def test_newer_cxx_abi_is_refused_on_ubuntu_baseline(self):
        report = self.report('GLIBC_2.38 GLIBCXX_3.4.32 CXXABI_1.3.15', 'ubuntu-24.04')
        self.assertFalse(report['passed'])
        self.assertIn('CXXABI_1.3.15', report['failures'][0])

    def test_versions_are_compared_numerically(self):
        report = self.report('GLIBC_2.9 GLIBC_2.36 GLIBCXX_3.4.9 GLIBCXX_3.4.30 CXXABI_1.3.13', 'debian-12')
        self.assertTrue(report['passed'])
        self.assertEqual(report['required']['GLIBC'], '2.36')
        self.assertEqual(report['required']['GLIBCXX'], '3.4.30')

    def test_ubuntu_binary_is_not_labelled_as_debian_compatible(self):
        self.assertFalse(self.report('GLIBC_2.38 GLIBCXX_3.4.32 CXXABI_1.3.13', 'debian-12')['passed'])

    def test_missing_requirements_fail_closed(self):
        with self.assertRaises(ValueError):
            self.report('No version information found in this file.', 'ubuntu-24.04')


if __name__ == '__main__':
    unittest.main()
