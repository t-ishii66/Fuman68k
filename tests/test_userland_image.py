"""Minimum userland/companion media integration and guest-data protection."""
from pathlib import Path
import contextlib
import io
import json
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import data_image
import mkxdf128
import userland_image
import test_fattree as independent


def executable(payload):
    hu = bytearray(64)
    hu[:2] = b'HU'
    struct.pack_into('>I', hu, 12, len(payload))
    return bytes(hu) + payload


class UserlandImageTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.boot, self.loader, self.program = [self.root / n for n in ('boot', 'loader', 'SHELL.X')]
        self.boot.write_bytes(b'\x60\x00')
        self.loader.write_bytes(b'original kernel fixture')
        self.program.write_bytes(executable(b'\x4e\x75'))
        self.base, self.vim, self.canna = [self.root / n for n in ('base', 'vim', 'canna')]
        for folder in (self.base, self.vim, self.canna):
            (folder / 'BIN').mkdir(parents=True)
            (folder / 'LICENSES').mkdir()
            (folder / 'MANIFEST.TXT').write_text('different package marker: ' + folder.name)
        for name in ('LS.X', 'CAT.X', 'CP.X', 'MV.X', 'RM.X', 'MKDIR.X', 'RMDIR.X', 'DIR.X', 'TYPE.X', 'COPY.X', 'DEL.X', 'REN.X', 'RENAME.X', 'MD.X', 'RD.X', 'ATTRIB.X', 'CLS.X', 'VER.X', 'MOVE.X', 'FC.X', 'FIND.X', 'SORT.X', 'MORE.X', 'TREE.X', 'WHERE.X', 'DRIVE.X', 'COPYALL.X'):
            (self.base / 'BIN' / name).write_bytes(executable(name.encode()))
        (self.vim / 'BIN/VIM.X').write_bytes(executable(b'Vim fixture'))
        (self.vim / 'BIN/VIM.HLP').write_bytes(b'original help fixture')
        (self.vim / 'BIN/VIM.RC').write_bytes(b'set kt=1')
        (self.vim / 'LICENSES/VIM-PD.TXT').write_bytes(b'own fake notice fixture')
        (self.canna / 'BIN/CANNA.X').write_bytes(executable(b'Canna fixture'))
        (self.canna / 'LICENSES/CANNA.TXT').write_bytes(b'own engine notice fixture')
        (self.canna / 'LICENSES/PUBDIC.TXT').write_bytes(b'own dictionary notice fixture')
        home = self.canna / 'SHARE/IME/CANNA'
        home.mkdir(parents=True)
        for name in ('FUZOKUGO.CBD', 'IROHA.CBD', 'IROHA.CLD', 'DICS.DIR'):
            (home / name).write_bytes(('own dictionary fixture: ' + name).encode())
        self.output = self.root / 'disk.xdf'
        self.reader = independent.TreeTests()

    def tearDown(self):
        self.tmp.cleanup()

    def update(self, canna=False, **options):
        with contextlib.redirect_stdout(io.StringIO()):
            userland_image.update(self.boot, self.loader, self.program, self.output,
                                  self.base, self.vim, self.canna if canna else None,
                                  user_entry=True, **options)

    def entry(self, image, path):
        first = 0
        for part in path.split('/'):
            stem, _, ext = part.partition('.')
            key = (stem.ljust(8) + ext.ljust(3)).encode()
            found = self.reader.listing(image, first).get(key)
            if found is None:
                return None
            first = int.from_bytes(found[26:28], 'little')
        return found

    def contents(self, image, path):
        entry = self.entry(image, path)
        self.assertIsNotNone(entry, path)
        return self.reader.contents(image, entry)

    def test_minimum_one_disk_has_real_commands_help_and_notices(self):
        self.update()
        image = self.output.read_bytes()
        for name, package in (('LS.X', self.base), ('CAT.X', self.base), ('CP.X', self.base), ('MV.X', self.base), ('RM.X', self.base), ('MKDIR.X', self.base), ('RMDIR.X', self.base), ('VIM.X', self.vim)):
            self.assertEqual(self.contents(image, 'BIN/' + name), (package / 'BIN' / name).read_bytes())
        for name in ('DIR', 'TYPE', 'COPY', 'DEL', 'REN', 'RENAME', 'MD', 'RD', 'ATTRIB', 'CLS', 'VER', 'MOVE', 'FC', 'FIND', 'SORT', 'MORE', 'TREE', 'WHERE', 'DRIVE', 'COPYALL'):
            self.assertEqual(self.contents(image, 'BIN/' + name + '.X'), (self.base / 'BIN' / (name + '.X')).read_bytes())
        self.assertEqual(self.contents(image, 'BIN/SHELL.X'), self.program.read_bytes())
        self.assertEqual(self.contents(image, 'BIN/VIM.HLP'), b'original help fixture')
        self.assertEqual(self.contents(image, 'LICENSES/VIM-PD.TXT'), b'own fake notice fixture')
        self.assertIsNone(self.entry(image, 'MANIFEST.TXT'))
        self.assertFalse(userland_image.companion_path(self.output).exists())
        record = json.loads(self.output.with_name('disk.xdf.set.json').read_text())
        self.assertIsNone(record['dictionary'])
        for name, source in mkxdf128.notice_sources().items():
            self.assertEqual(self.contents(image, 'LICENSES/' + name), source.read_bytes())

    def test_missing_human_command_preserves_existing_image(self):
        for name in ('COPY', 'FIND', 'COPYALL'):
            with self.subTest(command=name):
                self.update()
                previous = self.output.read_bytes()
                path = self.base / ('BIN/' + name + '.X')
                original = path.read_bytes()
                path.unlink()
                with self.assertRaisesRegex(ValueError, 'required minimum command is missing'):
                    self.update()
                self.assertEqual(self.output.read_bytes(), previous)
                path.write_bytes(original)

    def test_optional_dictionary_data_disk_and_fep(self):
        self.update(canna=True, with_fep=True)
        a = self.output.read_bytes()
        b = userland_image.companion_path(self.output).read_bytes()
        self.assertEqual(self.contents(a, 'BIN/CANNA.X'), (self.canna / 'BIN/CANNA.X').read_bytes())
        self.assertIsNone(self.entry(a, 'SHARE'))
        self.assertIsNone(self.entry(b, 'FUMAN.SYS'))
        self.assertNotEqual(b[0], 0x60)
        self.assertNotEqual(b[32:36], b'FB01')
        self.assertEqual(self.contents(b, 'SHARE/IME/CANNA/IROHA.CBD'),
                         (self.canna / 'SHARE/IME/CANNA/IROHA.CBD').read_bytes())
        self.assertIsNotNone(self.entry(b, 'FUMANJNL.SYS'))
        self.assertEqual(self.contents(b, 'LICENSES/CANNA.TXT'), b'own engine notice fixture')
        self.assertEqual(self.contents(b, 'MANIFEST.TXT'), (self.canna / 'MANIFEST.TXT').read_bytes())
        self.assertIn(b'CANNA.X --install', self.contents(a, 'AUTOEXEC.SH'))
        self.assertIn(b'PROCESS=', self.contents(a, 'CONFIG.SYS'))
        self.assertEqual(b[1024:3072], b[3072:5120])

    def test_missing_commands_or_empty_dictionary_never_replace_guest_images(self):
        self.update(canna=True)
        original = self.output.read_bytes()
        companion = userland_image.companion_path(self.output)
        original_b = companion.read_bytes()
        (self.vim / 'BIN/VIM.X').unlink()
        with self.assertRaisesRegex(ValueError, 'required minimum command'):
            self.update(canna=True)
        (self.vim / 'BIN/VIM.X').write_bytes(executable(b'Vim fixture'))
        (self.canna / 'SHARE/IME/CANNA/IROHA.CBD').write_bytes(b'')
        with self.assertRaisesRegex(ValueError, 'missing or empty'):
            self.update(canna=True)
        self.assertEqual(self.output.read_bytes(), original)
        self.assertEqual(companion.read_bytes(), original_b)

    def test_pair_preflight_preserves_modified_b_before_replacing_a(self):
        self.update(canna=True)
        companion = userland_image.companion_path(self.output)
        old_a, old_b = self.output.read_bytes(), companion.read_bytes()
        companion.write_bytes(old_b[:-1] + b'G')
        guest_b = companion.read_bytes()
        self.update(canna=True)
        self.assertEqual(companion.read_bytes(), guest_b)
        (self.base / 'BIN/LS.X').write_bytes(executable(b'changed tool'))
        (self.canna / 'SHARE/IME/CANNA/DICS.DIR').write_bytes(b'changed dictionary index')
        with self.assertRaisesRegex(ValueError, 'guest edits'):
            self.update(canna=True)
        self.assertEqual(self.output.read_bytes(), old_a)
        self.assertEqual(companion.read_bytes(), guest_b)
        self.update(canna=True, replace_modified=True)
        self.assertNotEqual(self.output.read_bytes(), old_a)
        self.assertNotEqual(companion.read_bytes(), guest_b)

    def test_changed_dictionary_preserves_guest_a_when_its_inputs_are_unchanged(self):
        self.update(canna=True)
        old = self.output.read_bytes()
        self.output.write_bytes(old[:-1] + b'G')
        guest = self.output.read_bytes()
        (self.canna / 'SHARE/IME/CANNA/DICS.DIR').write_bytes(b'new dictionary list')
        self.update(canna=True)
        self.assertEqual(self.output.read_bytes(), guest)
        self.assertEqual(self.contents(userland_image.companion_path(self.output).read_bytes(),
                                       'SHARE/IME/CANNA/DICS.DIR'), b'new dictionary list')

    def test_conflicting_tree_and_companion_capacity_failure_are_atomic(self):
        self.update(canna=True)
        before = self.output.read_bytes()
        b = userland_image.companion_path(self.output)
        before_b = b.read_bytes()
        tree = self.root / 'extra'
        (tree / 'BIN').mkdir(parents=True)
        (tree / 'BIN/LS.X').write_bytes(executable(b'conflicting command'))
        with self.assertRaisesRegex(ValueError, 'conflicting image tree file'):
            self.update(canna=True, tree=[tree])
        (self.canna / 'SHARE/IME/CANNA/IROHA.CBD').write_bytes(bytes(mkxdf128.DISK_SIZE))
        with self.assertRaisesRegex(ValueError, 'capacity'):
            self.update(canna=True)
        self.assertEqual(self.output.read_bytes(), before)
        self.assertEqual(b.read_bytes(), before_b)

    def test_make_profiles_select_minimum_tools_and_canna_only_on_request(self):
        def dry_run(*settings):
            result = subprocess.run(['make', '-n', 'all', 'OUTPUT=' + str(self.output), *settings],
                                    cwd=ROOT, text=True, capture_output=True, check=True)
            return result.stdout
        default = dry_run()
        self.assertIn('tools/userland_image.py', default)
        self.assertIn('tools/optional/vim.py ensure', default)
        self.assertIn('OUTPUT=../../build/base-tools package', default)
        self.assertNotIn('tools/optional/canna.py ensure', default)
        enabled = dry_run('WITH_CANNA=1')
        self.assertIn('--canna-package build/optional/canna/package', enabled)
        self.assertIn('tools/optional/canna.py ensure', enabled)
        custom = dry_run('PROGRAM=' + str(self.program))
        self.assertIn('tools/image_target.py', custom)
        self.assertNotIn('tools/optional/vim.py ensure', custom)
        self.assertNotIn('base-tools package', custom)

    def test_data_mode_never_disables_the_boot_kernel_guard(self):
        from fattree import add_tree
        empty = self.root / 'empty'
        empty.mkdir()
        raw, _ = data_image.render(empty)
        with self.assertRaisesRegex(ValueError, 'fixed'):
            add_tree(raw, empty)
        add_tree(raw, empty, data_disk=True)
        invalid = bytearray(raw)
        invalid[:2] = b'\x60\x00'
        with self.assertRaisesRegex(ValueError, 'non-bootable'):
            add_tree(bytes(invalid), empty, data_disk=True)
        self.update()
        with self.assertRaisesRegex(ValueError, 'non-bootable'):
            add_tree(self.output.read_bytes(), empty, data_disk=True)
        with self.assertRaisesRegex(ValueError, 'boolean'):
            add_tree(raw, empty, data_disk=1)

    def test_custom_output_never_overwrites_package_input_or_symlink(self):
        self.output = self.vim / 'BIN/VIM.X'
        original = self.output.read_bytes()
        with self.assertRaisesRegex(ValueError, 'inside an input tree'):
            self.update()
        self.assertEqual(self.output.read_bytes(), original)
        self.output = self.root / 'link.xdf'
        self.output.symlink_to(self.program)
        with self.assertRaisesRegex(ValueError, 'symlinks'):
            self.update()

    def test_no_canna_keeps_old_companion_and_unchanged_outputs_keep_mtime(self):
        self.update(canna=True)
        companion = userland_image.companion_path(self.output)
        prior = companion.read_bytes()
        self.update()
        self.assertEqual(companion.read_bytes(), prior)
        stamp = self.output.stat().st_mtime_ns
        self.update()
        self.assertEqual(self.output.stat().st_mtime_ns, stamp)


if __name__ == '__main__':
    unittest.main()
