"""Small standalone host tests: own journal codec and original XDF packaging."""
from pathlib import Path
import contextlib
import io
import struct
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import fatjournal
import mkxdf128


class PublicBuildTests(unittest.TestCase):
    def test_journal_roundtrip_and_corruption(self):
        for state in (0, 1):
            record = fatjournal.record(state, 123)
            self.assertEqual(fatjournal.decode(record), (state, 123))
            damaged = bytearray(record)
            damaged[12] ^= 1
            with self.assertRaises(AssertionError):
                fatjournal.decode(damaged)

    def test_original_image_external_program_and_output(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            boot, loader = root / "boot.bin", root / "loader.bin"
            program = root / "application" / "STARHAWK.X"
            program.parent.mkdir()
            boot.write_bytes(b"\x60\x3e" + bytes(62))
            loader.write_bytes(b"own kernel fixture")
            hu = bytearray(66)
            hu[:2] = b"HU"
            struct.pack_into(">I", hu, 12, 2)
            hu[64:] = b"\x4e\x75"
            program.write_bytes(hu)
            original = {p: p.read_bytes() for p in (boot, loader, program)}
            output = root / "separate" / "reboot.xdf"
            with contextlib.redirect_stdout(io.StringIO()):
                mkxdf128.build(boot, loader, program, output, user_entry=True)
            image = output.read_bytes()
            self.assertEqual(len(image), mkxdf128.DISK_SIZE)
            self.assertEqual(image[36:47], b"STARHAWKX  ")
            self.assertEqual(image[48], 1)
            self.assertEqual(image[mkxdf128.KERNEL_LBA * 1024:][:len(original[loader])], original[loader])
            a = mkxdf128.RESERVED * 1024
            b = a + mkxdf128.FAT_SECTORS * 1024
            self.assertEqual(image[a:b], image[b:b + mkxdf128.FAT_SECTORS * 1024])
            self.assertEqual({p: p.read_bytes() for p in original}, original)
            with self.assertRaises(ValueError):
                mkxdf128.build(boot, loader, program, program)

    def test_tree_capacity_failure_preserves_existing_output(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            boot,loader,program,output=[root/name for name in ('boot.bin','loader.bin','SHELL.X','disk.xdf')]
            boot.write_bytes(b"\x60\x00");loader.write_bytes(b"original kernel fixture")
            program.write_bytes(b"HU"+bytes(62));output.write_bytes(b"previous accepted image")
            tree=root/'bundle';tree.mkdir()
            (tree/'LARGE.BIN').write_bytes(bytes(mkxdf128.DISK_SIZE))
            with self.assertRaisesRegex(ValueError,'capacity'):
                mkxdf128.build(boot,loader,program,output,tree=tree)
            self.assertEqual(output.read_bytes(),b"previous accepted image")


if __name__ == "__main__":
    unittest.main()
