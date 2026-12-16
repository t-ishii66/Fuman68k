"""Real CLI/codec through a POSIX DOS boundary, including deterministic I/O faults."""
import itertools
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class KconvCLI(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.build = tempfile.TemporaryDirectory(prefix='kconv-cli-build-')
        cls.exe = Path(cls.build.name) / 'kconv'
        subprocess.run([os.environ.get('CC', 'clang'), '-std=c99', '-O1', '-g',
                        '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined',
                        '-I' + str(ROOT / 'tests/kconv_include'),
                        str(ROOT / 'userland/kconv/main.c'),
                        str(ROOT / 'userland/kconv/codec.c'),
                        str(ROOT / 'tests/kconv_host_dos.c'), '-o', str(cls.exe)], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.build.cleanup()

    def invoke(self, data=b'abc', source='utf8', target='sjis', faults=None,
               existing=None, same=False, args=None, status=0):
        with tempfile.TemporaryDirectory(prefix='kconv-cli-case-') as tmp:
            d = Path(tmp)
            inp, out, trace = d/'input', d/'output', d/'trace.json'
            inp.write_bytes(data)
            if same:
                out = inp
            elif existing is not None:
                out.write_bytes(existing)
            env = dict(os.environ, KCONV_TEST_TRACE=str(trace),
                       ASAN_OPTIONS='detect_leaks=1:abort_on_error=1',
                       UBSAN_OPTIONS='halt_on_error=1')
            env.update({'KCONV_TEST_' + k: str(v) for k, v in (faults or {}).items()})
            cmd = args if args is not None else ['-f', source, '-t', target, str(inp), str(out)]
            result = subprocess.run([str(self.exe), *cmd], env=env, capture_output=True, timeout=60)
            self.assertEqual(result.returncode, status, result.stderr)
            self.assertNotIn(b'Sanitizer', result.stderr)
            self.assertEqual(inp.read_bytes(), data)
            meta = json.loads(trace.read_text()) if trace.exists() else {}
            if meta:
                self.assertEqual(meta['stdout'], len(result.stdout))
                self.assertEqual(meta['stderr'], len(result.stderr))
            payload = out.read_bytes() if out.exists() else None
            return payload, meta, result

    def test_six_directions(self):
        text = '日本語 ｶﾅ\\~\r\n\x00\x1a\nend'
        enc = {'sjis': 'shift_jis', 'euc': 'euc_jp', 'utf8': 'utf-8'}
        for a, b in itertools.permutations(enc, 2):
            with self.subTest(source=a, target=b):
                data = text.encode(enc[a])
                out, m, r = self.invoke(data, a, b)
                self.assertEqual(out, text.encode(enc[b]))
                self.assertEqual((m['read1'], m['read2']), (len(data), len(data)))
                self.assertEqual((m['creates'], m['seeks'], m['deletes']), (1, 2, 0))
                self.assertEqual(r.stdout + r.stderr, b'')

    def test_validation_before_create(self):
        cases = [('utf8', b'\xc0\x80', 3), ('utf8', b'\xed\xa0\x80', 3),
                 ('utf8', b'\xf4\x90\x80\x80', 3), ('utf8', b'\xe3\x81', 3),
                 ('sjis', b'\x81', 3), ('sjis', b'\x81\x7f', 3),
                 ('sjis', b'\xfa\x40', 3), ('euc', b'\x8f\xa1', 3),
                 ('utf8', '😀'.encode(), 4)]
        for enc, data, status in cases:
            with self.subTest(enc=enc, data=data):
                out, m, r = self.invoke(data, enc, status=status)
                self.assertIsNone(out)
                self.assertEqual(m['creates'], 0)
                self.assertIn(b'at byte 0\r\n', r.stderr)

    def test_exclusive_output(self):
        for same in (False, True):
            out, m, _ = self.invoke(existing=b'KEEP', same=same, status=1)
            self.assertEqual(out, b'abc' if same else b'KEEP')
            self.assertEqual((m['creates'], m['deletes']), (1, 0))

    def test_bom_and_empty(self):
        out, _, _ = self.invoke(b'\xef\xbb\xbfabc\xef\xbb\xbf', target='utf8')
        self.assertEqual(out, b'abc\xef\xbb\xbf')
        out, m, _ = self.invoke(b'\xef\xbb\xbfabc\xef\xbb\xbf', status=4)
        self.assertIsNone(out)
        self.assertEqual(m['creates'], 0)
        for enc in ('sjis', 'euc', 'utf8'):
            self.assertEqual(self.invoke(b'', enc, 'utf8')[0], b'')

    def test_chunk_boundaries_and_short_writes(self):
        data = ('a'*2047 + '日本語ｱ\r\n\x00\x1a') .encode()
        out, m, _ = self.invoke(data, faults={'READ_CHUNK': 1, 'WRITE_CHUNK': 1})
        expected = data.decode().encode('shift_jis')
        self.assertEqual(out, expected)
        self.assertEqual(m['written'], len(expected))
        self.assertEqual(m['writes'], len(expected))

    def test_large_stream(self):
        data = ('日本語abc\n' * 160000).encode()
        self.assertGreater(len(data), 2_000_000)
        out, m, _ = self.invoke(data)
        self.assertEqual(out, data.decode().encode('shift_jis'))
        self.assertGreater(m['reads'], 1000)

    def test_io_failure_cleanup(self):
        data = b'a'*5000
        for fault in ({'WRITE_FAIL_AT': 7}, {'WRITE_ZERO': 1},
                      {'READ_FAIL_PASS': 2, 'READ_FAIL_AT': 3000},
                      {'CLOSE_FAIL': 'input'}, {'CLOSE_FAIL': 'output'}):
            with self.subTest(fault=fault):
                out, m, r = self.invoke(data, faults=fault, status=1)
                self.assertIsNone(out)
                self.assertEqual(m['deletes'], 1)
                self.assertIn(b'file I/O failed', r.stderr)
        for fault in ({'SEEK_FAIL': 1}, {'SEEK_FAIL_CALL': 2},
                      {'READ_FAIL_PASS': 1, 'READ_FAIL_AT': 7}):
            out, m, _ = self.invoke(data, faults=fault, status=1)
            self.assertIsNone(out)
            self.assertEqual(m['creates'], 0)
            if fault.get('SEEK_FAIL'):
                self.assertEqual((m['read1'], m['read2'], m['reads']), (0, 0, 0))
            if fault.get('SEEK_FAIL_CALL') == 2:
                self.assertEqual((m['read1'], m['read2']), (len(data), 0))
        out, m, r = self.invoke(data, faults={'WRITE_FAIL_AT': 7, 'DELETE_FAIL': 1}, status=1)
        self.assertEqual(out, b'a'*7)
        self.assertEqual(m['deletes'], 1)
        self.assertIn(b'cannot remove incomplete new output', r.stderr)

    def test_usage(self):
        for args in ([], ['-f', 'bad'], ['-f'], ['-x'],
                     ['-f', 'sjis', '-f', 'sjis'], ['-t', 'utf8', '-t', 'euc'],
                     ['-f', 'sjis', '-t', 'utf8', 'a', 'b', 'c']):
            _, m, r = self.invoke(args=args, status=2)
            self.assertTrue(r.stdout.startswith(b'KCONV -f'))
            self.assertEqual(m['opens'], 0)
        _, _, r = self.invoke(args=['--help'])
        self.assertTrue(r.stdout.startswith(b'KCONV -f'))


if __name__ == '__main__':
    unittest.main()
