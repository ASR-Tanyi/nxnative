"""A checkout pins executable bytes independently of the downloaded release."""
import hashlib
import io
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'dm/tools'))
import native_release as release


class NativeRelease(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.repo = Path(tmp.name)
        self.payloads = {k: (k + '-binary').encode() for k in release.TOOLS}
        self.sums = {k: hashlib.sha256(v).hexdigest() for k, v in self.payloads.items()}
        self.tag = 'native-tools-mac15-tmp-' + 'a' * 40
        self.lock = {'repository': 'ASR-Tanyi/nxnative', 'tag': self.tag, 'sha256': self.sums}
        (self.repo / release.LOCK).parent.mkdir(parents=True)
        self.write_lock()
        self.urls = []

    def write_lock(self):
        (self.repo / release.LOCK).write_text(json.dumps(self.lock))

    def fetch(self, url, **kwargs):
        self.urls.append(url)
        return io.BytesIO(self.payloads[url.rsplit('/', 1)[1]])

    def install(self):
        with patch.object(release.urllib.request, 'urlopen', side_effect=self.fetch):
            release.ensure(self.repo, lambda msg: None)

    def test_clean_checkout_offline_reuse_and_repair(self):
        self.install()
        self.assertEqual(self.urls, [f'https://github.com/ASR-Tanyi/nxnative/releases/download/{self.tag}/{n}' for n in release.TOOLS])
        self.urls.clear()
        nx = self.repo / release.TOOLS['nx_extract']
        nx.chmod(0o644)
        self.install()
        self.assertEqual(self.urls, [])
        self.assertEqual(nx.stat().st_mode & 0o777, 0o755)
        nx.write_bytes(b'corrupt')
        self.install()
        self.assertEqual(len(self.urls), 1)
        self.assertEqual(nx.read_bytes(), self.payloads['nx_extract'])

    def test_wrong_download_preserves_local_files(self):
        old = self.repo / release.TOOLS['nx_extract']
        old.parent.mkdir(parents=True)
        old.write_bytes(b'old')
        self.payloads['spirv-cross'] = b'invalid'
        with self.assertRaisesRegex(release.Error, 'spirv-cross SHA-256 mismatch'):
            self.install()
        self.assertEqual(old.read_bytes(), b'old')
        self.assertFalse((self.repo / release.TOOLS['dmsh_xlate']).exists())
        self.assertFalse(list(self.repo.rglob('.*-*')))

    def test_invalid_pin_stops_before_download(self):
        self.sums['nx_extract'] = '0' * 16
        self.write_lock()
        with self.assertRaisesRegex(release.Error, 'full SHA-256'):
            self.install()
        self.assertEqual(self.urls, [])

    def test_bootstrap_is_an_exact_commit(self):
        del self.lock['tag']
        self.lock['bootstrap_commit'] = 'b' * 40
        self.write_lock()
        self.install()
        self.assertEqual(self.urls, [f"https://raw.githubusercontent.com/ASR-Tanyi/nxnative/{'b' * 40}/{p}" for p in release.TOOLS.values()])

    def test_publisher_pins_released_files_and_preserves_metal_versions(self):
        assets = self.repo / 'assets'
        assets.mkdir()
        for name, data in self.payloads.items():
            (assets / name).write_bytes(data)
        sums = assets / 'SHA256SUMS'
        sums.write_text('wrong\n')
        with self.assertRaisesRegex(release.Error, 'SHA256SUMS'):
            release.pin(self.repo, self.lock['repository'], self.tag, assets)
        sums.write_text(''.join(f'{self.sums[name]}  {name}\n' for name in sorted(self.sums)))
        chain = Path('dm/gfx/tools/dmsh_chain.lock')
        (self.repo / chain).parent.mkdir(parents=True)
        shutil.copyfile(ROOT / chain, self.repo / chain)
        original = (self.repo / chain).read_text().splitlines()
        with patch.object(release.subprocess, 'check_output', return_value='1234567890abcdef\n'), patch.object(release.subprocess, 'run') as header:
            release.pin(self.repo, self.lock['repository'], self.tag, assets)
        self.assertEqual(json.loads((self.repo / release.LOCK).read_text()), self.lock)
        updated = (self.repo / chain).read_text().splitlines()
        self.assertEqual([v for v in updated if v.startswith('metal_')], [v for v in original if v.startswith('metal_')])
        self.assertIn('dmsh_xlate\t' + self.sums['dmsh_xlate'][:16], updated)
        self.assertIn('spirv-cross\t' + self.sums['spirv-cross'][:16], updated)
        self.assertIn('xlate_source\t1234567890abcdef', updated)
        self.assertIn('--header', header.call_args.args[0])
