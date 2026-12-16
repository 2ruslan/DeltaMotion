// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
import java.nio.ByteBuffer;
import java.util.Arrays;
import deltamotion.DeltaMotion;

public class AndroidTest {
    public static void main(String[] args) {
        DeltaMotion detector = new DeltaMotion(28, 28);
        byte[] frame = new byte[32 * 28], mask = new byte[98];
        Arrays.fill(frame, (byte) 100);
        assert detector.update(frame, 32, 0, mask) == 0;
        Arrays.fill(frame, 0, 4, (byte) 200);
        assert detector.update(frame, 32, 2400, mask) == 4;
        assert mask[0] == 15 && !detector.moving() && detector.nextDelayMs() == 100;
        ByteBuffer plane = ByteBuffer.allocateDirect(frame.length + 1);
        plane.position(1);
        plane.put(frame);
        plane.position(1);
        assert detector.update(plane, 32, 2500, null) == 4;
        assert detector.moving() && detector.nextDelayMs() == 400 && plane.position() == 1;
        detector.reset();
        assert !detector.moving() && detector.update(frame, 32, 0, mask) == 0;
    }
}
