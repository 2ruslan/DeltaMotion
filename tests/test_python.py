# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "python"))
from deltamotion import DeltaMotion


class MotionTest(unittest.TestCase):
    def test_stride_and_confirmation(self):
        detector = DeltaMotion(28, 28)
        frame = bytearray([100]) * (28 * 32)
        bits = bytearray(98)
        self.assertEqual(detector.update(frame, 32, 0, bits), 0)
        frame[:4] = bytes([200]) * 4
        self.assertEqual(detector.update(frame, 32, 2400, bits), 4)
        self.assertEqual(bits[0], 15)
        self.assertFalse(detector.moving)
        self.assertEqual(detector.next_delay_ms, 100)
        with self.assertRaises(ValueError):
            detector.update(frame[:100], 32, 2450)
        self.assertEqual(detector.update(frame, 32, 2500), 4)
        self.assertTrue(detector.moving)
        self.assertEqual(detector.next_delay_ms, 400)
        frame[:4] = bytes([100]) * 4
        frame[27 * 32 + 27] = 0
        self.assertEqual(detector.update(frame, 32, 2900, bits), 1)
        self.assertEqual(bits[-1], 128)
        self.assertFalse(detector.moving)
        detector.reset()
        self.assertEqual(detector.update(frame, 32, 0), 0)


if __name__ == "__main__":
    unittest.main()
