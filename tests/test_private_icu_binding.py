"""Link/run a real calendar with a deliberately mixed ICU imported target."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

BASE = Path(__file__).resolve().parents[1]


class PrivateICUBinding(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='inde-icu-binding-')
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.prefix = self.root / 'private'
        (self.prefix / 'lib').mkdir(parents=True)
        def variable(name):
            return Path(subprocess.check_output(
                ['pkg-config', '--variable=' + name, 'icu-uc'], text=True).strip())
        source = variable('libdir')
        (self.prefix / 'include').symlink_to(variable('includedir'), target_is_directory=True)
        for name in ('icui18n', 'icuuc', 'icudata'):
            library = 'lib' + name + '.so.74.2'
            self.assertTrue((source / library).is_file(), source / library)
            (self.prefix / 'lib' / library).symlink_to(source / library)
            (self.prefix / 'lib' / ('lib' + name + '.so.74')).symlink_to(library)
        old = self.root / 'libsystem-i18n.so'
        subprocess.run(['cc', '-shared', '-fPIC', '-x', 'c', '-', '-o', str(old)],
                       input='int old_runtime(void) { return 72; }', text=True, check=True)
        (self.root / 'main.cpp').write_text('''#include <unicode/ucal.h>
#include <unicode/uversion.h>
int main() {
  UErrorCode error = U_ZERO_ERROR;
  auto* calendar = ucal_open(nullptr, 0, "en_US@calendar=gregorian", UCAL_DEFAULT, &error);
  if (U_FAILURE(error) || !calendar) return 2;
  ucal_close(calendar);
  UVersionInfo version;
  u_getVersion(version);
  return version[0] == 74 && version[1] == 2 ? 0 : 3;
}
''')
        (self.root / 'binding').mkdir()
        (self.root / 'CMakeLists.txt').write_text('''cmake_minimum_required(VERSION 3.22)
project(icu_binding LANGUAGES CXX)
include("''' + str(BASE / 'cpp/cmake/PrivateICU.cmake') + '''")
add_subdirectory(binding)
''')
        (self.root / 'binding/CMakeLists.txt').write_text('''add_library(PkgConfig::ICU INTERFACE IMPORTED)
set_property(TARGET PkgConfig::ICU PROPERTY INTERFACE_INCLUDE_DIRECTORIES "${INDE_PRIVATE_ICU_PREFIX}/include")
set_property(TARGET PkgConfig::ICU PROPERTY INTERFACE_LINK_LIBRARIES
  "${CMAKE_SOURCE_DIR}/libsystem-i18n.so;${INDE_PRIVATE_ICU_PREFIX}/lib/libicuuc.so.74.2;${INDE_PRIVATE_ICU_PREFIX}/lib/libicudata.so.74.2")
if(FIX_SELECTION)
  inde_bind_private_icu(PkgConfig::ICU)
endif()
add_executable(calendar "${CMAKE_SOURCE_DIR}/main.cpp")
target_link_libraries(calendar PRIVATE PkgConfig::ICU)
''')

    def configure(self, name, fix):
        return subprocess.run(['cmake', '-S', str(self.root), '-B', str(self.root / name),
                               '-DINDE_PRIVATE_ICU_PREFIX=' + str(self.prefix),
                               '-DFIX_SELECTION=' + ('ON' if fix else 'OFF')],
                              capture_output=True, text=True, env=dict(os.environ, LC_ALL='C'))

    def test_mixed_runtime_fails_and_pinned_runtime_runs_calendar(self):
        self.assertEqual(self.configure('mixed', False).returncode, 0)
        mixed = subprocess.run(['cmake', '--build', str(self.root / 'mixed')],
                               capture_output=True, text=True, env=dict(os.environ, LC_ALL='C'))
        self.assertNotEqual(mixed.returncode, 0)
        self.assertIn('ucal_open_74', mixed.stderr)
        fixed = self.configure('fixed', True)
        self.assertEqual(fixed.returncode, 0, fixed.stdout + fixed.stderr)
        subprocess.run(['cmake', '--build', str(self.root / 'fixed')], check=True,
                       capture_output=True, text=True)
        subprocess.run([str(self.root / 'fixed/binding/calendar')], check=True,
                       env=dict(os.environ, LD_LIBRARY_PATH=str(self.prefix / 'lib')))

    def test_missing_private_component_is_refused_during_configuration(self):
        (self.prefix / 'lib/libicui18n.so.74.2').unlink()
        result = self.configure('missing', True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('Private ICU 74.2 component missing', result.stderr)


if __name__ == '__main__':
    unittest.main()
