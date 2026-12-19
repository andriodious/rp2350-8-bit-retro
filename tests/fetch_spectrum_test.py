"""Exercise Spectrum downloads without a network connection or game data."""
import hashlib
import importlib.util
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch
import zipfile

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('fetch_spectrum', ROOT / 'scripts/fetch-spectrum.py')
fetch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fetch)
DATA = b'test snapshot'


class SpectrumFetchTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dest = Path(tmp.name) / 'ELITE.SNA'
        self.urls = []
        for p in (patch.object(fetch, 'DEST', self.dest),
                  patch.dict(fetch.CONFIG, bytes=len(DATA), sha256=hashlib.sha256(DATA).hexdigest()),
                  patch.dict(fetch.os.environ, SPECTRUM_ELITE_FILE=''),
                  patch('time.sleep'), patch.object(subprocess, 'run', side_effect=self.download)):
            p.start()
            self.addCleanup(p.stop)

    def download(self, cmd, check):
        self.urls.append(next(x for x in cmd if x.startswith('http')))
        path = Path(cmd[cmd.index('-o') + 1])
        response = next(self.responses)
        if response == 'timeout':
            raise subprocess.CalledProcessError(28, cmd)
        if response == 'html':
            path.write_bytes(b'<html>Temporary error</html>')
            return
        with zipfile.ZipFile(path, 'w') as z:
            for name, data in response:
                z.writestr(name, data)

    def test_invalid_success_uses_alternate(self):
        self.responses = iter(['html', [('dir/elite.sna', DATA)]])
        fetch.main()
        self.assertEqual(self.dest.read_bytes(), DATA)
        self.assertEqual(self.urls, [fetch.CONFIG['download'], fetch.CONFIG['fallback']])
        fetch.main()
        self.assertEqual(len(self.urls), 2)

    def test_transient_failure_and_wrong_hash(self):
        self.responses = iter(['timeout', [('ELITE.SNA', b'x' * len(DATA))], [('ELITE.SNA', DATA)]])
        fetch.main()
        self.assertEqual(self.dest.read_bytes(), DATA)
        self.assertEqual(len(self.urls), 3)

    def test_exhaustion_leaves_no_snapshot(self):
        for response in ('html', [('ELITE.SNA', DATA), ('other/elite.sna', DATA)],
                         [('ELITE.SNA', DATA[:-1])], [('ELITE.SNA', b'x' * len(DATA))]):
            with self.subTest(response=response):
                self.urls.clear()
                self.responses = iter([response] * 4)
                with self.assertRaisesRegex(RuntimeError, 'verified Spectrum'):
                    fetch.main()
                self.assertEqual(len(self.urls), 4)
                self.assertEqual(list(self.dest.parent.iterdir()), [])

    def test_invalid_cache_is_preserved(self):
        self.dest.write_bytes(b'private')
        with self.assertRaisesRegex(RuntimeError, 'not overwritten'):
            fetch.main()
        self.assertEqual(self.dest.read_bytes(), b'private')
        self.assertFalse(self.urls)

    def test_offline_has_no_network_fallback(self):
        source = self.dest.with_name('input')
        fetch.os.environ['SPECTRUM_ELITE_FILE'] = str(source)
        source.write_bytes(b'wrong')
        with self.assertRaisesRegex(RuntimeError, 'SHA-256'):
            fetch.main()
        self.assertFalse(self.dest.exists())
        source.write_bytes(DATA)
        fetch.main()
        self.assertEqual(self.dest.read_bytes(), DATA)
        self.assertFalse(self.urls)


if __name__ == '__main__':
    unittest.main()
