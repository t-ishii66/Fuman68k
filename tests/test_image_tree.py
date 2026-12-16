"""Independent FAT readback for combining licensed command packages."""
from pathlib import Path
import contextlib
import io
import struct
import subprocess
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from image_tree import add_trees
from mkxdf128 import build
import test_fattree

class MergeTests(unittest.TestCase):
    def setUp(self):
        self.model=test_fattree.TreeTests();self.model.setUp();self.addCleanup(self.model.tearDown)
        self.root=self.model.path;self.a=self.model.tree;self.b=self.root/'other';self.b.mkdir()
    def test_shared_directories_and_identical_notices(self):
        for root in (self.a,self.b):(root/'BIN').mkdir();(root/'LICENSES').mkdir();(root/'LICENSES/RUNTIME.TXT').write_bytes(b'original shared notice')
        (self.a/'BIN/ONE.X').write_bytes(b'one');(self.b/'BIN/TWO.X').write_bytes(b'two')
        result,stats=add_trees(self.model.image,(self.a,self.b))
        self.assertEqual(stats['addedfiles'],3)
        roots=self.model.listing(result);cluster=struct.unpack_from('<H',roots[b'BIN        '],26)[0]
        files=self.model.listing(result,cluster)
        for name,data in [(b'ONE     X  ',b'one'),(b'TWO     X  ',b'two')]:self.assertEqual(self.model.contents(result,files[name]),data)
        self.assertEqual((self.a/'LICENSES/RUNTIME.TXT').read_bytes(),b'original shared notice')
    def test_different_duplicate_and_file_directory_conflict(self):
        (self.a/'ONE.TXT').write_bytes(b'old');(self.b/'one.txt').write_bytes(b'new')
        with self.assertRaisesRegex(ValueError,'different duplicate'):add_trees(self.model.image,(self.a,self.b))
        (self.b/'one.txt').unlink();(self.b/'ONE.TXT').mkdir()
        with self.assertRaises(ValueError):add_trees(self.model.image,(self.a,self.b))
    def test_symlink_and_non83_rejected_before_output(self):
        (self.b/'LINK').symlink_to(self.root/'SHELL.X')
        with self.assertRaises(ValueError):add_trees(self.model.image,(self.a,self.b))
        (self.b/'LINK').unlink();(self.b/'LONG-NAME.TXT').write_bytes(b'x')
        with self.assertRaises(ValueError):add_trees(self.model.image,(self.a,self.b))
    def test_multiple_tree_failure_and_output_alias_preserve_old_image(self):
        output=self.root/'old.xdf';output.write_bytes(b'accepted old output')
        (self.b/'BIG.DAT').write_bytes(bytes(1261568))
        with self.assertRaises(ValueError):build(self.root/'boot',self.root/'kernel',self.root/'SHELL.X',output,tree=(self.a,self.b))
        self.assertEqual(output.read_bytes(),b'accepted old output')
        with self.assertRaisesRegex(ValueError,'inside'):build(self.root/'boot',self.root/'kernel',self.root/'SHELL.X',self.b/'new.xdf',tree=(self.a,self.b))
        self.assertFalse((self.b/'new.xdf').exists())
    def test_repeated_cli_tree_matches_combined_api(self):
        (self.a/'ONE.TXT').write_bytes(b'1');(self.b/'TWO.TXT').write_bytes(b'2')
        output=self.root/'multi.xdf'
        subprocess.run([sys.executable,str(Path(__file__).resolve().parents[1]/'tools/mkxdf128.py'),str(self.root/'boot'),str(self.root/'kernel'),str(self.root/'SHELL.X'),str(output),'--tree',str(self.a),'--tree',str(self.b)],check=True,capture_output=True)
        expected,_=add_trees(self.model.image,(self.a,self.b));self.assertEqual(output.read_bytes(),expected)
if __name__=='__main__':unittest.main()
