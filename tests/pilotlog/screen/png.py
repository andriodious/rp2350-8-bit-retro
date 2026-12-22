"""Encode the LCD reader's native host RGB565 output into lossless PNG."""
import struct
import zlib
from pathlib import Path


def chunk(name, body):
    return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))


def rgb(word):
    return bytes(((word >> 11) * 255 // 31, ((word >> 5) & 63) * 255 // 63, (word & 31) * 255 // 31))


for source in sorted(Path.cwd().glob("SD-*.rgb565")):
    frame = source.read_bytes()
    assert len(frame) == 480 * 480 * 2
    data = bytearray()
    for start in range(0, len(frame), 960):
        data.append(0)  # no PNG filter
        for pixel, in struct.iter_unpack("=H", frame[start:start + 960]):
            data.extend(rgb(pixel))
    ihdr = struct.pack(">IIBBBBB", 480, 480, 8, 2, 0, 0, 0)
    target = source.with_suffix(".png")
    target.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(data, 9)) + chunk(b"IEND", b""))
    print(target)
