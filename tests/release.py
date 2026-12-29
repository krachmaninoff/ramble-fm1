"""Offline release guards; run from the project root."""
import hashlib
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import package
import preflight


class ReleaseTests(unittest.TestCase):
    def test_only_new_stable_tags(self):
        for tag in ('v1.0.0', 'v0.9.9', 'v01.0.1', '1.0.1', 'v1.2', 'v1.0.1-rc.1',
                    'v1.0.1+test', 'v1.0.1/other', 'v1.0.1;exit', 'v1.0.1\n'):
            with self.subTest(tag=tag), self.assertRaises(SystemExit):
                package.release_version(tag)
        self.assertEqual(package.release_version('v1.10.0'), '1.10.0')

    def test_self_listing_does_not_hide_collisions(self):
        own = dict(product=package.PRODUCT, repo='krachmaninoff/ramble-fm1', ident=package.PRODUCT)
        catalog = dict(firmwares=[own], reserved=[])
        package.check_id(package.PRODUCT, catalog)
        for other in (dict(own, repo='other/ramble-fm1'), dict(product='FM-1_62873105', ident=r'FM-1_6287\d{4}')):
            with self.assertRaises(ValueError):
                package.check_id(package.PRODUCT, dict(catalog, firmwares=[own, other]))
        with self.assertRaises(ValueError):
            package.check_id(package.PRODUCT, dict(catalog, reserved=[own]))

    @patch.dict(os.environ, RAMBLE_RELEASE_TAG='v1.0.1')
    def test_release_is_exclusive_and_bound_to_candidate(self):
        from contextlib import chdir
        with tempfile.TemporaryDirectory() as temp, chdir(temp):
            out = Path('build')
            (out / 'candidates').mkdir(parents=True)
            data = b'fresh'
            digest = hashlib.sha256(data).hexdigest()
            candidate = out / 'candidates' / f'RAMBLE-development-{digest[:12]}.fwsc'
            candidate.write_bytes(data)
            old = out / 'candidates' / 'RAMBLE-1.0.0.fwsc'
            old.write_bytes(b'old')
            with self.assertRaises(SystemExit):
                package.stage_release(old)
            package.stage_release(candidate)
            self.assertEqual((out / 'release/RAMBLE-1.0.1.fwsc').read_bytes(), data)
            self.assertEqual((out / 'release.sha256').read_text(), digest)
            with self.assertRaises(FileExistsError):
                package.stage_release(candidate)
            (out / 'release/extra.fwsc').touch()
            with self.assertRaises(SystemExit):
                preflight.check_release(out, '1.0.1')


if __name__ == '__main__':
    unittest.main()
