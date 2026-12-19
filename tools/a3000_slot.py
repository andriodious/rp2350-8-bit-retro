"""Relocate an A3000 SDK image to the five-machine Presto A3000 slot."""
import argparse
import hashlib
import json
from pathlib import Path
from dual_boot_uf2 import FLASH, blocks, size_k, write

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('sdk_image', type=Path)
parser.add_argument('output', type=Path)
args = parser.parse_args()
layout = Path(__file__).resolve().parents[1] / 'src/launcher/partitions.json'
part, = [p for p in json.loads(layout.read_text())['partitions'] if p['name'] == 'a3000']
start = FLASH + size_k(part['start'])
end = start + size_k(part['size'])
if (start, end) != (0x10d08000, 0x10e00000):
    parser.error('Expected the five-machine A3000 slot')
if args.output.exists():
    parser.error('Output already exists')
image = sorted((start + addr - FLASH, data) for addr, data in blocks(args.sdk_image))
if not image or image[0][0] != start or image[-1][0] + 256 > end:
    parser.error('Invalid A3000 payload address range')
if any(addr % 256 for addr, _ in image) or len(set(a for a, _ in image)) != len(image):
    parser.error('Duplicate or misaligned block')
write(args.output, image)
if blocks(args.output) != image:
    raise SystemExit('Slot verification failed')
print(len(image), 'blocks', hex(start), 'to', hex(image[-1][0] + 256), 'exclusive')
print(hashlib.sha256(args.output.read_bytes()).hexdigest(), args.output)
