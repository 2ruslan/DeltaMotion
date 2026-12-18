# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Run from any directory with Python 3.11+, CMake, C/C++ compilers and JDK 17."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "python"))
from deltamotion import DeltaMotion


def frames():
    # A known 4-cell transition, last mask bit, threshold and saturation.
    for t, n, delta in [(0,0,0),(400,3,80),(800,0,0),(2399,0,0),
                        (2400,4,80),(2500,4,80),(2900,0,0),(3300,784,-100),
                        (3400,784,155),(3800,0,0),(4294967295,0,0)]:
        y = bytearray([100]*784)
        y[:n] = bytes([100+delta])*n
        if t == 3800:
            y[-1] = 0
        yield 28,28,28,t,y
    # Reinitialization, odd dimensions, padding, signed deltas, persistent
    # foreground, jitter near the threshold and a gradual return to background.
    seed = 0xAB1001
    for w,h,stride,steps in [(29,31,37,90),(56,43,63,48),(320,240,328,10)]:
        for i in range(steps):
            ms = i*400 if i < 6 else 2400+(i-6)*100
            frame = bytearray([0xED])*((h-1)*stride+w)
            for row in range(h):
                for col in range(w):
                    seed = (1664525*seed+1013904223) & 0xffffffff
                    v = 60+(col*5+row*3)%130 + (seed >> 28)-8
                    if i and (col-i)%w < w//5 and row<h//2:
                        v += 35
                    if 6<=i<40 and row>h//2 and col<w//3:
                        v -= 12+i%4
                    frame[row*stride+col] = v
            yield w,h,stride,ms,frame


def run(*cmd, capture=False):
    result = subprocess.run(cmd, cwd=ROOT, check=True, text=True,
                            stdout=subprocess.PIPE if capture else None)
    if capture:
        return result.stdout.splitlines()


def compare(name, actual, expected, headers):
    if len(actual) != len(expected):
        raise AssertionError(f"{name}: {len(actual)} rows, expected {len(expected)}")
    for i,(got,want) in enumerate(zip(actual,expected)):
        if got != want:
            raise AssertionError(f"{name} frame {i} ({headers[i]}): {got} != {want}")
    print(f"{name}: {len(expected)} frames match", flush=True)


def main():
    run(sys.executable, "tools/sync_core.py")
    (ROOT/"build").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT/"build") as tmp:
        build = Path(tmp)
        options = [] if os.name == "nt" else ["-DCMAKE_BUILD_TYPE=Release"]
        run("cmake", "-S", ".", "-B", build, *options)
        run("cmake", "--build", build, "--config", "Release")
        run("ctest", "--test-dir", build, "-C", "Release", "--output-on-failure")
        suffix = ".exe" if os.name == "nt" else ""
        exe, = build.rglob("ab_vectors"+suffix)
        run(sys.executable, "-m", "unittest", "discover", "-s", "tests", "-p", "test_python.py")
        run("javac", "-d", build, "android/deltamotion/DeltaMotion.java",
            "tests/AndroidTest.java", "tests/VectorTest.java")
        run("java", "-ea", "-cp", build, "AndroidTest")
        fixture = build/"frames.bin"
        headers, python = [], []
        with fixture.open("wb") as stream:
            for w,h,stride,ms,y in frames():
                header = f"{w} {h} {stride} {ms}"
                headers.append(header)
                stream.write((header+"\n").encode("ascii"))
                stream.write(y)
                if ms == 0:
                    detector = DeltaMotion(w,h)
                mask = bytearray([255]*98)
                count = detector.update(y,stride,ms,mask)
                python.append(f"{count} {int(detector.moving)} {detector.next_delay_ms} {mask.hex()}")
        c = run(exe,fixture,capture=True)
        # Independent hand-checked transitions, even during reference generation.
        if c[4] != '4 0 100 0f'+'00'*97 or c[5] != '4 1 400 0f'+'00'*97:
            raise AssertionError("Four-cell confirmation failed")
        if c[9] != '1 0 400 '+'00'*97+'80':
            raise AssertionError("Last mask bit missing")
        java = run("java","-ea","-cp",build,"VectorTest",fixture,capture=True)
        golden = ROOT/"tests"/"ab1_slow.txt"
        if sys.argv[1:] == ["--write-reference"]:
            compare("Python",python,c,headers)
            compare("Java",java,c,headers)
            golden.write_text("\n".join(c)+"\n",encoding="ascii",newline="\n")
        expected = golden.read_text(encoding="ascii").splitlines()
        for name,actual in [("C",c),("Python",python),("Java",java)]:
            compare(name,actual,expected,headers)


if __name__ == "__main__":
    main()
