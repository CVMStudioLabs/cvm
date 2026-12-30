"""Offline checks for the opt-in physical Pico 2 benchmark."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'benchmarks'))
import pico2
from compare_pico2 import compare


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

    def test_comparison(self):
        header = ('CVM 1.0 pico2 Hazard3 MON1\n'
                  'workload language level median_ms warmup_ms trials_ms... sha256\n')
        first = 'calls c 2 10 100 11 9 ' + 'a' * 64 + '\n'
        second = 'calls bas 2 7 200 7 7 ' + 'b' * 64 + '\n'
        with tempfile.TemporaryDirectory() as tmp:
            before, after = Path(tmp)/'before', Path(tmp)/'after'
            before.write_text(header + first + second)
            after.write_text(header + second + first.replace('10 100 11 9', '7.5 100 7 8'))
            self.assertIn('calls c 2 10.0 7.5 +25.0%', compare(before, after))
            for wrong in ('', first, first + second + first,
                          first.replace('11 9', '11 6') + second,
                          first.replace('a' * 64, 'f' * 64) + second):
                after.write_text(header + wrong)
                with self.assertRaises(ValueError):
                    compare(before, after)

        results = pico2.HERE / 'results'
        rows = compare(results / 'hazard3-before.txt',
                       results / 'hazard3-after.txt').splitlines()[1:]
        self.assertEqual(len(rows), 22)
        for language in ('c', 'bas'):
            self.assertIn(f'recursion {language} 2 7672 5610 +26.9%', rows)
        for column, total in ((3, 64140), (4, 58178)):
            self.assertEqual(sum(float(row.split()[column]) for row in rows), total)

    def test_wrappers(self):
        with tempfile.TemporaryDirectory() as temp:
            cases = list(pico2.compile_cases(Path(temp), pico2.CASES, ['2', '0']))
            self.assertEqual(len(cases), 44)
            for name, language, level, image in cases:
                self.assertTrue(0 < len(image) <= 131072, (name, language, level))


if __name__ == '__main__':
    unittest.main()
