// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
import deltamotion.DeltaMotion;
import java.io.RandomAccessFile;
import java.nio.ByteBuffer;
import java.util.Arrays;
import java.util.HexFormat;

public final class VectorTest {
    public static void main(String[] args) throws Exception {
        DeltaMotion array = null, direct = null;
        try (RandomAccessFile file = new RandomAccessFile(args[0], "r")) {
            String header;
            while ((header = file.readLine()) != null) {
                String[] parts = header.split(" ");
                int w = Integer.parseInt(parts[0]), h = Integer.parseInt(parts[1]);
                int stride = Integer.parseInt(parts[2]);
                long ms = Long.parseLong(parts[3]);
                if (ms == 0) {
                    array = new DeltaMotion(w, h);
                    direct = new DeltaMotion(w, h);
                }
                byte[] frame = new byte[(h-1)*stride+w];
                file.readFully(frame);
                ByteBuffer buf = ByteBuffer.allocateDirect(frame.length+3);
                buf.position(3).put(frame).position(3);
                byte[] mask = new byte[98], other = new byte[98];
                int count = array.update(frame, stride, ms, mask);
                if (direct.update(buf, stride, ms, other) != count || buf.position() != 3 ||
                    !Arrays.equals(mask, other) || direct.moving() != array.moving() ||
                    direct.nextDelayMs() != array.nextDelayMs())
                    throw new AssertionError("Direct buffer mismatch at " + header);
                System.out.println(count + " " + (array.moving() ? 1 : 0) + " " +
                                   array.nextDelayMs() + " " + HexFormat.of().formatHex(mask));
            }
        }
    }
}
