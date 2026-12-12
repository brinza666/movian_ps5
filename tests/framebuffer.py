#!/usr/bin/env python3
"""Compare the PS5 first-flip fixture to an independent RGB raster."""
import hashlib
from pathlib import Path
import sys


def verify(data):
    header = b"P6 1920 1080 255\n"
    if not data.startswith(header) or len(data) != len(header) + 1920 * 1080 * 3:
        raise ValueError("unexpected PPM format or length")
    top = bytes.fromhex("f2b25c") * 641 + bytes.fromhex("8ea2ff") * 1279
    bottom = bytes.fromhex("4fd1a5") * 641 + bytes.fromhex("0b0d10") * 1279
    for y in range(1080):
        start = len(header) + y * len(top)
        actual = data[start:start + len(top)]
        expected = top if y < 479 else bottom
        if y == 1079:
            expected = bottom[:-3] + b"\xff" * 3
        if actual != expected:
            for i, (a, b) in enumerate(zip(actual, expected)):
                if a != b:
                    raise ValueError(f"({i // 3}, {y}) {'RGB'[i % 3]} got {a}, expected {b}")


if __name__ == "__main__":
    capture = Path(sys.argv[1]).read_bytes()
    verify(capture)
    print("PASS 2073600 pixels", hashlib.sha256(capture).hexdigest())
