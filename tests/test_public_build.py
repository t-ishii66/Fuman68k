"""Small standalone host tests: own journal codec and original XDF packaging."""
from pathlib import Path
import contextlib
import io
import re
import struct
import sys
import tempfile
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import fatjournal
import mkxdf128
import image_target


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

    def test_kernel_slot_exact_limit_and_overflow(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            boot,loader,program,output=[root/name for name in ('boot','loader','APP.X','out.xdf')]
            boot.write_bytes(b"\x60\x00");program.write_bytes(b"HU"+bytes(62))
            size=136*1024
            loader.write_bytes(b'K'*size)
            with contextlib.redirect_stdout(io.StringIO()):
                mkxdf128.build(boot,loader,program,output)
            image=output.read_bytes()
            root_offset=5*1024
            self.assertEqual(struct.unpack_from('<I',image,root_offset+28)[0],size)
            self.assertEqual(image[11*1024:147*1024],b'K'*size)
            self.assertEqual(struct.unpack_from('<H',image,root_offset+32+26)[0],138)
            fat=image[1024:3072]
            for cluster in range(2,138):
                off=cluster+cluster//2
                value=int.from_bytes(fat[off:off+2],'little')
                value=(value>>4 if cluster&1 else value)&0xfff
                self.assertEqual(value,cluster+1 if cluster<137 else 0xfff)
            loader.write_bytes(b'K'*(size+1))
            with self.assertRaisesRegex(ValueError,'136 sector'):
                mkxdf128.build(boot,loader,program,output)
            self.assertEqual(output.read_bytes(),image)

    def test_stage_one_reads_entire_fixed_slot(self):
        source=(ROOT/'src/boot.s').read_text()
        reads=re.findall(r'move\.l #0x([0-9a-f]+),%d2[^\n]*\n\s*move\.l #(\d+),%d3\n\s*lea (0x[0-9a-f]+),%a1',source)
        lba,address=11,0x4000
        for encoded,count,destination in reads:
            encoded=int(encoded,16);count=int(count)
            cylinder=(encoded>>16)&255;side=(encoded>>8)&255;sector=encoded&255
            self.assertEqual(cylinder*16+side*8+sector-1,lba)
            self.assertEqual(int(destination,16),address)
            self.assertEqual(count%1024,0)
            self.assertLessEqual(count//1024,9-sector)
            lba+=count//1024;address+=count
        self.assertEqual(lba,147)
        self.assertEqual(address,0x26000)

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

    def test_required_notices_and_identical_canna_notice_merge(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            boot,loader,program,output=[root/n for n in ('boot','loader','DEMO.X','disk.xdf')]
            boot.write_bytes(b'\x60\x00');loader.write_bytes(b'own kernel');program.write_bytes(b'HU'+bytes(62))
            tree=root/'tree';notices=tree/'LICENSES';notices.mkdir(parents=True)
            for name,source in mkxdf128.notice_sources().items():
                (notices/name).write_bytes(source.read_bytes())
            mkxdf128.build(boot,loader,program,output,tree=tree)
            merged=output.read_bytes()
            mkxdf128.build(boot,loader,program,output)
            self.assertEqual(merged,output.read_bytes())
            for source in mkxdf128.notice_sources().values():
                self.assertIn(source.read_bytes(),merged)
            (notices/'FUMAN.TXT').write_text('wrong notice')
            with self.assertRaisesRegex(ValueError,'conflicting required'):
                mkxdf128.build(boot,loader,program,output,tree=tree)
            self.assertEqual(output.read_bytes(),merged)

    def test_incremental_target_preserves_guest_data_and_requires_explicit_replace(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            boot,loader,program,output=[root/n for n in ('boot','loader','DEMO.X','disk.xdf')]
            boot.write_bytes(b'\x60\x00');loader.write_bytes(b'own kernel');program.write_bytes(b'HU'+bytes(62))
            image_target.update(boot,loader,program,output)
            generated=output.read_bytes();stamp=output.stat().st_mtime_ns
            image_target.update(boot,loader,program,output)
            self.assertEqual(output.stat().st_mtime_ns,stamp)
            output.write_bytes(generated[:-1]+b'G')
            guest=output.read_bytes()
            image_target.update(boot,loader,program,output)
            self.assertEqual(output.read_bytes(),guest)
            loader.write_bytes(b'changed kernel')
            with self.assertRaisesRegex(ValueError,'preserved'):
                image_target.update(boot,loader,program,output)
            self.assertEqual(output.read_bytes(),guest)
            image_target.update(boot,loader,program,output,replace_modified=True)
            self.assertNotEqual(output.read_bytes(),guest)
            # A changed boot option changes the fingerprint even without file edits.
            image_target.update(boot,loader,program,output,user_entry=True)
            self.assertEqual(output.read_bytes()[48],1)

    def test_make_wrapper_never_replaces_input_tree_or_symlink(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            boot,loader,program=[root/n for n in ('boot','loader','DEMO.X')]
            boot.write_bytes(b'\x60\x00');loader.write_bytes(b'own kernel');program.write_bytes(b'HU'+bytes(62))
            original=program.read_bytes()
            with self.assertRaisesRegex(ValueError,'overwrite an input'):
                image_target.update(boot,loader,program,program,replace_modified=True)
            self.assertEqual(program.read_bytes(),original)
            notice=next(iter(mkxdf128.notice_sources().values()))
            original_notice=notice.read_bytes()
            with self.assertRaisesRegex(ValueError,'overwrite an input'):
                image_target.update(boot,loader,program,notice,replace_modified=True)
            with self.assertRaisesRegex(ValueError,'overwrite an input'):
                mkxdf128.build(boot,loader,program,notice)
            self.assertEqual(notice.read_bytes(),original_notice)
            output=root/'disk.xdf';record=root/'disk.xdf.inputs.json'
            record.write_bytes(boot.read_bytes())
            with self.assertRaisesRegex(ValueError,'overwrite an input'):
                image_target.update(record,loader,program,output,replace_modified=True)
            link=root/'link.xdf';link.symlink_to(program)
            with self.assertRaisesRegex(ValueError,'symlinks'):
                image_target.update(boot,loader,program,link,replace_modified=True)
            tree=root/'tree';tree.mkdir()
            with self.assertRaisesRegex(ValueError,'input tree'):
                image_target.update(boot,loader,program,tree/'disk.xdf',tree=tree,replace_modified=True)

    def test_custom_trees_merge_and_fep_startup_conflicts_preserve_output(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            boot,loader,program,output=[root/n for n in ('boot','loader','SHELL.X','disk.xdf')]
            boot.write_bytes(b'\x60\x00');loader.write_bytes(b'own kernel');program.write_bytes(b'HU'+bytes(62))
            one,two=root/'one',root/'two';(one/'BIN').mkdir(parents=True);(two/'bin').mkdir(parents=True)
            (one/'BIN/SAME.X').write_bytes(b'same file');(two/'bin/same.x').write_bytes(b'same file')
            with self.assertRaisesRegex(ValueError,'requires BIN/CANNA.X'):
                image_target.update(boot,loader,program,output,tree=[one,two],with_fep=True)
            self.assertFalse(output.exists())
            (one/'BIN/CANNA.X').write_bytes(b'HU'+bytes(62))
            (two/'HELLO.TXT').write_bytes(b'custom tree payload')
            image_target.update(boot,loader,program,output,tree=[one,two],with_fep=True)
            image=output.read_bytes()
            self.assertIn(b'custom tree payload',image)
            self.assertIn(b'PROCESS=8 2 1\r\n',image)
            self.assertIn(b'A:\\BIN\\CANNA.X --install\r\n',image)
            (two/'bin/same.x').write_bytes(b'different file')
            with self.assertRaisesRegex(ValueError,'conflicting image tree file'):
                image_target.update(boot,loader,program,output,tree=[one,two],with_fep=True,replace_modified=True)
            self.assertEqual(output.read_bytes(),image)
            (two/'bin/same.x').write_bytes(b'same file');(two/'AUTOEXEC.SH').write_bytes(b'custom startup')
            with self.assertRaisesRegex(ValueError,'startup conflicts'):
                image_target.update(boot,loader,program,output,tree=[one,two],with_fep=True,replace_modified=True)
            self.assertEqual(output.read_bytes(),image)
            image_target.update(boot,loader,program,output,tree=[one,two],with_fep=False,replace_modified=True)
            self.assertIn(b'custom startup',output.read_bytes())

    def test_clean_keeps_guest_media_and_distclean_keeps_external_output(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary);build=root/'build'
            (build/'tests').mkdir(parents=True);(build/'optional').mkdir()
            for name in ('test_canna_engine','test_fep_console'):
                (build/'tests'/name).write_bytes(b'test executable')
            (build/'unit.o').write_bytes(b'object');(build/'guest.xdf').write_bytes(b'guest data')
            (build/'optional/cache').write_bytes(b'download cache')
            external=root/'external.xdf';external.write_bytes(b'external guest data')
            command=['make','-f',str(ROOT/'Makefile')]
            subprocess.run(command+['clean','OUTPUT='+str(external)],cwd=root,check=True,capture_output=True)
            self.assertFalse((build/'tests').exists());self.assertFalse((build/'unit.o').exists())
            self.assertTrue((build/'guest.xdf').exists());self.assertTrue((build/'optional/cache').exists())
            subprocess.run(command+['distclean','OUTPUT='+str(external)],cwd=root,check=True,capture_output=True)
            self.assertFalse((build/'guest.xdf').exists());self.assertFalse((build/'optional').exists())
            self.assertEqual(external.read_bytes(),b'external guest data')

    def test_capacity_cli_has_sizes_without_traceback_and_preserves_output(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            boot,loader,program,output=[root/n for n in ('boot','loader','DEMO.X','disk.xdf')]
            boot.write_bytes(b'\x60\x00');loader.write_bytes(b'own kernel');program.write_bytes(b'HU'+bytes(62))
            tree=root/'tree';tree.mkdir();(tree/'BIG.DAT').write_bytes(bytes(mkxdf128.DISK_SIZE))
            output.write_bytes(b'guest image')
            result=subprocess.run([sys.executable,str(ROOT/'tools/mkxdf128.py'),str(boot),str(loader),str(program),str(output),'--tree',str(tree)],capture_output=True,text=True)
            self.assertEqual(result.returncode,1)
            self.assertIn('available',result.stderr);self.assertIn('need at least',result.stderr)
            self.assertNotIn('Traceback',result.stderr)
            self.assertEqual(output.read_bytes(),b'guest image')


if __name__ == "__main__":
    unittest.main()
