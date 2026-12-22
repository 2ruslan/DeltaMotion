// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
import java.nio.ByteBuffer;
import java.util.Arrays;
import deltamotion.DeltaMotion;

public class AndroidTest {
    private static void check(boolean result) {
        if (!result) throw new AssertionError("DeltaMotion Java test failed");
    }

    public static void main(String[] args) {
        DeltaMotion detector = new DeltaMotion(28, 28);
        byte[] frame = new byte[32 * 28], mask = new byte[98];
        Arrays.fill(frame, (byte) 100);
        check(detector.update(frame, 32, 0, mask) == 0);
        Arrays.fill(frame, 0, 4, (byte) 200);
        check(detector.update(frame, 32, 2400, mask) == 4);
        check(mask[0] == 15 && !detector.moving() && detector.nextDelayMs() == 100);
        ByteBuffer plane = ByteBuffer.allocateDirect(frame.length + 1);
        plane.position(1);
        plane.put(frame);
        plane.position(1);
        check(detector.update(plane, 32, 2500, null) == 4);
        check(detector.moving() && detector.nextDelayMs() == 400 && plane.position() == 1);
        detector.excludeRect(0, 0, 2, 1);
        detector.excludeRect(27, 27, 28, 28);
        detector.reset();
        check(detector.update(new byte[frame.length], 32, 0, mask) == 0);
        Arrays.fill(frame, (byte)0);
        Arrays.fill(frame, 0, 5, (byte)200);
        frame[27 * 32 + 27] = (byte)200;
        check(detector.update(ByteBuffer.wrap(frame), 32, 400, mask) == 3);
        check(mask[0] == 28 && mask[97] == 0 && detector.nextDelayMs() == 400);
        detector.clearExclusions();
        check(detector.update(frame, 32, 800, null) == 6 && !detector.moving());
        check(detector.update(frame, 32, 900, null) == 6 && detector.moving());
        detector.reset();
        check(!detector.moving() && detector.update(frame, 32, 0, mask) == 0);
    }
}
