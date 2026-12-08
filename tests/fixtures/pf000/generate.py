"""Generate PF-000 reference hashes from rectangular regions in an RGB565 frame."""
import argparse
from pathlib import Path


def vectors():
    palette = (0xF800, 0x07E0, 0x001F, 0x8410)
    bars = b"".join(color.to_bytes(2, "little") * 80 for color in palette)
    masks = [0, 0xFFFF, 0xA55A] + [1 << bit for bit in range(16)] + [0]
    for index, mask in enumerate(masks):
        frame = bytearray(bars * 240)
        for top, count, value in ((48, 4, index % 16), (144, 16, mask)):
            for bit in range(count):
                left = 4 + 20 * bit
                pixel = b"\xff\xff" if value & (1 << bit) else b"\x00\x00"
                for y in range(top, top + 16):
                    start = 2 * (320 * y + left)
                    frame[start:start + 32] = pixel * 16
        digest = 2166136261
        for byte in frame:
            digest = ((digest ^ byte) * 16777619) & 0xFFFFFFFF
        yield f"{mask:04x} {digest:08x}\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    fixture = Path(__file__).with_name("frames.txt")
    expected = "".join(vectors()).encode("ascii")
    if args.check:
        if fixture.read_bytes() != expected:
            raise SystemExit("PF-000 frame fixture differs from reference renderer")
    else:
        fixture.write_bytes(expected)
