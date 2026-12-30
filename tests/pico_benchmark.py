"""Offline checks for the opt-in physical Pico 2 benchmark."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'benchmarks'))
import pico2


class BoardBenchmark(unittest.TestCase):
    def test_protocol(self):
        board = Mock()
        board.upload.return_value = '-'
        board.request.side_effect = ['OK', 'running result=0', 'halted result=4240633616 dropped=0']
        board.read.return_value = b'1234\r\n'
        with patch('pico2.time.sleep'):
            self.assertEqual(pico2.measure(board, b'image', '4240633616'), 1234)
        board.upload.assert_called_once_with(b'image', ram=True)
        self.assertEqual([call.args for call in board.request.call_args_list],
                         [('RUN', '-'), ('STATUS',), ('STATUS',)])

    def test_errors(self):
        for status, data in [('trapped result=16 dropped=0', b'123'),
                             ('halted result=16 dropped=1', b'123'),
                             ('halted result=272 dropped=0', b'123'),
                             ('halted result=16 dropped=0', b'12\n34')]:
            with self.assertRaises(ValueError):
                pico2.checked_time(status, data, '16')

    def test_wrappers(self):
        with tempfile.TemporaryDirectory() as temp:
            cases = list(pico2.compile_cases(Path(temp), pico2.CASES, ['2', '0']))
            self.assertEqual(len(cases), 44)
            for name, language, level, image in cases:
                self.assertTrue(0 < len(image) <= 131072, (name, language, level))


if __name__ == '__main__':
    unittest.main()
