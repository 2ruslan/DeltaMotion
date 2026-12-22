# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "python"))
from deltamotion import DeltaMotion


class MotionTest(unittest.TestCase):
    def test_zones(self):
        d = DeltaMotion(28, 28)
        d.exclude_rect(0, 0, 2, 1)
        d.exclude_rect(27, 27, 28, 28)
        with self.assertRaises(ValueError):
            d.exclude_rect(0, 0, 29, 1)
        d.reset()
        mask, frame = bytearray(98), bytearray(784)
        d.update(frame, 28, 0)
        frame[:5] = bytes([200]) * 5
        frame[-1] = 200
        self.assertEqual(d.update(frame, 28, 400, mask), 3)
        self.assertEqual(mask, bytes([28]) + bytes(97))
        self.assertEqual(d.next_delay_ms, 400)
        d.clear_exclusions()
        self.assertEqual(d.update(frame, 28, 800), 6)
        self.assertFalse(d.moving)
        d.update(frame, 28, 900)
        self.assertTrue(d.moving)

    def test_numpy(self):
        try:
            import numpy as np
        except ImportError:
            self.skipTest("optional NumPy is not installed")
        d = DeltaMotion(28, 28)
        frame = np.full((28, 32), 100, dtype=np.uint8)
        mask = np.zeros(98, dtype=np.uint8)
        self.assertEqual(d.update(frame, 32, 0, mask), 0)
        frame[0, :4] = 200
        self.assertEqual(d.update(frame, 32, 2400, mask), 4)
        self.assertEqual(mask[0], 15)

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
