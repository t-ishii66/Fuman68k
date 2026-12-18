"""Independent FAT decoding of tree insertion, capacity and rejection boundaries."""
import importlib.util
from pathlib import Path
import struct
import sys
import tempfile
import unittest

TOOLS=Path(__file__).resolve().parents[1]/'tools'
sys.path.insert(0,str(TOOLS))
from fattree import add_tree
from mkxdf128 import build

class TreeTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.path=Path(self.temp.name)
        (self.path/'boot').write_bytes(b'\x60\x00');(self.path/'kernel').write_bytes(b'own loader')
        (self.path/'SHELL.X').write_bytes(b'HU'+bytes(62))
        build(self.path/'boot',self.path/'kernel',self.path/'SHELL.X',self.path/'seed.xdf')
        self.image=(self.path/'seed.xdf').read_bytes();self.tree=self.path/'tree';self.tree.mkdir()
    def tearDown(self):self.temp.cleanup()
    def geometry(self,raw):
        b=int.from_bytes(raw[11:13],'little');r=int.from_bytes(raw[14:16],'little');f=raw[16];s=int.from_bytes(raw[22:24],'little');n=int.from_bytes(raw[17:19],'little');root=(r+f*s)*b;data=root+((n*32+b-1)//b)*b;return b,r,s,root,data,n
    def chain(self,raw,c):
        b,r,s,_,_,_=self.geometry(raw);fat=raw[r*b:(r+s)*b];out=[]
        while c:
            self.assertNotIn(c,out);out.append(c);p=c+c//2;v=int.from_bytes(fat[p:p+2],'little');v=(v>>4 if c&1 else v)&4095
            if v>=4088:break
            self.assertGreaterEqual(v,2);c=v
        return out
    def listing(self,raw,first=0):
        b,r,s,root,data,n=self.geometry(raw)
        offsets=range(root,root+n*32,32) if not first else [data+(c-2)*b+i for c in self.chain(raw,first) for i in range(0,b,32)]
        entries={}
        for o in offsets:
            e=raw[o:o+32]
            if e[0]==0:break
            if e[0]!=229:entries[e[:11]]=e
        return entries
    def contents(self,raw,e):
        b,_,_,_,data,_=self.geometry(raw);c,size=struct.unpack_from('<HI',e,26)
        return b''.join(raw[data+(v-2)*b:data+(v-1)*b] for v in self.chain(raw,c))[:size]
    def test_nested_large_directory_empty_file_preservation(self):
        d=self.tree/'BIN';d.mkdir();(d/'DEEP').mkdir();(d/'DEEP'/'CODE.X').write_bytes(bytes(range(256))*9)
        for i in range(40):(d/('F%03d.TXT'%i)).write_bytes(b'')
        out,stats=add_tree(self.image,self.tree);self.assertEqual(stats['addedfiles'],41)
        b,r,s,root,data,n=self.geometry(out);old=self.listing(self.image);new=self.listing(out)
        self.assertEqual(out[:b],self.image[:b]);self.assertEqual(out[data:data+137*b],self.image[data:data+137*b])
        for name,e in old.items():self.assertEqual(new[name],e)
        self.assertEqual(out[r*b:(r+s)*b],out[(r+s)*b:(r+2*s)*b])
        first=struct.unpack_from('<H',new[b'BIN        '],26)[0];self.assertEqual(len(self.chain(out,first)),2)
        entries=self.listing(out,first);self.assertEqual(struct.unpack_from('<H',entries[b'.          '],26)[0],first);self.assertEqual(struct.unpack_from('<H',entries[b'..         '],26)[0],0)
        sub=struct.unpack_from('<H',entries[b'DEEP       '],26)[0];de=self.listing(out,sub);self.assertEqual(struct.unpack_from('<H',de[b'..         '],26)[0],first)
        self.assertEqual(self.contents(out,de[b'CODE    X  ']),bytes(range(256))*9)
        self.assertEqual(struct.unpack_from('<HI',entries[b'F000    TXT'],26),(0,0))
    def test_exact_capacity_and_one_byte_over(self):
        _,base=add_tree(self.image,self.tree);(self.tree/'FILL.DAT').write_bytes(b'Z'*base['free_bytes']);out,stats=add_tree(self.image,self.tree);self.assertEqual(stats['free_bytes'],0);self.assertEqual(len(out),len(self.image))
        (self.tree/'FILL.DAT').write_bytes(b'Z'*(base['free_bytes']+1));before=self.image
        with self.assertRaises(ValueError):add_tree(self.image,self.tree)
        self.assertEqual(self.image,before)
    def test_case_duplicates_and_existing_names(self):
        (self.tree/'shell.x').write_bytes(b'x')
        with self.assertRaises(ValueError):add_tree(self.image,self.tree)
        (self.tree/'shell.x').unlink();(self.tree/'one').write_bytes(b'x');(self.tree/'ONE').write_bytes(b'y')
        with self.assertRaises(ValueError):add_tree(self.image,self.tree)
    def test_root_full_not_data_full(self):
        raw=bytearray(self.image);_,_,_,root,_,n=self.geometry(raw)
        for i in range(3,n):
            e=bytearray(32);e[:11]=('E%07d'%i+'   ').encode();e[11]=32;raw[root+i*32:root+(i+1)*32]=e
        (self.tree/'NEW.TXT').write_bytes(b'')
        with self.assertRaisesRegex(ValueError,'root directory'):add_tree(bytes(raw),self.tree)
    def test_reject_symlink_fifo_unsafe_and_corruption(self):
        (self.tree/'LINK').symlink_to(self.path/'SHELL.X')
        with self.assertRaises(ValueError):add_tree(self.image,self.tree)
        (self.tree/'LINK').unlink();(self.tree/'TOO-LONG-NAME').write_bytes(b'')
        with self.assertRaises(ValueError):add_tree(self.image,self.tree)
        (self.tree/'TOO-LONG-NAME').unlink()
        import os
        os.mkfifo(self.tree/'FIFO')
        with self.assertRaises(ValueError):add_tree(self.image,self.tree)
        (self.tree/'FIFO').unlink();raw=bytearray(self.image);raw[3072]^=1
        with self.assertRaisesRegex(ValueError,'mirrors'):add_tree(bytes(raw),self.tree)
    def test_reject_previous_kernel_slot_size(self):
        raw=bytearray(self.image);_,_,_,root,_,_=self.geometry(raw)
        struct.pack_into('<I',raw,root+28,128*1024)
        with self.assertRaisesRegex(ValueError,'fixed 136-sector'):
            add_tree(bytes(raw),self.tree)

    def test_empty_tree_byte_exact(self):
        out,stats=add_tree(self.image,self.tree);self.assertEqual(out,self.image);self.assertEqual(stats['addedfiles'],0)

if __name__=='__main__':unittest.main()
