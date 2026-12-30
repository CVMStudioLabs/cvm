"""Offline tests for the version policy and GitHub download staging."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'scripts'))
from release import SUFFIXES, assemble, read_version


class Release(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.source = self.root/'packages'
        self.source.mkdir()
        self.output = self.root/'release'
        self.commit = 'abcd' * 10

    def stage(self, version='1.2.3', tag=None):
        assemble(self.source, self.output, version, self.commit, tag)

    def packages(self, version='1.2.3'):
        for suffix in SUFFIXES:
            path = self.source/f'CVMStudio-{version}-{suffix}'
            path.write_bytes(suffix.encode())
        return path

    def test_updates(self):
        from unittest.mock import patch
        from studio_updates import compare, lookup
        self.assertIn('newer stable release is available', compare('0.1.0-dev.1', 'v0.1.0'))
        self.assertIn('newer stable release is available', compare('0.9.1', 'v0.10.0'))
        self.assertIn('No newer', compare('1.0.0', 'v1.0.0'))
        self.assertIn('No newer', compare('1.0.0-dev.2', 'v0.9.0'))
        with patch('studio_updates.http.client.HTTPSConnection') as factory:
            response = factory.return_value.getresponse.return_value
            response.status = 404
            self.assertIn('No stable', lookup('0.1.0'))
            response.status = 200
            response.read.return_value = b'{"tag_name":"v2.0.0"}'
            self.assertIn('v2.0.0', lookup('0.1.0'))
            self.assertEqual(factory.return_value.request.call_args[0][:2],
                             ('GET', '/repos/CVMStudioLabs/cvm/releases/latest'))
            self.assertIn('https://github.com/CVMStudioLabs/cvm/releases', compare('1.0.0', 'v2.0.0'))
            response.read.return_value = b'{"tag_name":"unexpected"}'
            self.assertRaises(ValueError, lookup, '1.0.0')
            factory.return_value.close.assert_called()

    def test_firmware(self):
        import struct
        from studio_firmware import NAME, monitor_image
        path = self.root/NAME
        self.assertRaises(FileNotFoundError, monitor_image, self.root, '1.2.3')
        block = bytearray(512)
        struct.pack_into('<8I', block, 0, 0x0a324655, 0x9e5d5157, 0x2000,
                         0x10000000, 256, 0, 1, 0xe48bff59)
        struct.pack_into('<I', block, 508, 0x0ab16f30)
        payload = b'1.2.3\0CVM %s pico2 Cortex-M33\0CHECKSUM'
        block[32:32 + len(payload)] = payload
        path.write_bytes(block)
        self.assertEqual(monitor_image(self.root, '1.2.3'), block)
        self.assertRaises(ValueError, monitor_image, self.root, '1.2.4')
        for offset in (0, 8, 12, 16, 20, 24, 28, 32, 508):
            invalid = block.copy()
            invalid[offset] ^= 1
            path.write_bytes(invalid)
            self.assertRaises(ValueError, monitor_image, self.root, '1.2.3')
        path.write_bytes(block[:-1])
        self.assertRaises(ValueError, monitor_image, self.root, '1.2.3')

        from studio_firmware import RISCV_NAME
        rv = self.root/RISCV_NAME
        rv.write_bytes(block)
        self.assertRaises(ValueError, monitor_image, self.root, '1.2.3', 'riscv')
        struct.pack_into('<I', block, 28, 0xe48bff5a)
        rv.write_bytes(block)
        self.assertRaises(ValueError, monitor_image, self.root, '1.2.3', 'riscv')
        block = block.replace(b'Cortex-M33', b'Hazard3\0\0\0')
        rv.write_bytes(block)
        self.assertEqual(monitor_image(self.root, '1.2.3', 'riscv'), block)
        path.write_bytes(block)
        self.assertRaises(ValueError, monitor_image, self.root, '1.2.3')

    def test_processor(self):
        from studio_monitor_client import processor, board_summary
        info = 'CVM 1.2.3 pico2 Hazard3 MON1 DBG1 CELL1'
        self.assertIn('Hazard3 (RISC-V)', board_summary(info, 'USB'))
        self.assertEqual(processor(info.replace('Hazard3', 'Cortex-M33')), 'Cortex-M33')
        for bad in ('', 'CVM', 'CVM 1 pico2 unknown MON1 Hazard3', 'CVM 1 other Hazard3 MON1'):
            self.assertIsNone(processor(bad))

    def test_metadata(self):
        from unittest.mock import patch
        from studio_metadata import describe
        import types
        tkinter = types.SimpleNamespace(TclVersion=8.6, TkVersion=8.6,
            Tcl=lambda: types.SimpleNamespace(eval=lambda name: str(self.root)))
        sdk = self.root/'sdk'
        (sdk/'share/cvm').mkdir(parents=True)
        docs = sdk/'share/doc/cvm'
        docs.mkdir(parents=True)
        (self.root/'libsample.so.1').touch()
        with patch.dict(sys.modules, tkinter=tkinter), patch('studio_metadata.metadata.distribution') as package, patch.dict(
                'os.environ', GITHUB_SHA=self.commit):
            package.return_value.files = []
            describe(self.root, sdk, '1.2.3', 'example', 'x86_64')
        self.assertIn(self.commit[:12], (sdk/'share/cvm/build.txt').read_text(encoding='utf-8'))
        self.assertIn('libsample.so.1', (docs/'notices.md').read_text(encoding='utf-8'))

    def test_dmg(self):
        import runpy
        script = Path(__file__).resolve().parents[1]/'scripts/dmg-settings.py'
        layout = runpy.run_path(str(script), init_globals={'defines': {'app': 'CVMStudio.app'}})
        self.assertEqual(layout['symlinks']['Applications'], '/Applications')
        self.assertEqual(set(layout['icon_locations']), {'CVMStudio.app', 'Applications'})
        self.assertTrue(script.with_name('dmg.png').is_file())

    def test_icons(self):
        folder = Path(__file__).resolve().parents[1]/'themes'
        for suffix, magic in [('png', b'\x89PNG'), ('ico', b'\0\0\1\0'), ('icns', b'icns')]:
            self.assertTrue((folder/('studio.'+suffix)).read_bytes().startswith(magic))

    def test_baseline(self):
        from compatibility import check_versions
        for mac, good, bad in [(True, 'minos 12.0', 'minos 15.0'),
                               (False, 'GLIBC_2.9 GLIBC_2.35', 'GLIBC_2.38')]:
            check_versions('runtime', good, mac)
            self.assertRaises(ValueError, check_versions, 'runtime', bad, mac)

    def test_header(self):
        header = self.root/'include/cvm_version.h'
        header.parent.mkdir()
        for version in ('1.2.3', '0.1.0-dev.1', '1.2.3-rc.12', '1.2', '01.2.3',
                        '1.2.3-rc.03', '1.2.3-beta', '1.2.3/path'):
            header.write_text(f'#define CVM_VERSION "{version}"\n')
            if version in ('1.2.3', '0.1.0-dev.1', '1.2.3-rc.12'):
                self.assertEqual(read_version(self.root), version)
            else:
                self.assertRaises(ValueError, read_version, self.root)

    def test_tag(self):
        self.packages()
        for tag in ('1.2.3', 'v1.2.4', 'v1.2.3-dev.1', ''):
            self.assertRaises(ValueError, self.stage, tag=tag)

    def test_packages(self):
        path = self.packages()
        path.unlink()
        self.assertRaises(ValueError, self.stage)
        path.touch()
        self.assertRaises(ValueError, self.stage)
        self.packages()
        self.packages('1.2.2')
        self.assertRaises(ValueError, self.stage)

    def test_stable(self):
        self.packages()
        self.stage(tag='v1.2.3')
        manifest = json.loads((self.output/'manifest.json').read_text())
        self.assertFalse(manifest['prerelease'])
        self.assertEqual(manifest['commit'], self.commit)
        self.assertEqual(len(manifest['packages']), 6)
        self.assertEqual(manifest['recommended']['linux-x86_64'],
                         'CVMStudio-1.2.3-linux-x86_64.AppImage')
        self.assertIn('CVMStudio-1.2.3-linux-x86_64.tar.gz', manifest['packages'])
        for name in manifest['recommended'].values():
            self.assertIn(name, manifest['packages'])
        for name in manifest['packages']:
            self.assertEqual(manifest['sizes'][name], (self.output/name).stat().st_size)
        lines = (self.output/'SHA256SUMS').read_text().splitlines()
        self.assertEqual(len(lines), 7)
        for line in lines:
            sha, name = line.split()
            self.assertEqual(sha, hashlib.sha256((self.output/name).read_bytes()).hexdigest())
            if name != 'manifest.json':
                self.assertEqual(sha, manifest['packages'][name])
        self.assertRaises(FileExistsError, self.stage)

    def test_prerelease(self):
        self.packages('0.1.0-rc.1')
        self.stage('0.1.0-rc.1')
        self.assertTrue(json.loads((self.output/'manifest.json').read_text())['prerelease'])


if __name__ == '__main__':
    unittest.main()
