"""Optional source download integrity and extraction boundaries."""
import hashlib
import json
import sys
from unittest import mock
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

    def test_cache_adaptation_is_bounded_and_fails_closed(self):
        original=b'/* unchanged notice */\nreturn(ddhome ? _RkInitialize(ddhome, 512*10) : -1);\n'
        adapted=canna.bounded_cache_source(original)
        self.assertEqual(adapted.replace(b'_RkInitialize(ddhome, 512)',
                                       b'_RkInitialize(ddhome, 512*10)'),original)
        for unexpected in (b'', adapted, original+original):
            with self.assertRaisesRegex(ValueError,'source changed'):
                canna.bounded_cache_source(unexpected)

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

    def test_source_inventory_rejects_added_file(self):
        canna.fetch(self.archive())
        canna.verify_source_tree()
        (canna.OUT/'source/EXTRA.TXT').write_text('untracked cache material')
        with self.assertRaisesRegex(ValueError,'inventory'):
            canna.verify_source_tree()

    def test_standard_package_inventory_is_exact(self):
        folder=self.root/'package';folder.mkdir()
        for name in canna.STANDARD_DIRS:(folder/name).mkdir(parents=True,exist_ok=True)
        for name in canna.STANDARD_FILES:(folder/name).write_bytes(b'fixture')
        manifest={'files':{name:'unused here' for name in canna.STANDARD_FILES if name!='MANIFEST.TXT'}}
        self.assertTrue(canna.package_inventory_matches(folder,manifest))
        (folder/'EXTRA.TXT').write_text('must not enter the standard disk')
        self.assertFalse(canna.package_inventory_matches(folder,manifest))
        (folder/'EXTRA.TXT').unlink();(folder/'EMPTY').mkdir()
        self.assertFalse(canna.package_inventory_matches(folder,manifest))
        (folder/'EMPTY').rmdir();(folder/'BIN/CANNA.X').unlink()
        (folder/'BIN/CANNA.X').symlink_to(folder/'README.txt')
        self.assertFalse(canna.package_inventory_matches(folder,manifest))

    def test_cached_notices_match_upstream_hashes(self):
        target=self.root/'target';(target/'LICENSES').mkdir(parents=True)
        manifest={'source_hashes':{}}
        for name,original in canna.NOTICE_SOURCES.items():
            path=target/'LICENSES'/name;path.write_bytes(('original '+name).encode())
            manifest['source_hashes'][original]=canna.sha(path)
        self.assertTrue(canna.notices_match(target,manifest))
        path.write_text('damaged notice')
        self.assertFalse(canna.notices_match(target,manifest))

    def test_ensure_local_archive_is_used_without_network(self):
        archive=self.archive()
        with mock.patch.object(canna.urllib.request,'urlopen',side_effect=AssertionError('network used')):
            with mock.patch.object(canna,'verify_source_tree',side_effect=RuntimeError('after fetch')):
                with self.assertRaisesRegex(RuntimeError,'after fetch'):
                    canna.ensure(None,'cc',archive=archive)
        self.assertEqual((canna.OUT/'source/COPYRIGHT').read_bytes(),b'fixture permission notice\n')
        self.assertEqual((canna.OUT/'Canna38p1.tar.xz').read_bytes(),archive.read_bytes())
        archive.write_bytes(b'corrupt supplied archive')
        with self.assertRaisesRegex(ValueError,'SHA-256'):
            canna.ensure(None,'cc',archive=archive)

    def test_cli_ensure_propagates_archive_and_diagnostic(self):
        archive=self.root/'offline.tar'
        with mock.patch.object(sys,'argv',['canna.py','ensure','--archive',str(archive),'--with-diagnostic']):
            with mock.patch.object(canna,'ensure') as prepare:
                canna.main()
        prepare.assert_called_once_with(None,'cc',archive,True)

    def test_diagnostic_bundle_is_separate_and_ensure_reuses_it(self):
        archive=self.archive();canna.fetch(archive)
        target=canna.OUT/'target';(target/'LICENSES').mkdir(parents=True)
        (target/'CANNA.X').write_bytes(b'own converter fixture')
        (target/'CANCHK.X').write_bytes(b'own diagnostic fixture')
        manifest={'recipe_sha256':canna.sha(MODULE),'fep_abi_sha256':canna.sha(canna.ROOT/'src/fep_bridge.h'),
                  'adapter_hashes':{'input.c':canna.sha(canna.ROOT/'userland/canna/input.c')},
                  'input_executable_sha256':canna.sha(target/'CANNA.X'),
                  'executable_sha256':canna.sha(target/'CANCHK.X'),'source_hashes':{}}
        for name,source in canna.NOTICE_SOURCES.items():
            (target/'LICENSES'/name).write_bytes(('fixture notice '+name).encode())
            manifest['source_hashes'][source]=canna.sha(target/'LICENSES'/name)
        (target/'manifest.json').write_text(json.dumps(manifest))
        dictionaries=canna.OUT/'dictionaries';generated={}
        for name in ('grammar/fuzokugo.cbd','words/iroha.cbd','words/iroha.cld','words/dics.dir'):
            path=dictionaries/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(('own fixture '+name).encode())
            generated[name]={'sha256':canna.sha(path)}
        generation={'recipe_sha256':canna.sha(MODULE.with_name('canna_dictionary.py')),'generated':generated}
        (dictionaries/'generation.json').write_text(json.dumps(generation))
        canna.package()
        standard=(canna.OUT/'package/MANIFEST.TXT').read_bytes()
        with mock.patch.object(canna,'build',side_effect=AssertionError('unexpected rebuild')):
            canna.ensure(None,'cc',archive=archive,with_diagnostic=True)
            diagnostic=canna.OUT/'package-diagnostic'
            self.assertEqual((diagnostic/'BIN/CANCHK.X').read_bytes(),b'own diagnostic fixture')
            self.assertFalse((canna.OUT/'package/BIN/CANCHK.X').exists())
            self.assertEqual((canna.OUT/'package/MANIFEST.TXT').read_bytes(),standard)
            bundled=json.loads((diagnostic/'MANIFEST.TXT').read_text())
            self.assertTrue(canna.package_inventory_matches(diagnostic,bundled,True))
            stamp=(diagnostic/'MANIFEST.TXT').stat().st_mtime_ns
            canna.ensure(None,'cc',archive=archive,with_diagnostic=True)
            self.assertEqual((diagnostic/'MANIFEST.TXT').stat().st_mtime_ns,stamp)


if __name__=='__main__':
    unittest.main()
