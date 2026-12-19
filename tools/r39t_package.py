"""Build selective R39T updates from the verified five-machine build and tested trio."""
import hashlib
import json
from pathlib import Path
from dual_boot_uf2 import FLASH, blocks, size_k, write

base = Path("build-five/diag39t-266")
dest = base / "elite-test"
dest.mkdir(exist_ok=True)
parts = json.loads(Path("src/launcher/partitions.json").read_text())["partitions"]
bounds = {p["name"]: (FLASH + size_k(p["start"]), size_k(p["size"])) for p in parts}
full = blocks(base / "rp2350-8-bit-retro-presto.uf2")
agent = Path("out/acorn-trio.bin").read_bytes()
if hashlib.sha256(agent).hexdigest() != "d62107d3a10e2bed803a3ea8695c0501df09fd6cfbf756bd39330858ed9cc2c4":
    raise ValueError("Expected the validated R39T turbo trio")
agent += b"\xff" * (-len(agent) % 256)
start, length = bounds["app"]
if start != 0x10e00000 or len(agent) > length:
    raise ValueError("Unexpected app layout")
plugin = [(start+i, agent[i:i+256]) for i in range(0, len(agent), 256)]

def machine(name, source):
    addr, size = bounds[name]
    slot = [(addr+a-FLASH, data) for a, data in blocks(base/source)]
    if not slot or sorted(slot) != sorted(x for x in full if addr <= x[0] < addr+size):
        raise ValueError("Machine mismatch: " + name)
    return slot

def emit(name, data):
    target = dest / (name + ".uf2")
    write(target, data)
    if blocks(target) != sorted(data):
        raise ValueError("UF2 round trip failed")
    print(hashlib.sha256(target.read_bytes()).hexdigest(), target)

arc = machine("a3000", "a3000/a3000.uf2")
if sorted(arc) != blocks(base/"slot-r39t/Acorn-A3000-R39T-266MHz-slot.uf2"):
    raise ValueError("A3000 slot mismatch")
emit("Acorn-A3000-R39T-266MHz-Elite-Drag", arc + plugin)
