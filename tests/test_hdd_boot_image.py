"""Independent verification of original native HDD envelope and protections."""
from pathlib import Path
import sys,struct,tempfile,unittest
from unittest import mock
import subprocess
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'tools'))
import mkxdf128,mkhds_boot,build_hdd
class HddBootImageTests(unittest.TestCase):
 def setUp(self):
  self.tmp=tempfile.TemporaryDirectory();self.p=Path(self.tmp.name)
  (self.p/'boot').write_bytes(b'\x60\x00');(self.p/'loader').write_bytes(b'original loader')
  program=bytearray(66);program[:2]=b'HU';struct.pack_into('>I',program,12,2);program[64:]=b'\x4e\x75';(self.p/'SHELL.X').write_bytes(program)
  mkxdf128.build(self.p/'boot',self.p/'loader',self.p/'SHELL.X',self.p/'volume',user_entry=True)
  self.volume=(self.p/'volume').read_bytes();self.ipl=b'\x60\x00'+bytes(1022);(self.p/'ipl').write_bytes(self.ipl)
 def tearDown(self):self.tmp.cleanup()
 def test_envelope_offsets_and_full_volume_preservation(self):
  raw=mkhds_boot.render(self.ipl,self.volume);self.assertEqual(len(raw),16*1024*1024)
  self.assertEqual(raw[:8],b'X68SCSI1');self.assertEqual(struct.unpack_from('>HI',raw,8),(512,32768))
  self.assertEqual(raw[1024:2048],self.ipl);self.assertEqual(raw[2048:2052],b'X68K')
  self.assertEqual(struct.unpack_from('>II',raw,2072),(0x02000020,1232))
  self.assertEqual(raw[32768:32768+len(self.volume)],self.volume)
  self.assertEqual(raw[32768+len(self.volume):-32],bytes(len(raw)-32768-len(self.volume)-32))
  self.assertTrue(raw[-32:].startswith(b'FUMANBOOT-END-GUARD'))
 def test_bad_geometry_chain_and_boot_are_rejected(self):
  for offset in (11,13,14,16,17,19,22,32,5*1024+26,1027):
   bad=bytearray(self.volume);bad[offset]^=1
   with self.subTest(offset=offset),self.assertRaises(ValueError):mkhds_boot.render(self.ipl,bytes(bad))
  with self.assertRaises(ValueError):mkhds_boot.render(bytes(1024),self.volume)
 def test_existing_output_and_inputs_remain_unchanged(self):
  out=self.p/'disk.hds';mkhds_boot.update(self.p/'ipl',self.p/'volume',out);before=out.read_bytes()
  with self.assertRaises(FileExistsError):mkhds_boot.update(self.p/'ipl',self.p/'volume',out)
  self.assertEqual(out.read_bytes(),before)
  with self.assertRaises(ValueError):mkhds_boot.update(self.p/'ipl',self.p/'volume',self.p/'volume')
  self.assertEqual((self.p/'volume').read_bytes(),self.volume)
 def test_dangling_output_symlink_rejected_before_build(self):
  target=self.p/'missing-target';link=self.p/'linked.hds';link.symlink_to(target)
  with mock.patch.object(sys,'argv',['build_hdd','--output',str(link)]),mock.patch.object(subprocess,'run') as run:
   with self.assertRaises(FileExistsError):build_hdd.main()
   run.assert_not_called()
  self.assertTrue(link.is_symlink());self.assertFalse(target.exists())
 def test_invalid_kernel_profile_rejected(self):
  for mode in ('2','','0 1'):
   result=subprocess.run(['make','-n','HDD_BOOT='+mode,'parts'],cwd=ROOT,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
   self.assertNotEqual(result.returncode,0)
   self.assertIn(b'HDD_BOOT must be 0 or 1',result.stderr)
if __name__=='__main__':unittest.main()
