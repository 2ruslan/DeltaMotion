# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Run with ESPHome installed. No board or user secrets required."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class ESPHomeTest(unittest.TestCase):
    def test_detector_sources(self):
        # ESPHome copies files only from the external component directory.
        for name in ("deltamotion_ab.h", "deltamotion_ab.c"):
            self.assertEqual((ROOT / "src" / name).read_bytes(),
                             (ROOT / "components/deltamotion" / name).read_bytes())

    def test_config(self):
        sample = (ROOT / "esphome/esp32-cam.yaml").read_text(encoding="utf-8")
        sample = sample.replace("github://2ruslan/DeltaMotion@main",
                                f'"{(ROOT / "components").as_posix()}"')
        # Exercise the sensor without configuring a network or loading secrets.
        sample = sample[:sample.index("wifi:")] + sample[sample.index("logger:"):]
        cases = [
            ("", "", None),
            ("internal: true", "name: Visible\n  internal: false", "Set internal: true"),
            ("pixel_format: grayscale", "pixel_format: jpeg", "DeltaMotion requires"),
            ("jpeg_quality: 0", "jpeg_quality: 10", "DeltaMotion requires"),
            ("threshold: 4", "threshold: 785", "784"),
            ("confirm_interval: 100ms", "confirm_interval: 500ms", "must not exceed"),
            ("max_framerate: 10 fps", "max_framerate: 5 fps", "Increase camera"),
        ]
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "test.yaml"
            for old, new, error in cases:
                with self.subTest(new=new):
                    path.write_text(sample.replace(old, new), encoding="utf-8")
                    run = subprocess.run([sys.executable, "-m", "esphome", "config", str(path)],
                                         capture_output=True, text=True, encoding="utf-8")
                    output = run.stdout + run.stderr
                    if error:
                        self.assertNotEqual(run.returncode, 0, output)
                        self.assertIn(error, output)
                    else:
                        self.assertEqual(run.returncode, 0, output)


if __name__ == "__main__":
    unittest.main()
