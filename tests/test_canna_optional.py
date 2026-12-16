"""Optional source download integrity and extraction boundaries."""
import hashlib
import importlib.util
import io
from pathlib import Path
import tarfile
import tempfile
import unittest

MODULE=Path(__file__).resolve().parents[1]/'tools/optional/canna.py'
spec=importlib.util.spec_from_file_location('fuman_canna',MODULE)
canna=importlib.util.module_from_spec(spec)
spec.loader.exec_module(canna)


class FetchTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.root=Path(self.temp.name)
        self.old_out,self.old_digest=canna.OUT,canna.DIGEST
        canna.OUT=self.root/'build'

    def tearDown(self):
        canna.OUT,canna.DIGEST=self.old_out,self.old_digest
        self.temp.cleanup()

    def archive(self,name='Canna38p1/COPYRIGHT',link=False):
        path=self.root/'input.tar'
        with tarfile.open(path,'w') as archive:
            entry=tarfile.TarInfo(name)
            if link:
                entry.type=tarfile.SYMTYPE;entry.linkname='../outside'
                archive.addfile(entry)
            else:
                data=b'fixture permission notice\n';entry.size=len(data)
                archive.addfile(entry,io.BytesIO(data))
        canna.DIGEST=hashlib.sha256(path.read_bytes()).hexdigest()
        return path

    def test_plain_tar_and_existing_source_preserved(self):
        source=self.archive()
        canna.fetch(source)
        notice=canna.OUT/'source/COPYRIGHT'
        self.assertEqual(notice.read_bytes(),b'fixture permission notice\n')
        notice.write_bytes(b'local edit')
        with self.assertRaisesRegex(ValueError,'already exists'):
            canna.fetch(source)
        self.assertEqual(notice.read_bytes(),b'local edit')

    def test_checksum_rejected_before_copy(self):
        source=self.archive();canna.DIGEST='0'*64
        with self.assertRaisesRegex(ValueError,'SHA-256'):
            canna.fetch(source)
        self.assertFalse((canna.OUT/'source').exists())
        self.assertFalse((canna.OUT/'Canna38p1.tar.xz').exists())

    def test_cached_corruption_rejected(self):
        source=self.archive();canna.OUT.mkdir()
        (canna.OUT/'Canna38p1.tar.xz').write_bytes(b'broken')
        with self.assertRaisesRegex(ValueError,'SHA-256'):
            canna.fetch()
        self.assertFalse((canna.OUT/'source').exists())

    def test_unsafe_members_rejected_without_source(self):
        for name,link in [('Canna38p1/../outside',False),('/tmp/outside',False),
                          ('OtherRoot/file',False),('Canna38p1/link',True)]:
            with self.subTest(name=name):
                source=self.archive(name,link)
                with self.assertRaisesRegex(ValueError,'Unsafe archive'):
                    canna.fetch(source)
                self.assertFalse((canna.OUT/'source').exists())
        self.assertFalse((self.root/'outside').exists())


if __name__=='__main__':
    unittest.main()
