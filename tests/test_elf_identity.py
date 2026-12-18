"""A real CMake installation may change RPATH, but must preserve program code."""
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent / 'project_file'))
from elf_identity import same_installed_elf


class InstalledELF(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='inde-elf-install-')
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        (self.root / 'main.c').write_text('int main(void) { return 0; }\n')
        (self.root / 'CMakeLists.txt').write_text('''cmake_minimum_required(VERSION 3.22)
project(install_identity LANGUAGES C)
add_executable(sample main.c)
set_target_properties(sample PROPERTIES BUILD_RPATH "${CMAKE_BINARY_DIR}/private-runtime")
install(TARGETS sample RUNTIME DESTINATION bin)
''')
        self.build = self.root / 'build'
        self.prefix = self.root / 'installed'
        for command in (
                ['cmake', '-S', str(self.root), '-B', str(self.build)],
                ['cmake', '--build', str(self.build)],
                ['cmake', '--install', str(self.build), '--prefix', str(self.prefix)]):
            subprocess.run(command, check=True, capture_output=True, text=True)
        self.source = self.build / 'sample'
        self.installed = self.prefix / 'bin/sample'

    def test_real_install_changes_rpath_but_preserves_payload(self):
        self.assertNotEqual(hashlib.sha256(self.source.read_bytes()).digest(),
                            hashlib.sha256(self.installed.read_bytes()).digest())
        self.assertTrue(same_installed_elf(self.source, self.installed, self.root))
        subprocess.run([str(self.installed)], check=True)

    def test_different_program_is_refused(self):
        other = self.root / 'other.c'
        other.write_text('int main(void) { return 7; }\n')
        subprocess.run(['cc', str(other), '-o', str(self.installed)], check=True,
                       capture_output=True, text=True)
        self.assertFalse(same_installed_elf(self.source, self.installed, self.root))


if __name__ == '__main__':
    unittest.main()
