import tempfile
import unittest
from pathlib import Path

from check_update_matrix import check_evidence


class EvidenceTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.folder = Path(directory.name)
        self.log = self.folder / 'launcher.log'
        for name in ('updates.png', 'novo.png', 'game.png'):
            (self.folder / name).write_bytes(b'\x89PNG\r\n\x1a\n' + bytes(12000))
        for i, step in enumerate(('antes', 'depois')):
            (self.folder / f'dados-{step}.sha256').write_text('f' * 64 + '  game/example')
            (self.folder / f'runtime-{step}.sha256').write_text(str(i) * 64)
        self.trace = ('Update available: 0.61.0 (current 0.53.0)\n'
                      'Update downloaded and verified: 0.61.0\nUpdate helper started\n'
                      '[t10] Test port 0.61.0\n[t20] Test port 0.61.0\n')
        self.log.write_text(self.trace)

    def validate(self):
        check_evidence(self.folder, '0.61.0', 'windows', '0.53.0')

    def test_full_transaction(self):
        self.validate()

    def test_detection_and_download_are_insufficient(self):
        for lines in range(1, 5):
            with self.subTest(lines=lines), self.assertRaises(ValueError):
                self.log.write_text('\n'.join(self.trace.splitlines()[:lines]))
                self.validate()

    def test_repeated_process_is_not_a_second_launch(self):
        self.log.write_text(self.trace.replace('t20', 't10'))
        with self.assertRaises(ValueError):
            self.validate()

    def test_changed_data(self):
        (self.folder / 'dados-depois.sha256').write_text('changed')
        with self.assertRaises(ValueError):
            self.validate()

    def test_stale_runtime(self):
        (self.folder / 'runtime-depois.sha256').write_text('0' * 64)
        with self.assertRaises(ValueError):
            self.validate()


if __name__ == '__main__':
    unittest.main()
