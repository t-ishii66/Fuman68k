"""Compile the real checked-in tables and compare every coordinate to strict codecs.

No network is used. Cached upstream regeneration is also checked when available.
"""
from pathlib import Path
import os
import shlex
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import kconv_tables


class MappingTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temporary.cleanup)
        directory = Path(cls.temporary.name)
        source = directory / "probe.c"
        executable = directory / "probe"
        source.write_text(r'''
#include <stdio.h>
#include "userland/kconv/tables.h"
_Static_assert(sizeof(kc_plane0_index)+sizeof(kc_plane1_index)+
 sizeof(kc_plane0_rows)+sizeof(kc_plane1_rows)<30000,"compact tables");
int main(void)
{
 unsigned plane,row,col;
 if(kc_jis_unicode(2,0x21,0x21)||kc_jis_unicode(~0U,0x21,0x21)||
    kc_jis_unicode(0,0x20,0x21)||kc_jis_unicode(0,0x7f,0x21)||
    kc_jis_unicode(1,0x21,0x20)||kc_jis_unicode(1,0x21,0x7f)||
    kc_jis_unicode(0,~0U,0x21)||kc_jis_unicode(1,0x21,~0U))return 2;
 for(plane=0;plane<2;++plane)for(row=0x21;row<=0x7e;++row)
  for(col=0x21;col<=0x7e;++col){
   uint32_t cp=kc_jis_unicode(plane,row,col);
   if(cp>0xffff||(cp>=0xd800&&cp<=0xdfff))return 3;
   if(putchar((int)(cp>>8))==EOF||putchar((int)(cp&255))==EOF)return 4;
  }
 return 0;
}
''')
        compiler = shlex.split(os.environ.get("HOST_CC", "clang"))
        subprocess.run(compiler + ["-std=c11", "-Wall", "-Wextra", "-Werror",
                                  "-fsanitize=address,undefined", "-I", str(ROOT),
                                  str(source), "-o", str(executable)], check=True)
        raw = subprocess.check_output([str(executable)])
        if len(raw) != 2 * 94 * 94 * 2:
            raise AssertionError("incorrect full compiled mapping payload size")
        cls.values = struct.unpack(">" + "H" * (2 * 94 * 94), raw)

    def test_all_compiled_coordinates_against_strict_euc_jp(self):
        assigned = [0, 0]
        for plane in range(2):
            for ri in range(94):
                for ci in range(94):
                    encoded = bytes(([0x8F] if plane else []) + [ri + 0xA1, ci + 0xA1])
                    try:
                        expected = ord(encoded.decode("euc_jp", "strict"))
                    except UnicodeDecodeError:
                        expected = 0
                    actual = self.values[plane * 94 * 94 + ri * 94 + ci]
                    self.assertEqual(actual, expected, (plane, ri + 0x21, ci + 0x21))
                    assigned[plane] += bool(actual)
        self.assertEqual(assigned, [6879, 6067])

    def test_all_plane0_against_strict_shift_jis(self):
        for ri in range(94):
            for ci in range(94):
                row, col = ri + 0x21, ci + 0x21
                lead = ((row - 0x21) // 2) + 0x81
                if lead > 0x9F:
                    lead += 0x40
                trail = col + (0x1F if row & 1 else 0x7E)
                if row & 1 and trail >= 0x7F:
                    trail += 1
                try:
                    expected = ord(bytes([lead, trail]).decode("shift_jis", "strict"))
                except UnicodeDecodeError:
                    expected = 0
                self.assertEqual(self.values[ri * 94 + ci], expected, (row, col))

    def test_documented_modern_correction_and_reverse_alias(self):
        self.assertEqual(self.values[(0x21 - 0x21) * 94 + 0x40 - 0x21], 0xFF3C)
        index = 94 * 94 + (0x22 - 0x21) * 94 + 0x37 - 0x21
        self.assertEqual(self.values[index], ord("~"))
        self.assertEqual("~".encode("euc_jp", "strict"), b"~")
        self.assertEqual(kconv_tables.CORRECTIONS, {(0, 0x2140): (0x005C, 0xFF3C)})

    def test_license_and_all_upstream_pins_in_header(self):
        text = (ROOT / "userland/kconv/tables.h").read_text()
        self.assertIn("Permission is hereby granted", text)
        self.assertIn("Copyright © 1991-2026 Unicode, Inc.", text)
        self.assertIn("Permission is hereby granted", (ROOT / "LICENSES/Unicode-3.txt").read_text())
        for url, digest in kconv_tables.SOURCES.values():
            self.assertIn(url, text)
            self.assertIn(digest, text)

    def test_cached_official_reproduction_and_full_difference_audit(self):
        cache = ROOT / "build/optional/kconv/unicode2015-v1"
        if not all((cache / name).is_file() for name in kconv_tables.SOURCES):
            self.skipTest("optional pinned upstream cache absent; compiled full-coordinate tests still run")
        sources = kconv_tables.cached_sources(cache)
        tables = kconv_tables.load_tables(sources)
        self.assertEqual(kconv_tables.render(tables, sources["Unicode-3.txt"]),
                         (ROOT / "userland/kconv/tables.h").read_text())
        report = kconv_tables.audit(tables, sources)
        self.assertEqual(report["coordinates_compared"], 17672)
        self.assertEqual(report["generated_euc_jp_differences"], [])
        self.assertEqual(report["shift_jis_euc_jp_differences"], [])


if __name__ == "__main__":
    unittest.main()
