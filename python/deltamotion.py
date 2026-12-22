# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""DeltaMotion AB1 Slow for contiguous byte buffers, including padded rows."""
from array import array

SIDE, MASK_BYTES, THRESHOLD = 28, 98, 4
_EMPTY = bytes(MASK_BYTES)


class DeltaMotion:
    """One stream per instance. Pass elapsed milliseconds since stream start."""

    def __init__(self, width, height):
        if not (SIDE <= width <= 16384 and SIDE <= height <= 16384):
            raise ValueError("Invalid dimensions")
        self.width, self.height = width, height
        self._x = [(i * width + SIDE - 1) // SIDE for i in range(1, SIDE + 1)]
        self._y = [(i * height + SIDE - 1) // SIDE for i in range(1, SIDE + 1)]
        self._mean = array("H", [0]) * (SIDE * SIDE)
        self._dev = array("H", [0]) * (SIDE * SIDE)
        self._excluded = bytearray(MASK_BYTES)
        self.reset()

    def exclude_rect(self, x0, y0, x1, y1):
        """Exclude every cell overlapping [x0,x1) x [y0,y1) in pixels."""
        if not (0 <= x0 < x1 <= self.width and 0 <= y0 < y1 <= self.height):
            raise ValueError("Invalid exclusion rectangle")
        for row in range(y0 * SIDE // self.height, (y1 - 1) * SIDE // self.height + 1):
            for col in range(x0 * SIDE // self.width, (x1 - 1) * SIDE // self.width + 1):
                i = row * SIDE + col
                self._excluded[i >> 3] |= 1 << (i & 7)

    def clear_exclusions(self):
        self._excluded[:] = _EMPTY

    def reset(self):
        self._ready = False
        self._streak = 0

    @property
    def moving(self):
        return self._streak == 2

    @property
    def next_delay_ms(self):
        return 100 if self._streak == 1 else 400

    def update(self, y, stride, elapsed_ms, mask=None):
        """Return changed cells. Optional mask must be a separate writable buffer."""
        data = memoryview(y).cast("B")
        if (stride < self.width or len(data) < (self.height - 1) * stride + self.width
                or elapsed_ms < 0):
            raise ValueError("Invalid frame or time")
        if mask is not None:
            mask = memoryview(mask).cast("B")
            if len(mask) < MASK_BYTES or mask.readonly or mask.obj is data.obj:
                raise ValueError("Use a separate writable 98-byte mask")
            mask[:MASK_BYTES] = _EMPTY
        mean, dev = self._mean, self._dev
        warm = elapsed_ms < 2400
        count = top = i = 0
        for bottom in self._y:
            left = 0
            for right in self._x:
                total = 0
                for row in range(top, bottom):
                    p = row * stride
                    total += sum(data[p + left:p + right])
                value = total // ((bottom - top) * (right - left)) * 16
                left = right
                if not self._ready:
                    mean[i] = value
                    dev[i] = 56 if warm else 62
                else:
                    diff = value - mean[i]
                    limit = max(192, dev[i] * 4)
                    changed = abs(diff) >= limit
                    if changed:
                        bit = 1 << (i & 7)
                        if not self._excluded[i >> 3] & bit:
                            if mask is not None:
                                mask[i >> 3] |= bit
                            count += 1
                        diff = -limit if diff < 0 else limit
                    shift = 3 if warm else (7 if changed else 5)
                    half = 1 << (shift - 1)
                    mean[i] += (diff + half) >> shift
                    dev[i] += (abs(diff) - dev[i] + half) >> shift
                i += 1
            top = bottom
        self._ready = True
        self._streak = 0 if count < THRESHOLD else min(2, self._streak + 1)
        return count
