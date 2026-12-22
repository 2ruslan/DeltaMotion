// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
package deltamotion;

import java.nio.ByteBuffer;
import java.util.Arrays;

/** AB1 Slow. Use one instance per camera on one thread. */
public final class DeltaMotion {
    public static final int SIDE = 28, MASK_BYTES = 98, THRESHOLD = 4;
    private final int width, height;
    private final short[] mean = new short[SIDE * SIDE], dev = new short[SIDE * SIDE];
    private final byte[] excluded = new byte[MASK_BYTES];
    private int streak;
    private boolean initialized;

    public DeltaMotion(int width, int height) {
        if (width < SIDE || height < SIDE || width > 16384 || height > 16384)
            throw new IllegalArgumentException("Invalid dimensions");
        this.width = width;
        this.height = height;
    }

    /** Exclude every cell overlapping [x0,x1) x [y0,y1) in pixels. */
    public void excludeRect(int x0, int y0, int x1, int y1) {
        if (x0 < 0 || x0 >= x1 || x1 > width || y0 < 0 || y0 >= y1 || y1 > height)
            throw new IllegalArgumentException("Invalid exclusion rectangle");
        for (int row = y0 * SIDE / height; row <= (y1 - 1) * SIDE / height; row++) {
            for (int col = x0 * SIDE / width; col <= (x1 - 1) * SIDE / width; col++) {
                int i = row * SIDE + col;
                excluded[i >> 3] |= 1 << (i & 7);
            }
        }
    }

    public void clearExclusions() { Arrays.fill(excluded, (byte)0); }

    public void reset() { initialized = false; streak = 0; }
    public boolean moving() { return streak == 2; }
    public int nextDelayMs() { return streak == 1 ? 100 : 400; }

    /** Borrow an 8-bit grayscale or NV21 array. Elapsed time starts at zero. */
    public int update(byte[] y, int stride, long elapsedMs, byte[] mask) {
        return process(y, null, stride, elapsedMs, mask);
    }

    /** Borrow a Camera2 Y plane with pixel stride 1, starting at its current position. */
    public int update(ByteBuffer y, int stride, long elapsedMs, byte[] mask) {
        return process(null, y, stride, elapsedMs, mask);
    }

    private int process(byte[] data, ByteBuffer buffer, int stride, long ms, byte[] mask) {
        int length = data != null ? data.length : buffer.remaining();
        if (stride < width || (long)(height - 1) * stride + width > length || ms < 0)
            throw new IllegalArgumentException("Invalid frame or time");
        if (mask != null) {
            if (mask.length < MASK_BYTES || mask == data)
                throw new IllegalArgumentException("Use a separate 98-byte mask");
            Arrays.fill(mask, 0, MASK_BYTES, (byte)0);
        }
        int base = buffer == null ? 0 : buffer.position();
        int count = 0, i = 0, top = 0;
        for (int r = 1; r <= SIDE; r++) {
            int bottom = (r * height + SIDE - 1) / SIDE, left = 0;
            for (int c = 1; c <= SIDE; c++, i++) {
                int right = (c * width + SIDE - 1) / SIDE;
                int sum = 0;
                for (int row = top; row < bottom; row++) {
                    int p = base + row * stride + left, end = p + right - left;
                    if (data != null) {
                        while (p < end) sum += data[p++] & 255;
                    } else {
                        while (p < end) sum += buffer.get(p++) & 255;
                    }
                }
                int value = sum / ((bottom - top) * (right - left)) * 16;
                left = right;
                if (!initialized) {
                    mean[i] = (short)value;
                    dev[i] = (short)(ms < 2400 ? 56 : 62);
                    continue;
                }
                int diff = value - mean[i], limit = Math.max(192, dev[i] * 4);
                boolean changed = Math.abs(diff) >= limit;
                if (changed) {
                    int bit = 1 << (i & 7);
                    if ((excluded[i >> 3] & bit) == 0) {
                        if (mask != null) mask[i >> 3] |= bit;
                        count++;
                    }
                    diff = diff < 0 ? -limit : limit;
                }
                int shift = ms < 2400 ? 3 : (changed ? 7 : 5);
                int half = 1 << (shift - 1);
                mean[i] += (diff + half) >> shift;
                dev[i] += (Math.abs(diff) - dev[i] + half) >> shift;
            }
            top = bottom;
        }
        initialized = true;
        streak = count < THRESHOLD ? 0 : Math.min(2, streak + 1);
        return count;
    }
}
