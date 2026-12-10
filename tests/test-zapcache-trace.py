#!/usr/bin/env python3
import runpy
import unittest
from pathlib import Path

parse = runpy.run_path(str(Path(__file__).with_name('zapcache-trace.py')))['parse']


class TraceTest(unittest.TestCase):
    def test_late_splice_zero_delay_and_restart(self):
        def log(pid, msg):
            return f'vdr[{pid}]: [5] {msg}'
        rows = parse([
            log(1, 'switching to channel 4 C-1 (Test HD)'),
            log(1, 'vaapivideo/display: trace +45ms first frame committed to CRTC (1920x1080)'),
            log(1, 'vaapivideo/device: channel switch started with ZapCache (0 ms behind live)'),
            log(1, 'vaapivideo/decoder: trace +694ms A/V locked'),
            log(1, 'switching to channel 5 C-1 (Other HD)'),
            log(1, 'vaapivideo/display: trace +743ms first frame committed to CRTC (1920x1080)'),
            log(2, 'vaapivideo/device: channel switch started with ZapCache (100 ms behind live)'),
        ])
        self.assertEqual(len(rows), 2)
        self.assertEqual(rows[0]['picture_ms'], 45)
        self.assertEqual(rows[0]['delay_ms'], 0)
        self.assertEqual(rows[0]['lock_ms'], 694)
        self.assertEqual(rows[1]['picture_ms'], 743)
        self.assertIsNone(rows[1]['delay_ms'])
        self.assertNotIn('lock_ms', rows[1])


if __name__ == '__main__':
    unittest.main()
