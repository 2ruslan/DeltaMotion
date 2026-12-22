# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Validate local ESPHome components without network credentials or a board."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class ESPHomeTest(unittest.TestCase):
    def validate(self, name, old="", new="", error=None):
        sample = (ROOT/"esphome"/name).read_text(encoding="utf-8")
        components = (ROOT/"components").as_posix()
        sample, count = re.subn(r"github://2ruslan/DeltaMotion@[^\s]+",
                                lambda _: f'"{components}"', sample)
        self.assertEqual(count, 1)
        sample = sample[:sample.index("wifi:")] + sample[sample.index("logger:"):]
        self.assertIn(old, sample)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"test.yaml"
            path.write_text(sample.replace(old,new), encoding="utf-8")
            run = subprocess.run([sys.executable,"-m","esphome","config",str(path)],
                                 capture_output=True, text=True, encoding="utf-8")
            output = run.stdout + run.stderr
            if error:
                self.assertNotEqual(run.returncode, 0, output)
                self.assertIn(error, output)
            else:
                self.assertEqual(run.returncode, 0, output)

    def test_exclusions(self):
        for name, indent in [("esp32-cam.yaml", "    "), ("esp32-cam-color.yaml", "  ")]:
            prefix = "threshold: 4\n" + indent + "exclude_zones: "
            self.validate(name, "threshold: 4", prefix + "[{x: 21, y: 0, width: 7, height: 7}]")
            self.validate(name, "threshold: 4", prefix + "[{x: 22, y: 0, width: 7, height: 7}]",
                          "Exclusion exceeds")

    def test_preview(self):
        for name in ("esp32-cam-preview.yaml","esp32-cam-color.yaml"):
            with self.subTest(example=name):
                self.validate(name)
        self.validate("esp32-cam-color.yaml", "quality: 70", "quality: 91", "90")

    def test_camera_pins(self):
        ai = "esp32-cam-color.yaml"
        self.validate("xiao-esp32s3-sense.yaml")
        self.validate(ai, "power_down: 32", "reset: GPIO32")
        self.validate(ai, "sda: 26", "sda: GPIO27", "unique")
        self.validate(ai, "data_pins: [5, 18,", "data_pins: [5,", "data_pins")
        self.validate(ai, "xclk: 0", "xclk: GPIO34", "xclk")
        self.validate(ai, "pclk: 22", "", "pclk")
        s3 = "xiao-esp32s3-sense.yaml"
        sample = (ROOT/"esphome"/s3).read_text(encoding="utf-8")
        mapping = sample[sample.index("  camera_pins:"):sample.index('  name: "DeltaMotion Camera"')]
        self.validate(s3, mapping, "", "Set camera_pins")

    def test_sensor(self):
        cases = [
            ("", "", None),
            ("internal: true", "name: Visible\n  internal: false", "Set internal: true"),
            ("pixel_format: grayscale", "pixel_format: jpeg", "DeltaMotion requires"),
            ("jpeg_quality: 0", "jpeg_quality: 10", "DeltaMotion requires"),
            ("threshold: 4", "threshold: 785", "784"),
            ("confirm_interval: 100ms", "confirm_interval: 500ms", "must not exceed"),
            ("max_framerate: 10 fps", "max_framerate: 5 fps", "Increase camera"),
        ]
        for old,new,error in cases:
            with self.subTest(new=new):
                self.validate("esp32-cam.yaml",old,new,error)


if __name__ == "__main__":
    unittest.main()
