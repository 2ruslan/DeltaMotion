// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
package example;

import android.graphics.ImageFormat;
import android.hardware.Camera;
import android.os.SystemClock;
import deltamotion.DeltaMotion;

/** Attach after configuring NV21, before startPreview. Use on the camera thread. */
@SuppressWarnings("deprecation")
public final class MotionPreview implements Camera.PreviewCallback {
    public interface Listener { void onSample(boolean moving, int changed); }

    private final DeltaMotion detector;
    private final Listener listener;
    private final int width;
    private long start = -1, due;

    public MotionPreview(Camera camera, Listener listener) {
        Camera.Parameters parameters = camera.getParameters();
        if (parameters.getPreviewFormat() != ImageFormat.NV21)
            throw new IllegalArgumentException("Expected NV21");
        Camera.Size size = parameters.getPreviewSize();
        width = size.width;
        detector = new DeltaMotion(width, size.height);
        this.listener = listener;
        camera.setPreviewCallbackWithBuffer(this);
        for (int i = 0; i < 2; i++)
            camera.addCallbackBuffer(new byte[width * size.height * 3 / 2]);
    }

    @Override public void onPreviewFrame(byte[] data, Camera camera) {
        if (data == null) return;
        try {
            long now = SystemClock.elapsedRealtime();
            if (now < due) return;
            if (start < 0) start = now;
            int changed = detector.update(data, width, now - start, null);
            due = now + detector.nextDelayMs();
            listener.onSample(detector.moving(), changed);
        } finally {
            camera.addCallbackBuffer(data);
        }
    }
}
